// Aramaların ortak kuralı (searchtext.h)
#include "searchtext.h"

#include <cstdio>

using namespace ankaros::searchtext;

namespace {
int failures = 0;
void check(bool ok, const char *what, int line)
{
    if (!ok) {
        ++failures;
        std::fprintf(stderr, "searchtext_test.cpp:%d: başarısız: %s\n", line, what);
    }
}
} // namespace
#define CHECK(expr) check((expr), #expr, __LINE__)

int main()
{
    CHECK(fold(QStringLiteral("ıIİi şŞ ğĞ üÜ öÖ çÇ")) == QStringLiteral("iiii ss gg uu oo cc"));
    CHECK(fold(QStringLiteral("Café Señor")) == QStringLiteral("cafe senor"));
    // Ayrık yazılmış işaretler (Mac'ten gelen dosya adları)
    CHECK(fold(QStringLiteral("O\u0308zgec\u0327mis\u0327")) == QStringLiteral("ozgecmis"));
    // Doğu Asya yazıları olduğu gibi kalır: か ile が, 가 ile 각 ayrı harflerdir
    CHECK(fold(QStringLiteral("東京旅行")) == QStringLiteral("東京旅行"));
    CHECK(fold(QStringLiteral("が")) == QStringLiteral("が"));
    CHECK(fold(QStringLiteral("여행 사진")) == QStringLiteral("여행 사진"));
    CHECK(rank(QStringLiteral("か"), QStringLiteral("がく")) == -1);
    CHECK(rank(QStringLiteral("가"), QStringLiteral("각")) == -1);
    CHECK(rank(QStringLiteral("旅行"), QStringLiteral("東京旅行.pdf")) == 1);

    CHECK(words(QStringLiteral("  Duvar   KAĞIDI ")) ==
          QStringList({QStringLiteral("duvar"), QStringLiteral("kagidi")}));

    const QString query = QStringLiteral("duvar kagidi");
    CHECK(rank(query, QStringLiteral("Duvar kağıdı")) == 0);
    CHECK(rank(query, QStringLiteral("Kilit ekranında duvar kağıdı")) == 1);
    CHECK(rank(query, QStringLiteral("Vurgu rengi"), QStringLiteral("renk duvar kağıdı")) == 2);
    CHECK(rank(query, QStringLiteral("Duvar"), QStringLiteral("resim")) == -1);
    CHECK(rank(QStringLiteral("MUZIK"), QStringLiteral("Müzik")) == 0);
    CHECK(rank(QStringLiteral("ışık"), QStringLiteral("Isik")) == 0);
    CHECK(rank(QStringLiteral("  "), QStringLiteral("Müzik")) == -1);

    if (failures == 0)
        std::puts("searchtext_test: tamam");
    return failures == 0 ? 0 : 1;
}
