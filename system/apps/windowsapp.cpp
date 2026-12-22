#include "windowsapp.h"

#include <algorithm>

namespace ankaros {

namespace {

std::string lower(std::string_view text)
{
    std::string out(text);
    for (char &c : out) {
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

} // namespace

std::vector<std::string> desktopArguments(std::string_view exec)
{
    // Genel kaçışlar: bütün dize değerlerinde geçerlidir
    std::string text;
    for (size_t i = 0; i < exec.size(); ++i) {
        if (exec[i] != '\\' || i + 1 == exec.size()) {
            text += exec[i];
            continue;
        }
        switch (exec[++i]) {
        case 's':
            text += ' ';
            break;
        case 'n':
            text += '\n';
            break;
        case 't':
            text += '\t';
            break;
        case 'r':
            text += '\r';
            break;
        case '\\':
            text += '\\';
            break;
        default:
            // Exec'in kendi kaçışı (ör. "\ "), aşağıda okunur
            text += '\\';
            text += exec[i];
        }
    }

    std::vector<std::string> arguments;
    std::string word;
    bool started = false;
    bool quoted = false;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '\\' && i + 1 < text.size()) {
            word += text[++i];
            started = true;
        } else if (c == '"') {
            quoted = !quoted;
            started = true;
        } else if (c == '%' && !quoted && i + 1 < text.size()) {
            if (text[++i] == '%') {
                word += '%';
                started = true;
            }
        } else if (c == ' ' && !quoted) {
            if (started)
                arguments.push_back(word);
            word.clear();
            started = false;
        } else {
            word += c;
            started = true;
        }
    }
    if (quoted)
        return {};
    if (started)
        arguments.push_back(word);
    return arguments;
}

bool validShortcutId(std::string_view id)
{
    if (id.empty() || id.size() > 512 || id.front() == '/' || id.front() == '-')
        return false;
    if (std::any_of(id.begin(), id.end(), [](char c) {
            return static_cast<unsigned char>(c) < 0x20 || c == 0x7f || c == '"' || c == '\\';
        }))
        return false;
    for (size_t start = 0; start <= id.size();) {
        const size_t end = std::min(id.find('/', start), id.size());
        const std::string_view part = id.substr(start, end - start);
        if (part.empty() || part == "." || part == "..")
            return false;
        start = end + 1;
    }
    return true;
}

InstalledApp makeWindowsApp(const std::string &id, const DesktopEntry &entry)
{
    InstalledApp app;
    app.package = id;
    app.layer = "windows";
    const std::string name = cleanText(entry.name);
    const std::string plain = lower(name);
    // Kurulum programları kaldırma kısayolu da ekler. Kaldırma Paket Merkezi'nden yapılır.
    const bool uninstaller =
        plain.starts_with("uninstall") || plain.ends_with("uninstall") || plain.ends_with("kaldır");
    if (!entry.application || entry.hidden || name.empty() || uninstaller || !validShortcutId(id) ||
        desktopArguments(entry.exec).empty())
        return app;
    app.name = name;
    app.command = "ankaros-windows --kisayol \"" + id + '"';
    // Wine pencerenin sınıfı olarak programın dosya adını verir (ör. 7zfm.exe)
    if (!entry.wmClass.empty())
        app.appIds.push_back(cleanText(entry.wmClass));
    return app;
}

bool isWindowsFile(std::string_view fileName)
{
    const std::string name = lower(fileName);
    return name.ends_with(".exe") || name.ends_with(".msi") || name.ends_with(".lnk") ||
           name.ends_with(".bat");
}

} // namespace ankaros
