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

std::optional<int> dnfPercent(std::string_view line)
{
    if (line.empty() || line.front() != '[')
        return std::nullopt;
    const size_t slash = line.find('/');
    const size_t end = line.find(']');
    if (slash == std::string_view::npos || end == std::string_view::npos || slash > end)
        return std::nullopt;
    const auto number = [](std::string_view text) {
        while (!text.empty() && text.front() == ' ')
            text.remove_prefix(1);
        int value = text.empty() ? -1 : 0;
        for (const char c : text) {
            if (c < '0' || c > '9' || value > 100000)
                return -1;
            value = value * 10 + (c - '0');
        }
        return value;
    };
    const int done = number(line.substr(1, slash - 1));
    const int total = number(line.substr(slash + 1, end - slash - 1));
    if (done < 0 || total <= 0 || done > total)
        return std::nullopt;
    return static_cast<int>(static_cast<long long>(done) * 100 / total);
}

std::optional<int> plainPercent(std::string_view line)
{
    while (!line.empty() && line.front() == ' ')
        line.remove_prefix(1);
    if (!line.empty() && line.back() == '%')
        line.remove_suffix(1);
    if (line.empty() || line.size() > 3)
        return std::nullopt;
    int value = 0;
    for (const char c : line) {
        if (c < '0' || c > '9')
            return std::nullopt;
        value = value * 10 + (c - '0');
    }
    return value <= 100 ? std::optional<int>(value) : std::nullopt;
}

std::string shortPackageName(std::string_view path)
{
    const size_t slash = path.rfind('/');
    if (slash != std::string_view::npos)
        path.remove_prefix(slash + 1);
    if (path.ends_with(".rpm")) {
        // ad-sürüm-yayın.mimari.rpm: ad da - içerebilir, sondan iki bölüm atılır
        path.remove_suffix(4);
        for (int i = 0; i < 2 && path.rfind('-') != std::string_view::npos; ++i)
            path = path.substr(0, path.rfind('-'));
    } else {
        path = path.substr(0, path.find('_'));
    }
    std::string name(path);
    if (name.size() > 4 && name.ends_with(".deb"))
        name.resize(name.size() - 4);
    for (char &c : name) {
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f)
            c = ' ';
    }
    return name.empty() ? "paket" : name;
}

} // namespace ankaros
