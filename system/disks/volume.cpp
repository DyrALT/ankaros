#include "volume.h"

#include <cstdlib>
#include <sstream>

namespace ankaros {

namespace {

// Geçerli bir UTF-8 dizisinin uzunluğu, geçersizse 0
size_t sequenceLength(const std::string &text, size_t start)
{
    const auto byte = [&](size_t i) { return static_cast<unsigned char>(text[i]); };
    const unsigned char first = byte(start);
    const size_t length = first < 0x80                    ? 1
                          : first >= 0xc2 && first < 0xe0 ? 2
                          : first >= 0xe0 && first < 0xf0 ? 3
                          : first >= 0xf0 && first < 0xf5 ? 4
                                                          : 0;
    if (length == 0 || start + length > text.size())
        return 0;
    for (size_t i = 1; i < length; ++i) {
        if ((byte(start + i) & 0xc0) != 0x80)
            return 0;
    }
    return length;
}

// "\040" ve "\x20" kaçışları
std::string unescape(const std::string &text, bool octal)
{
    std::string result;
    for (size_t i = 0; i < text.size(); ++i) {
        const size_t digits = i + 1;
        if (text[i] == '\\' && i + 3 < text.size() && (octal || text[digits] == 'x')) {
            const std::string number = octal ? text.substr(digits, 3) : text.substr(digits + 1, 2);
            char *end = nullptr;
            const long value = std::strtol(number.c_str(), &end, octal ? 8 : 16);
            if (end && *end == '\0' && value > 0 && value < 256) {
                result += static_cast<char>(value);
                i += 3;
                continue;
            }
        }
        result += text[i];
    }
    return result;
}

} // namespace

std::string decodeUdevString(const std::string &text)
{
    return unescape(text, false);
}

FilesystemInfo parseUdevData(const std::string &text)
{
    FilesystemInfo info;
    std::istringstream lines(text);
    std::string plainLabel;
    for (std::string line; std::getline(lines, line);) {
        const auto value = [&](const char *key) {
            const std::string prefix = std::string("E:") + key + "=";
            return line.starts_with(prefix) ? line.substr(prefix.size()) : std::string();
        };
        if (const std::string type = value("ID_FS_TYPE"); !type.empty())
            info.type = type;
        if (const std::string label = value("ID_FS_LABEL_ENC"); !label.empty())
            info.label = decodeUdevString(label);
        if (const std::string label = value("ID_FS_LABEL"); !label.empty())
            plainLabel = label;
        if (value("ID_PART_ENTRY_TYPE") == "c12a7328-f81f-11d2-ba4b-00a0c93ec93b")
            info.efi = true;
    }
    if (info.label.empty())
        info.label = plainLabel;
    return info;
}

std::string folderName(const std::string &label)
{
    std::string name;
    for (size_t i = 0; i < label.size();) {
        const size_t length = sequenceLength(label, i);
        const auto byte = static_cast<unsigned char>(label[i]);
        // C1 denetim karakterleri: U+0080-U+009F
        const bool control =
            byte < 0x20 || byte == 0x7f ||
            (length == 2 && byte == 0xc2 && static_cast<unsigned char>(label[i + 1]) < 0xa0);
        if (length == 0)
            name += '_';
        else if (!control && byte != '/')
            name += label.substr(i, length);
        i += length == 0 ? 1 : length;
    }
    const size_t first = name.find_first_not_of(" .");
    if (first == std::string::npos)
        return "USB Bellek";
    name = name.substr(first, name.find_last_not_of(' ') - first + 1);
    return name;
}

std::string uniqueName(const std::string &name,
                       const std::function<bool(const std::string &)> &taken)
{
    std::string candidate = name;
    for (int i = 2; taken(candidate); ++i)
        candidate = name + " " + std::to_string(i);
    return candidate;
}

MountSettings mountSettings(const std::string &type, unsigned uid, unsigned gid)
{
    const std::string owner =
        "uid=" + std::to_string(uid) + ",gid=" + std::to_string(gid) + ",fmask=0177,dmask=0077";
    // flush: yazılanlar bekletilmeden belleğe gider, çıkarırken az iş kalır
    if (type == "vfat")
        return {"vfat", owner + ",utf8=1,shortname=mixed,flush"};
    if (type == "exfat")
        return {"exfat", owner + ",iocharset=utf8"};
    if (type == "ntfs")
        return {"ntfs3", owner + ",iocharset=utf8"};
    if (type == "ext2" || type == "ext3" || type == "ext4")
        return {"ext4", ""};
    return {};
}

std::vector<MountEntry> parseMountInfo(const std::string &text)
{
    // 36 35 8:1 / /run/media/KINGSTON rw,noatime ... (boşluk "\040" yazılır)
    std::vector<MountEntry> entries;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        std::istringstream fields(line);
        std::string id, parent, device, root, target;
        if (fields >> id >> parent >> device >> root >> target)
            entries.push_back({device, unescape(target, true)});
    }
    return entries;
}

} // namespace ankaros
