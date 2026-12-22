// .deb başlığının okunması (debpackage.h)
#include "debpackage.h"

#include <QBuffer>

#include <cstdio>

static int failures = 0;
#define CHECK(e)                                                                                   \
    do {                                                                                           \
        if (!(e)) {                                                                                \
            ++failures;                                                                            \
            std::fprintf(stderr, "%s:%d: başarısız: %s\n", __FILE__, __LINE__, #e);                \
        }                                                                                          \
    } while (false)

static QByteArray arMember(const QByteArray &name, const QByteArray &data)
{
    QByteArray header = name.leftJustified(48) + QByteArray::number(data.size()).leftJustified(10);
    return header + "`\n" + data + (data.size() % 2 ? "\n" : "");
}

static QByteArray tarFile(const QByteArray &name, const QByteArray &data)
{
    QByteArray header(512, '\0');
    header.replace(0, name.size(), name);
    const QByteArray size = QByteArray::number(data.size(), 8).rightJustified(11, '0');
    header.replace(124, size.size(), size);
    return header + data + QByteArray((512 - data.size() % 512) % 512, '\0');
}

static DebPackage::Member read(QByteArray bytes)
{
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    return DebPackage::controlMember(buffer);
}

int main()
{
    const QByteArray control = "Package: code\nVersion: 1.2-3\nInstalled-Size: 421888\n"
                               "Maintainer: Microsoft <a@b.c>\nDescription: Kod\n uzun: satır\n";
    const QByteArray tar =
        tarFile("./", "") + tarFile("./postinst", "abc") + tarFile("./control", control);
    const QByteArray deb = "!<arch>\n" + arMember("debian-binary", "2.0\n") +
                           arMember("_imza", "tek") + arMember("control.tar", tar);

    const DebPackage::Member member = read(deb);
    CHECK(member.name == "control.tar");
    CHECK(member.data == tar);
    CHECK(DebPackage::controlText(member.data) == control);
    const auto fields = DebPackage::parseControl(control);
    CHECK(fields.value("Package") == "code");
    CHECK(fields.value("Installed-Size") == "421888");
    CHECK(fields.value("Maintainer") == "Microsoft <a@b.c>");
    CHECK(!fields.contains(" uzun"));

    // Bozuk dosyalar
    CHECK(read("").name.isEmpty());
    CHECK(read("PK\3\4 zip değil").name.isEmpty());
    CHECK(read(deb.left(200)).name.isEmpty());
    CHECK(read("!<arch>\n" + arMember("data.tar", "x")).name.isEmpty());
    CHECK(read(QByteArray("!<arch>\n") + QByteArray("control.tar").leftJustified(48) +
               QByteArray("9999999999") + "`\n")
              .name.isEmpty());
    CHECK(DebPackage::controlText(tar.left(700)).isEmpty());
    CHECK(DebPackage::controlText(QByteArray(1024, 'x')).isEmpty());
    CHECK(DebPackage::controlText({}).isEmpty());

    if (failures == 0)
        std::puts("debpackage_test: bütün testler geçti");
    return failures == 0 ? 0 : 1;
}
