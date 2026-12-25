#include "updatestate.h"

#include "command.h"
#include "config.h"

#include <array>
#include <cstdlib>

namespace ankaros {

namespace {
// Gösterilen satır sayısı sınırlı: bildirim imzalı olsa da sayfaya sığmalı
constexpr size_t maximumNotes = 12;

bool isVersion(const std::string &text)
{
    return !text.empty() && text.size() < 32 &&
           text.find_first_not_of("0123456789.") == std::string::npos;
}

std::array<long, 3> parts(const std::string &version)
{
    std::array<long, 3> numbers{};
    const char *text = version.c_str();
    for (long &number : numbers) {
        char *end = nullptr;
        number = std::strtol(text, &end, 10);
        if (*end != '.')
            break;
        text = end + 1;
    }
    return numbers;
}
} // namespace

UpdateManifest parseManifest(const std::string &text)
{
    UpdateManifest manifest;
    const Config config = parseConfig(text);
    const std::string version = config.value("surum");
    manifest.file = config.value("dosya");
    manifest.size = std::strtoll(config.value("boyut").c_str(), nullptr, 10);
    if (!isVersion(version) || manifest.file.empty() || manifest.file.front() == '.' ||
        manifest.file.find_first_of("/ \t%?#") != std::string::npos || manifest.size <= 0)
        return {};
    manifest.version = version;
    for (const std::string &note : config.values("yenilik")) {
        if (!note.empty() && manifest.notes.size() < maximumNotes)
            manifest.notes.push_back(stripControlCharacters(note));
    }
    return manifest;
}

std::map<std::string, std::string> parseStatus(const std::string &text)
{
    std::map<std::string, std::string> status;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos)
            end = text.size();
        const std::string line = text.substr(start, end - start);
        const size_t separator = line.find('=');
        if (separator != std::string::npos)
            status[line.substr(0, separator)] = line.substr(separator + 1);
        start = end + 1;
    }
    return status;
}

bool isNewer(const std::string &a, const std::string &b)
{
    return parts(a) > parts(b);
}

} // namespace ankaros
