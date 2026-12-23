#include "check.h"
#include "layer.h"

using namespace ankaros;

static void validatesLayerNames()
{
    CHECK(validLayerName("debian"));
    CHECK(validLayerName("fedora-41"));
    CHECK(!validLayerName(""));
    CHECK(!validLayerName("-x"));
    CHECK(!validLayerName("../etc"));
    CHECK(!validLayerName("deb/ian"));
    CHECK(!validLayerName("Debian"));
    CHECK(!validLayerName(std::string(33, 'a')));
    CHECK_EQ(layerRoot("debian"), "/var/lib/ankaros/katmanlar/debian/kok");
}

static void sharesPaths()
{
    // Root (apt): yalnızca aygıtlar, /proc, /sys, /tmp ve ad çözümü
    const auto system = sharedPaths("", "");
    CHECK_EQ(system.size(), 8u);
    CHECK(system[4].file);

    // Kullanıcı: ev klasörü ve Wayland soketinin klasörü de
    const auto user = sharedPaths("/home/ankaros", "/run/user/1000");
    CHECK_EQ(user.size(), 10u);
    CHECK_EQ(user[8].target, "/home/ankaros");
    CHECK_EQ(user[9].target, "/run/user/1000");

    // Katmanın tmpfs'leri dışındaki yerlere bağlanmaz
    CHECK_EQ(sharedPaths("/root", "/var/run").size(), 8u);
}

static void addsAccount()
{
    const std::string passwd = "root:x:0:0:root:/root:/bin/bash\nnobody:x:65534:65534::/:/bin/sh\n";
    const std::string entry = "ankaros:x:1000:1000:ankaros:/home/ankaros:/bin/bash";
    CHECK_EQ(withAccount(passwd, entry), entry + "\n" + passwd);
    CHECK_EQ(withAccount(entry + "\n" + passwd, entry), entry + "\n" + passwd);
    // Numara başka bir alanda geçiyorsa hesap var sayılmaz
    CHECK_EQ(withAccount("a:x:5:1000::/:/bin/sh", entry), entry + "\na:x:5:1000::/:/bin/sh");
    CHECK_EQ(withAccount("", "ankaros:x:1000:"), "ankaros:x:1000:\n");
    CHECK_EQ(withAccount(passwd, "bozuk"), passwd);
}

int main()
{
    validatesLayerNames();
    sharesPaths();
    addsAccount();
    return check::result("katman_test");
}
