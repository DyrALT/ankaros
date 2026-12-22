#include "sessionconfig.h"

#include "config.h"

#include <algorithm>
#include <cctype>

namespace ankaros {

SessionConfig parseSessionConfig(const std::string &text)
{
    const Config config = parseConfig(text);
    const std::string scale = config.value("scale");
    return {config.value("autologin"), scale == "1" ? 1 : scale == "2" ? 2 : 0};
}

namespace {

// shell.conf'un (Qt'nin INI biçimi) [appearance] bölümündeki bir değer
std::string appearanceValue(const std::string &shellConf, const std::string &wanted)
{
    std::string section, result;
    size_t start = 0;
    while (start < shellConf.size()) {
        const size_t end = std::min(shellConf.find('\n', start), shellConf.size());
        const std::string_view line = trim(std::string_view(shellConf).substr(start, end - start));
        start = end + 1;
        if (line.starts_with('[') && line.ends_with(']')) {
            section = std::string(line.substr(1, line.size() - 2));
            continue;
        }
        const size_t equals = line.find('=');
        if (section == "appearance" && equals != std::string_view::npos &&
            trim(line.substr(0, equals)) == wanted)
            result = std::string(trim(line.substr(equals + 1)));
    }
    return result;
}

} // namespace

std::vector<std::string> greeterAppearance(const std::string &shellConf)
{
    const std::string darkMode = appearanceValue(shellConf, "darkMode");
    const std::string wallpaper = appearanceValue(shellConf, "wallpaper");
    const std::string onLock = appearanceValue(shellConf, "wallpaperOnLock");
    std::vector<std::string> environment;
    if (darkMode == "true" || darkMode == "false")
        environment.push_back("ANKAROS_DARK_MODE=" + darkMode);
    // Yalnızca bilinen adlar iletilir: dosya kullanıcının, içeriği güvenilmez
    const bool known = wallpaper == "ankara-tasi" || wallpaper == "bozkir" ||
                       wallpaper == "kehribar" || wallpaper == "gece";
    if (onLock != "false" && known)
        environment.push_back("ANKAROS_WALLPAPER=" + wallpaper);
    // Vurgu rengi yalnızca kullanıcı seçtiyse ve "#rrggbb" biçimindeyse (karar 0020). Seçmediyse
    // giriş ekranı onu kendi duvar kağıdından türetir.
    std::string accent = appearanceValue(shellConf, "accentColor");
    if (accent.size() == 9 && accent.front() == '"' && accent.back() == '"')
        accent = accent.substr(1, 7); // Qt bazı değerleri tırnakla yazar
    const bool color = accent.size() == 7 && accent[0] == '#' &&
                       std::all_of(accent.begin() + 1, accent.end(),
                                   [](unsigned char c) { return std::isxdigit(c) != 0; });
    if (appearanceValue(shellConf, "accentMode") == "custom" && color)
        environment.push_back("ANKAROS_ACCENT=" + accent);
    return environment;
}

std::vector<std::string> keyboardEnvironment(const std::string &shellConf, bool greeter)
{
    const std::string layout = appearanceValue(shellConf, "keyboardLayout");
    std::vector<std::string> environment;
    if (layout == "tr")
        environment = {"XKB_DEFAULT_LAYOUT=tr"};
    else if (layout == "tr-f")
        environment = {"XKB_DEFAULT_LAYOUT=tr", "XKB_DEFAULT_VARIANT=f"};
    else if (layout == "us")
        environment = {"XKB_DEFAULT_LAYOUT=us"};
    else
        return {};
    if (greeter)
        environment.push_back("ANKAROS_KEYBOARD_LAYOUT=" + layout);
    return environment;
}

std::string formatSessionConfig(const SessionConfig &config)
{
    return "# ankaros oturum ayarları (docs/oturum.md). Ayarlar › Kullanıcı'dan da değiştirilir.\n"
           "# Açılışta şifre sorulmadan oturum açılacak kullanıcı. Boşsa giriş ekranı açılır.\n"
           "autologin = " +
           config.autologin +
           "\n"
           "# Arayüz ölçeği: auto (2560 piksel ve daha geniş ekranlarda 2), 1 ya da 2.\n"
           "scale = " +
           (config.scale == 0 ? std::string("auto") : std::to_string(config.scale)) + "\n";
}

int displayScale(const std::string &mode, int configured)
{
    if (configured == 1 || configured == 2)
        return configured;
    const size_t separator = mode.find('x');
    if (separator == std::string::npos || separator == 0)
        return 1;
    int width = 0;
    for (size_t i = 0; i < separator; ++i) {
        if (mode[i] < '0' || mode[i] > '9')
            return 1;
        width = width * 10 + (mode[i] - '0');
        if (width > 100000)
            return 1;
    }
    return width >= 2560 ? 2 : 1;
}

} // namespace ankaros
