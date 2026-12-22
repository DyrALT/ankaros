#include "progress.h"

#include <algorithm>

namespace ankaros {

namespace {

// "45.2" -> 45. Yalnızca rakam ve en çok bir nokta kabul edilir, sonuç 0-100 arasındadır.
std::optional<int> percentValue(std::string_view text)
{
    int value = 0;
    bool digits = false;
    bool fraction = false;
    for (const char c : text) {
        if (c == '.' && !fraction) {
            fraction = true;
        } else if (c >= '0' && c <= '9') {
            digits = true;
            if (!fraction)
                value = std::min(value * 10 + (c - '0'), 1000);
        } else {
            return std::nullopt;
        }
    }
    if (!digits)
        return std::nullopt;
    return std::min(value, 100);
}

} // namespace

std::optional<int> curlPercent(std::string_view line)
{
    while (!line.empty() && line.back() == ' ')
        line.remove_suffix(1);
    if (line.empty() || line.back() != '%')
        return std::nullopt;
    line.remove_suffix(1);
    const size_t space = line.find_last_of(" #");
    if (space != std::string_view::npos) {
        // Çubuğun kendisi yalnızca boşluk ve # içerir, başka bir satır (ör. hata) sayılmaz
        if (line.substr(0, space).find_first_not_of(" #") != std::string_view::npos)
            return std::nullopt;
        line.remove_prefix(space + 1);
    }
    return percentValue(line);
}

std::optional<int> aptPercent(std::string_view line)
{
    if (!line.starts_with("dlstatus:") && !line.starts_with("pmstatus:"))
        return std::nullopt;
    // İlk alan tür, ikincisi sıra ya da paket adı. Paket adı mimari de içerebilir (libc6:arm64), bu
    // yüzden sonraki ilk sayı aranır.
    size_t start = line.find(':', line.find(':') + 1);
    while (start != std::string_view::npos) {
        const size_t end = line.find(':', start + 1);
        if (end == std::string_view::npos)
            return std::nullopt;
        if (const auto value = percentValue(line.substr(start + 1, end - start - 1)))
            return value;
        start = end;
    }
    return std::nullopt;
}

std::string shortPackageName(std::string_view path)
{
    const size_t slash = path.rfind('/');
    if (slash != std::string_view::npos)
        path.remove_prefix(slash + 1);
    std::string name(path.substr(0, path.find('_')));
    if (name.size() > 4 && name.ends_with(".deb"))
        name.resize(name.size() - 4);
    for (char &c : name) {
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f)
            c = ' ';
    }
    return name.empty() ? "paket" : name;
}

} // namespace ankaros
