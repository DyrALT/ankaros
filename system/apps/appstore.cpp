#include "appstore.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <iterator>

namespace ankaros {

namespace {

bool endsWith(std::string_view text, std::string_view suffix)
{
    if (text.size() < suffix.size())
        return false;
    return std::equal(suffix.rbegin(), suffix.rend(), text.rbegin(), [](char lower, char c) {
        return lower == (c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    });
}

std::vector<std::string_view> splitOn(std::string_view text, char separator)
{
    std::vector<std::string_view> parts;
    for (size_t start = 0;;) {
        const size_t end = text.find(separator, start);
        parts.push_back(text.substr(start, end == std::string_view::npos ? end : end - start));
        if (end == std::string_view::npos)
            return parts;
        start = end + 1;
    }
}

std::string jsonString(std::string_view text)
{
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            char escaped[8];
            snprintf(escaped, sizeof escaped, "\\u%04x", c);
            out += escaped;
        } else {
            out += c;
        }
    }
    return out + "\"";
}

std::string safeAppId(std::string id)
{
    for (char &c : id) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '-' || c == '_'))
            c = '_';
    }
    return id.substr(0, 128);
}

} // namespace

std::string cleanText(std::string_view text, size_t limit)
{
    std::string out;
    for (size_t i = 0; i < text.size();) {
        const unsigned char lead = static_cast<unsigned char>(text[i]);
        // UTF-8 dizisinin uzunluğu ve ilk devam baytının sınırları (aşırı uzun yazım, vekil
        // çiftler ve U+10FFFF'ten büyük değerler geçersizdir)
        size_t length = 1;
        unsigned char low = 0x80;
        unsigned char high = 0xbf;
        if (lead >= 0xc2 && lead <= 0xdf) {
            length = 2;
        } else if (lead >= 0xe0 && lead <= 0xef) {
            length = 3;
            low = lead == 0xe0 ? 0xa0 : 0x80;
            high = lead == 0xed ? 0x9f : 0xbf;
        } else if (lead >= 0xf0 && lead <= 0xf4) {
            length = 4;
            low = lead == 0xf0 ? 0x90 : 0x80;
            high = lead == 0xf4 ? 0x8f : 0xbf;
        }
        bool valid = (lead < 0x80 || length > 1) && i + length <= text.size();
        for (size_t k = 1; valid && k < length; ++k) {
            const unsigned char next = static_cast<unsigned char>(text[i + k]);
            valid = next >= (k == 1 ? low : 0x80) && next <= (k == 1 ? high : 0xbf);
        }
        if (!valid)
            length = 1;
        if (out.size() + length > limit)
            break;
        // C1 kontrol karakterleri de (U+0080-U+009F) terminalde komut sayılabilir
        const bool control =
            lead < 0x20 || lead == 0x7f ||
            (valid && lead == 0xc2 && static_cast<unsigned char>(text[i + 1]) < 0xa0);
        if (control)
            out += ' ';
        else if (!valid)
            out += '?';
        else
            out += text.substr(i, length);
        i += length;
    }
    return out;
}

PackageKind packageKind(std::string_view fileName)
{
    if (endsWith(fileName, ".deb"))
        return PackageKind::Deb;
    if (endsWith(fileName, ".rpm"))
        return PackageKind::Rpm;
    if (endsWith(fileName, ".appimage"))
        return PackageKind::AppImage;
    if (endsWith(fileName, ".exe"))
        return PackageKind::Exe;
    return PackageKind::Unknown;
}

bool validPackageName(std::string_view name, PackageKind kind)
{
    const bool rpm = kind == PackageKind::Rpm;
    if (name.size() < (rpm ? 1 : 2) || name.size() > 128 || name.front() == '-' ||
        name.front() == '.' || name.front() == '+')
        return false;
    return std::all_of(name.begin(), name.end(), [rpm](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+' || c == '-' ||
               c == '.' || (rpm && ((c >= 'A' && c <= 'Z') || c == '_'));
    });
}

const LayerInfo *layerNamed(std::string_view name)
{
    const auto it = std::find_if(std::begin(layers), std::end(layers),
                                 [&](const LayerInfo &layer) { return layer.name == name; });
    return it == std::end(layers) ? nullptr : it;
}

const LayerInfo *layerFor(PackageKind kind)
{
    if (kind == PackageKind::AppImage)
        kind = PackageKind::Deb;
    const auto it = std::find_if(std::begin(layers), std::end(layers),
                                 [&](const LayerInfo &layer) { return layer.kind == kind; });
    return it == std::end(layers) ? nullptr : it;
}

void makeNamesUnique(std::vector<InstalledApp> &added, const std::vector<InstalledApp> &installed,
                     const std::string &layerTitle)
{
    for (InstalledApp &app : added) {
        const bool taken =
            std::any_of(installed.begin(), installed.end(),
                        [&](const InstalledApp &other) { return other.name == app.name; });
        if (!app.name.empty() && taken)
            app.name += " (" + layerTitle + ")";
    }
}

DesktopEntry parseDesktopEntry(std::string_view text)
{
    DesktopEntry entry;
    // NUL içeren dosya tümden reddedilir (hiçbir şey okunmaz): atlanan bir bölüm başlığı sonraki
    // satırları ana girişe yazdırabilir, değer c_str() ile kesilince de anlam değişir
    if (text.find('\0') != std::string_view::npos)
        return entry;
    std::string localizedName;
    bool inEntry = false;
    for (std::string_view line : splitOn(text, '\n')) {
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        if (line.empty() || line.front() == '#')
            continue;
        if (line.front() == '[') {
            inEntry = line == "[Desktop Entry]";
            continue;
        }
        const size_t equals = line.find('=');
        if (!inEntry || equals == std::string_view::npos)
            continue;
        const std::string_view key = line.substr(0, equals);
        const std::string_view value = line.substr(equals + 1);
        if (key == "Name")
            entry.name = value;
        else if (key == "Name[tr]" || key == "Name[tr_TR]")
            localizedName = value;
        else if (key == "Exec")
            entry.exec = value;
        else if (key == "Icon")
            entry.icon = value;
        else if (key == "X-AppImage-Version")
            entry.version = value;
        else if (key == "StartupWMClass")
            entry.wmClass = value;
        else if (key == "Type")
            entry.application = value == "Application";
        else if (key == "Terminal")
            entry.terminal = value == "true";
        else if ((key == "NoDisplay" || key == "Hidden") && value == "true")
            entry.hidden = true;
    }
    if (!localizedName.empty())
        entry.name = localizedName;
    return entry;
}

std::string cleanExec(std::string_view exec)
{
    std::string out;
    for (const std::string_view word : splitOn(exec, ' ')) {
        // Yalnızca yer tutucudan oluşan sözcük tamamen kalkar, boşluk bırakmaz
        if (word.empty() || (word.size() == 2 && word[0] == '%' && word[1] != '%'))
            continue;
        if (!out.empty())
            out += ' ';
        for (size_t i = 0; i < word.size(); ++i) {
            if (word[i] != '%' || i + 1 == word.size()) {
                out += word[i];
            } else if (word[++i] == '%') {
                out += '%';
            }
        }
    }
    return out;
}

InstalledApp makeInstalledApp(const std::string &package, const std::string &layer,
                              const std::string &desktopId, const DesktopEntry &entry)
{
    InstalledApp app;
    app.package = package;
    app.layer = layer;
    const std::string exec = cleanExec(entry.exec);
    if (!entry.application || entry.hidden || entry.name.empty() || exec.empty())
        return app;
    app.name = cleanText(entry.name);
    std::string command = "ankaros-katman " + layer + " -- " + exec;
    if (entry.terminal) {
        // Penceresi Terminal'in değil bu uygulamanın sayılsın diye kendi app_id'siyle açılır.
        // Kimlik komut satırına gider: yalnızca güvenli karakterler
        const std::string appId = "terminal." + safeAppId(layer + '.' + desktopId);
        command = "ankaros-terminal --app-id " + appId + " -e " + command;
        app.command = cleanText(command, 4096);
        app.appIds.push_back(appId);
        return app;
    }
    app.command = cleanText(command, 4096);
    // Pencerenin Wayland app_id'si genellikle .desktop dosyasının adıdır ya da StartupWMClass
    app.appIds.push_back(cleanText(desktopId));
    if (!entry.wmClass.empty() && entry.wmClass != desktopId)
        app.appIds.push_back(cleanText(entry.wmClass));
    return app;
}

bool safeIconFile(std::string_view name)
{
    return !name.empty() && name.size() <= 255 && name != "." && name != ".." &&
           std::all_of(name.begin(), name.end(), [](char c) {
               return static_cast<unsigned char>(c) >= 0x20 && c != 0x7f && c != '/';
           });
}

uint64_t fnv1a(std::string_view text, uint64_t hash)
{
    for (const char c : text)
        hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ull;
    return hash;
}

std::string iconFileName(std::string_view package, std::string_view id, std::string_view extension)
{
    std::string name = std::string(package) + '_' + std::string(id);
    for (char &c : name) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '-' || c == '_' || c == '+'))
            c = '_';
    }
    if (name.size() > 80)
        name.resize(80);
    // Temizlik farklı çiftleri aynı ada düşürebilir ("a b" ve "a_b"), özet bunu ayırır (FNV-1a)
    uint64_t hash = fnv1a(package);
    hash = fnv1a(std::string_view("\xff", 1), hash);
    hash = fnv1a(id, hash);
    char digest[20];
    snprintf(digest, sizeof digest, "%012llx", static_cast<unsigned long long>(hash >> 16));
    return name + '-' + digest + '.' + std::string(extension);
}

std::string formatInstalled(const std::vector<InstalledApp> &apps)
{
    std::string text;
    for (const InstalledApp &app : apps) {
        std::string ids;
        for (const std::string &id : app.appIds)
            ids += (ids.empty() ? "" : " ") + id;
        text += app.package + '\t' + app.layer + '\t' + app.name + '\t' + app.command + '\t' + ids +
                '\t' + cleanText(app.icon) + '\n';
    }
    return text;
}

std::vector<InstalledApp> parseInstalled(std::string_view text)
{
    std::vector<InstalledApp> apps;
    for (const std::string_view line : splitOn(text, '\n')) {
        const auto fields = splitOn(line, '\t');
        if (fields.size() != 5 && fields.size() != 6)
            continue;
        InstalledApp app;
        app.package = fields[0];
        app.layer = fields[1];
        app.name = fields[2];
        app.command = fields[3];
        for (const std::string_view id : splitOn(fields[4], ' ')) {
            if (!id.empty())
                app.appIds.emplace_back(id);
        }
        if (fields.size() == 6)
            app.icon = fields[5];
        apps.push_back(std::move(app));
    }
    return apps;
}

std::string formatCatalog(const std::vector<InstalledApp> &apps)
{
    std::string text = "{\n    \"apps\": [";
    bool first = true;
    for (const InstalledApp &app : apps) {
        if (app.name.empty())
            continue;
        text += first ? "\n" : ",\n";
        first = false;
        text += "        { \"name\": " + jsonString(app.name) +
                ", \"command\": " + jsonString(app.command) + ", \"appIds\": [";
        for (size_t i = 0; i < app.appIds.size(); ++i)
            text += (i ? ", " : "") + jsonString(app.appIds[i]);
        text += "]";
        if (!app.icon.empty())
            text += ", \"icon\": " + jsonString(app.icon);
        text += " }";
    }
    return text + (first ? "]\n}\n" : "\n    ]\n}\n");
}

namespace {

std::vector<std::string> splitText(std::string_view text, char separator)
{
    std::vector<std::string> parts;
    for (size_t start = 0; start <= text.size();) {
        const size_t end = std::min(text.find(separator, start), text.size());
        if (end > start)
            parts.emplace_back(text.substr(start, end - start));
        start = end + 1;
    }
    return parts;
}

} // namespace

std::vector<StoreEntry> parseStore(std::string_view text)
{
    std::vector<StoreEntry> store;
    for (const std::string &line : splitText(text, '\n')) {
        const std::vector<std::string> fields = splitText(line, '\t');
        if (line.front() == '#' || fields.size() < 3)
            continue;
        StoreEntry entry{fields[0], fields[1], splitText(fields[2], ' ')};
        const bool valid = validPackageName(entry.id, PackageKind::Deb) &&
                           std::all_of(entry.packages.begin(), entry.packages.end(),
                                       [](const std::string &package) {
                                           return validPackageName(package, PackageKind::Deb);
                                       });
        if (valid && !entry.packages.empty())
            store.push_back(std::move(entry));
    }
    return store;
}

const StoreEntry *findStoreEntry(const std::vector<StoreEntry> &store, std::string_view name)
{
    const auto it = std::find_if(store.begin(), store.end(), [&](const StoreEntry &entry) {
        return entry.id == name || entry.packages.front() == name;
    });
    return it == store.end() ? nullptr : &*it;
}

std::vector<std::string> parseStoreRequest(std::string_view text)
{
    std::vector<std::string> names;
    for (std::string &name : splitText(text, ',')) {
        if (!validPackageName(name, PackageKind::Deb))
            return {};
        if (std::find(names.begin(), names.end(), name) == names.end())
            names.push_back(std::move(name));
    }
    return names;
}

} // namespace ankaros
