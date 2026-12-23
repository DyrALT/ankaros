#include "layer.h"

#include <algorithm>

namespace ankaros {

bool validLayerName(std::string_view name)
{
    if (name.empty() || name.size() > 32 || name.front() == '-')
        return false;
    return std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
    });
}

std::string layerRoot(std::string_view name)
{
    return std::string(layersDirectory) + "/" + std::string(name) + "/kok";
}

std::vector<SharedPath> sharedPaths(const std::string &home, const std::string &runtimeDir)
{
    std::vector<SharedPath> paths = {
        {"/dev", "/dev"},
        {"/proc", "/proc"},
        {"/sys", "/sys"},
        {"/tmp", "/tmp"},
        {"/etc/resolv.conf", "/etc/resolv.conf", true},
        // ankaros'un yazı tipleri: katmanın /run'ı boş bir tmpfs olduğu için yeri orada açılabilir.
        // fontconfig'e ank katman hazirla tanıtır.
        {"/usr/share/fonts/ankaros", "/run/ankaros/yazi-tipleri"},
        // Kullanıcıların Windows programları (docs/windows.md)
        {"/var/lib/ankaros/windows", "/run/ankaros/windows"},
        // USB bellekler (docs/dosyalar.md)
        {"/run/media", "/run/media"},
    };
    if (!home.empty() && home.starts_with("/home/"))
        paths.push_back({home, home});
    if (!runtimeDir.empty() && runtimeDir.starts_with("/run/user/"))
        paths.push_back({runtimeDir, runtimeDir});
    return paths;
}

namespace {

// passwd ve group satırının üçüncü alanı: uid ya da gid
std::string_view accountNumber(std::string_view line)
{
    for (int i = 0; i < 2; ++i) {
        const size_t colon = line.find(':');
        if (colon == std::string_view::npos)
            return {};
        line.remove_prefix(colon + 1);
    }
    return line.substr(0, line.find(':'));
}

} // namespace

std::string withAccount(const std::string &text, const std::string &entry)
{
    const std::string_view number = accountNumber(entry);
    if (number.empty())
        return text;
    for (size_t start = 0; start < text.size();) {
        const size_t end = std::min(text.find('\n', start), text.size());
        if (accountNumber(std::string_view(text).substr(start, end - start)) == number)
            return text;
        start = end + 1;
    }
    return entry + "\n" + text;
}

} // namespace ankaros
