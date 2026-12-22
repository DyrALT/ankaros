// Vurgu renginin hesabı (accentcolor.h, karar 0020)
#include "accentcolor.h"

#include <cstdio>

using namespace ankaros::accent;

namespace {
int failures = 0;
void check(bool ok, const char *what, int line)
{
    if (!ok) {
        ++failures;
        std::fprintf(stderr, "accentcolor_test.cpp:%d: başarısız: %s\n", line, what);
    }
}

// İki renk arasındaki en büyük kanal farkı (0-255)
int distance(const QColor &a, const QColor &b)
{
    return std::max({std::abs(a.red() - b.red()), std::abs(a.green() - b.green()),
                     std::abs(a.blue() - b.blue())});
}

const QColor lightSurface("#fbfaf8"); // Theme.color.surfaceWindow
const QColor darkSurface("#201e1d");
} // namespace
#define CHECK(expr) check((expr), #expr, __LINE__)

int main()
{
    // Kontrast: siyah-beyaz 21, aynı renk 1
    CHECK(qAbs(contrast(Qt::black, Qt::white) - 21) < 0.01);
    CHECK(qAbs(contrast(lightSurface, lightSurface) - 1) < 0.01);

    // Ankara Taşı (açık): renkli lekeler turuncu, sonuç tasarımdaki vurguya yakın
    const QColor ankara = fromWallpaper({{QColor("#f4e3dc"), 648000},
                                         {QColor("#e2c3b6"), 648000},
                                         {QColor("#d98b73"), 0.75 * 1120 * 1120},
                                         {QColor("#f5d6b8"), 0.9 * 1120 * 1120},
                                         {QColor("#b9a3c9"), 0.55 * 1000 * 1000},
                                         {QColor("#fff1e8"), 0.9 * 920 * 920}});
    CHECK(distance(ankara, fallback()) < 16);

    // Gece (koyu): mavi lekeler baskın, sonuç mavi
    const QColor night = fromWallpaper({{QColor("#0f1220"), 648000},
                                        {QColor("#1c1f36"), 648000},
                                        {QColor("#2d3466"), 0.9 * 1120 * 1120},
                                        {QColor("#4a2d5c"), 0.75 * 1060 * 1060},
                                        {QColor("#1f2a4a"), 0.9 * 1120 * 1120}});
    CHECK(night.blue() > night.red() && night.blue() > night.green());
    CHECK(contrast(night, darkSurface) >= 3);

    // Az alanlı ama canlı renk, çok alanlı soluk rengi geçebilir; ama alan da önemli
    const QColor big = fromWallpaper({{QColor("#3f7fc6"), 10}, {QColor("#c0392b"), 1}});
    CHECK(big.blue() > big.red());

    // Hiç renk yoksa (gri tonlar, geçersiz renk, sıfır ağırlık) Ankara Taşı
    CHECK(fromWallpaper({{QColor("#808080"), 1}, {QColor("#ffffff"), 1}}) == fallback());
    CHECK(fromWallpaper({{QColor(), 1}, {QColor("#ff0000"), 0}}) == fallback());
    CHECK(fromWallpaper({}) == fallback());

    // Okunurluk: yeterli kontrastlı renk aynen kalır
    CHECK(legible(fallback(), lightSurface) == fallback());
    // Açık sarı açık yüzeyde koyulaşır, ton korunur (hâlâ sarımsı: kırmızı ve yeşil mavinin
    // üstünde)
    const QColor yellow = legible(QColor("#ffe066"), lightSurface);
    CHECK(contrast(yellow, lightSurface) >= 3);
    CHECK(contrast(yellow, lightSurface) < 3.2); // gereğinden fazla değil
    CHECK(yellow.red() > yellow.blue() && yellow.green() > yellow.blue());
    // Koyu lacivert koyu yüzeyde açılır
    const QColor navy = legible(QColor("#1a2050"), darkSurface);
    CHECK(contrast(navy, darkSurface) >= 3);
    CHECK(navy.blue() > navy.red());

    // Vurgunun üstündeki yazı: koyu vurguda beyaz, çok açık vurguda koyu
    CHECK(textOn(fallback()) == QColor(Qt::white));
    CHECK(textOn(QColor("#ffe066")) != QColor(Qt::white));

    return failures == 0 ? 0 : 1;
}
