#include "appimage.h"

#include "appstore.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace ankaros {

namespace {

constexpr std::string_view suffix = ".appimage";

uint64_t littleEndian(std::string_view data, size_t offset, size_t size)
{
    uint64_t value = 0;
    for (size_t i = size; i-- > 0;)
        value = value << 8 | static_cast<unsigned char>(data[offset + i]);
    return value;
}

std::string lower(std::string_view text)
{
    std::string out(text);
    for (char &c : out) {
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

// Adın değil, sürümün ya da mimarinin parçası mı
bool isBuildDetail(std::string_view word)
{
    const std::string text = lower(word);
    if (text.empty() || isDigit(text[0]) || (text.size() > 1 && text[0] == 'v' && isDigit(text[1])))
        return true;
    for (const char *known : {"linux", "arm64", "aarch64", "x86", "amd64", "x64", "latest"}) {
        if (text == known || text.starts_with(std::string(known) + '.'))
            return true;
    }
    return false;
}

} // namespace

AppImageInfo readAppImage(const ReadAt &readAt, uint64_t fileSize, uint16_t machine)
{
    constexpr size_t headerSize = 64;
    constexpr size_t sectionSize = 64;
    const std::string header = readAt(0, headerSize);
    const std::string_view elf("\x7f"
                               "ELF\x02\x01",
                               6); // 64 bit, küçük uçlu
    const AppImageInfo invalid = {"Geçerli bir AppImage değil", 0};
    if (header.size() != headerSize || !header.starts_with(elf) || header.substr(8, 2) != "AI")
        return invalid;
    if (header[10] != 2)
        return {"Eski AppImage biçimi desteklenmiyor", 0};
    if (littleEndian(header, 18, 2) != machine)
        return {"Bu AppImage başka bir işlemci için", 0};

    // Squashfs ELF'in bittiği yerdedir: bölüm tablosunun ya da son bölümün sonu, hangisi ilerideyse
    const uint64_t table = littleEndian(header, 40, 8);
    const uint64_t count = littleEndian(header, 60, 2);
    const uint64_t length = count * sectionSize;
    if (littleEndian(header, 58, 2) != sectionSize || count == 0 || table < headerSize ||
        table >= fileSize || length >= fileSize - table)
        return invalid;
    const std::string last = readAt(table + length - sectionSize, sectionSize);
    if (last.size() != sectionSize)
        return invalid;
    const uint64_t start = littleEndian(last, 24, 8);
    const uint64_t size = littleEndian(last, 32, 8);
    uint64_t offset = table + length;
    if (start < fileSize && size < fileSize - start)
        offset = std::max(offset, start + size);
    if (readAt(offset, 4) != "hsqs")
        return invalid;
    return {"", offset};
}

std::string appImageTitle(std::string_view path)
{
    const size_t slash = path.rfind('/');
    if (slash != std::string_view::npos)
        path.remove_prefix(slash + 1);
    if (lower(path).ends_with(suffix))
        path.remove_suffix(suffix.size());
    // İlk sözcük hep addır, sürüm ya da mimariyle başlayan ilk sözcükte ad biter
    size_t end = path.find_first_of("-_ ");
    while (end != std::string_view::npos) {
        const size_t next = path.find_first_of("-_ ", end + 1);
        if (isBuildDetail(path.substr(end + 1, next - end - 1)))
            break;
        end = next;
    }
    std::string title(path.substr(0, end));
    for (char &c : title) {
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f)
            c = ' ';
    }
    return title.empty() ? "AppImage" : title;
}

std::string appImagePackage(std::string_view path)
{
    const std::string title = lower(appImageTitle(path));
    std::string name;
    bool lost = false;
    for (const char c : title) {
        lost = lost || static_cast<unsigned char>(c) >= 0x80;
        const bool letter = (c >= 'a' && c <= 'z') || isDigit(c);
        if (letter)
            name += c;
        else if (!name.empty() && name.back() != '-')
            name += '-';
    }
    while (!name.empty() && name.back() == '-')
        name.pop_back();
    // ASCII dışı harfler atıldı: "Çizim" ile "Şizim" aynı paket olmasın
    if (lost) {
        char digest[10];
        snprintf(digest, sizeof digest, "%08x", static_cast<unsigned>(fnv1a(title)));
        name += (name.empty() ? "" : "-") + std::string(digest);
    }
    if (name.empty() || name.size() > 100)
        return {};
    return name + std::string(suffix);
}

std::string appImageCommand(std::string_view exec, const std::string &directory)
{
    // Sözcükler tırnaklarıyla ayrılır: "/opt/Bir Ad/program" --secenek
    std::vector<std::string> words;
    std::string word;
    bool quoted = false;
    for (size_t i = 0; i <= exec.size(); ++i) {
        if (i == exec.size() || (exec[i] == ' ' && !quoted)) {
            if (!word.empty())
                words.push_back(word);
            word.clear();
            continue;
        }
        if (exec[i] == '\\' && i + 1 < exec.size())
            word += exec[i++];
        else if (exec[i] == '"')
            quoted = !quoted;
        word += exec[i];
    }
    // Kapanmamış tırnak: seçenekler güvenle ayrılamaz
    if (quoted)
        words.clear();

    std::string command = "env APPDIR=" + directory;
    size_t next = 0;
    if (!words.empty() && (words[0] == "env" || words[0] == "/usr/bin/env")) {
        for (next = 1; next < words.size() && words[next].find('=') != std::string::npos; ++next)
            command += ' ' + words[next];
    }
    command += ' ' + directory + "/AppRun";
    for (++next; next < words.size(); ++next) {
        if (words[next] != "--no-sandbox")
            command += ' ' + words[next];
    }
    return command;
}

bool isAppImagePackage(std::string_view package)
{
    return package.size() > suffix.size() && package.ends_with(suffix);
}

} // namespace ankaros
