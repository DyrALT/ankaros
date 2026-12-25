#include "check.h"
#include "updatestate.h"

using namespace ankaros;

static void readsManifest()
{
    const auto manifest =
        parseManifest("surum = 0.8.0\nmimari = aarch64\ndosya = ankaros-0.8.0.img.zst\n"
                      "boyut = 137108377\nyenilik = Ses seçimi\nyenilik = Sekmeler\n");
    CHECK(manifest.valid());
    CHECK_EQ(manifest.version, "0.8.0");
    CHECK_EQ(manifest.file, "ankaros-0.8.0.img.zst");
    CHECK(manifest.size == 137108377);
    CHECK(manifest.notes.size() == 2);
    CHECK_EQ(manifest.notes[1], "Sekmeler");
    CHECK(!parseManifest("").valid());
    CHECK(!parseManifest("surum = 1\ndosya = ../x\nboyut = 5\n").valid());
    CHECK(!parseManifest("surum = 1; rm\ndosya = x\nboyut = 5\n").valid());
    CHECK(!parseManifest("surum = 1.0.0\ndosya = x\nboyut = -5\n").valid());
}

static void readsStatus()
{
    auto status = parseStatus("destek=evet\nsurum=0.7.0\noteki=\nacilamadi=0.8.0");
    CHECK_EQ(status["destek"], "evet");
    CHECK_EQ(status["oteki"], "");
    CHECK_EQ(status["acilamadi"], "0.8.0");
}

static void comparesVersions()
{
    CHECK(isNewer("0.10.0", "0.9.9"));
    CHECK(isNewer("1.0.0", "0.9.9"));
    CHECK(!isNewer("0.7.0", "0.7.0"));
    CHECK(!isNewer("0.6.9", "0.7.0"));
}

int main()
{
    readsManifest();
    readsStatus();
    comparesVersions();
    return check::result("updates_test");
}
