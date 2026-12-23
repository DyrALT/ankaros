#include "check.h"
#include "volume.h"

using namespace ankaros;

static void readsUdevData()
{
    const auto info = parseUdevData("S:disk/by-label/KINGSTON\nE:ID_FS_TYPE=vfat\n"
                                    "E:ID_FS_LABEL=TATIL_2026\nE:ID_FS_LABEL_ENC=TATIL\\x202026\n");
    CHECK_EQ(info.type, "vfat");
    CHECK_EQ(info.label, "TATIL 2026");
    CHECK(!info.efi);
    CHECK(parseUdevData("E:ID_PART_ENTRY_TYPE=c12a7328-f81f-11d2-ba4b-00a0c93ec93b\n").efi);
    CHECK_EQ(parseUdevData("E:ID_FS_LABEL=yalin\n").label, "yalin");
    CHECK_EQ(decodeUdevString("a\\x2"), "a\\x2");
    CHECK_EQ(decodeUdevString("a\\xzz"), "a\\xzz");
}

static void namesFolders()
{
    CHECK_EQ(folderName("KINGSTON"), "KINGSTON");
    CHECK_EQ(folderName("Tatil Fotoğrafları"), "Tatil Fotoğrafları");
    CHECK_EQ(folderName("../../etc"), "etc");
    CHECK_EQ(folderName(".."), "USB Bellek");
    CHECK_EQ(folderName(" \n\x1b"), "USB Bellek");
    CHECK_EQ(folderName(""), "USB Bellek");
    CHECK_EQ(folderName("a\tb\xc2\x85"), "ab");
    CHECK_EQ(folderName("a\xff"), "a_");
    CHECK_EQ(uniqueName("A", [](const std::string &name) { return name == "A" || name == "A 2"; }),
             "A 3");
}

static void choosesMountSettings()
{
    CHECK_EQ(mountSettings("ntfs", 1000, 1000).driver, "ntfs3");
    CHECK(mountSettings("vfat", 1000, 100).options.starts_with("uid=1000,gid=100,"));
    CHECK_EQ(mountSettings("ext3", 1, 1).driver, "ext4");
    CHECK(mountSettings("crypto_LUKS", 1, 1).driver.empty());
}

static void readsMountInfo()
{
    const auto entries =
        parseMountInfo("22 1 254:0 / / rw - ext4 /dev/root rw\n"
                       "40 22 8:1 / /run/media/USB\\040Bellek rw shared:1 - vfat /dev/sdb1 rw\n");
    CHECK_EQ(entries.size(), 2u);
    CHECK_EQ(entries[1].device, "8:1");
    CHECK_EQ(entries[1].target, "/run/media/USB Bellek");
}

int main()
{
    readsUdevData();
    namesFolders();
    choosesMountSettings();
    readsMountInfo();
    return check::result("disks_test");
}
