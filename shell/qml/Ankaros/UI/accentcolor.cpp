#include "accentcolor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace ankaros::accent {

namespace {

// Vurgunun açıklığı (OKLCH L) ve canlılık aralığı. Ankara Taşı paletinden tasarımdaki #c0674e'ye
// yakın bir renk çıkacak şekilde seçildi.
constexpr qreal accentLightness = 0.62;
constexpr qreal minChroma = 0.10;
constexpr qreal maxChroma = 0.17;
// Bundan az canlı renkler gri sayılır, oy vermez
constexpr qreal grayChroma = 0.02;
constexpr int hueBins = 24; // 15 derecelik dilimler

struct Lab
{
    qreal L, a, b;
};

struct Rgb
{
    qreal r, g, b; // doğrusal sRGB, 0-1 (gamut dışında taşabilir)
};

qreal toLinear(qreal c)
{
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

qreal fromLinear(qreal c)
{
    return c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1 / 2.4) - 0.055;
}

Rgb linearRgb(const QColor &color)
{
    const QColor rgb = color.toRgb();
    return {toLinear(rgb.redF()), toLinear(rgb.greenF()), toLinear(rgb.blueF())};
}

// Björn Ottosson, "A perceptual color space for image processing" (2020)
Lab toLab(const QColor &color)
{
    const auto [r, g, b] = linearRgb(color);
    const qreal l = std::cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
    const qreal m = std::cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
    const qreal s = std::cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    return {0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
            1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
            0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s};
}

Rgb fromLab(const Lab &lab)
{
    const qreal l = std::pow(lab.L + 0.3963377774 * lab.a + 0.2158037573 * lab.b, 3);
    const qreal m = std::pow(lab.L - 0.1055613458 * lab.a - 0.0638541728 * lab.b, 3);
    const qreal s = std::pow(lab.L - 0.0894841775 * lab.a - 1.2914855480 * lab.b, 3);
    return {4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
            -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
            -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s};
}

Rgb fromLch(qreal L, qreal C, qreal h)
{
    return fromLab({L, C * std::cos(h), C * std::sin(h)});
}

bool inGamut(const Rgb &rgb)
{
    constexpr qreal e = 1e-4;
    return rgb.r >= -e && rgb.r <= 1 + e && rgb.g >= -e && rgb.g <= 1 + e && rgb.b >= -e &&
           rgb.b <= 1 + e;
}

// OKLCH'den sRGB'ye. Renk ekranda gösterilemiyorsa ton ve açıklık korunup canlılık azaltılır.
QColor fromLchClipped(qreal L, qreal C, qreal h)
{
    if (!inGamut(fromLch(L, C, h))) {
        qreal low = 0, high = C;
        for (int i = 0; i < 24; ++i) {
            const qreal middle = (low + high) / 2;
            (inGamut(fromLch(L, middle, h)) ? low : high) = middle;
        }
        C = low;
    }
    const Rgb rgb = fromLch(L, C, h);
    const auto channel = [](qreal c) {
        return std::clamp(fromLinear(std::clamp(c, 0.0, 1.0)), 0.0, 1.0);
    };
    return QColor::fromRgbF(float(channel(rgb.r)), float(channel(rgb.g)), float(channel(rgb.b)));
}

qreal luminance(const QColor &color)
{
    const auto [r, g, b] = linearRgb(color);
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

} // namespace

QColor fallback()
{
    return QColor(0xc0, 0x67, 0x4e);
}

qreal contrast(const QColor &a, const QColor &b)
{
    const qreal first = luminance(a), second = luminance(b);
    return (std::max(first, second) + 0.05) / (std::min(first, second) + 0.05);
}

QColor fromWallpaper(const QList<WeightedColor> &colors)
{
    struct Vote
    {
        int bin;
        qreal weight;
        Lab lab;
    };
    std::array<qreal, hueBins> bins{};
    QList<Vote> votes;
    for (const WeightedColor &entry : colors) {
        if (!entry.color.isValid() || entry.weight <= 0)
            continue;
        const Lab lab = toLab(entry.color);
        const qreal chroma = std::hypot(lab.a, lab.b);
        if (chroma < grayChroma)
            continue;
        qreal hue = std::atan2(lab.b, lab.a);
        if (hue < 0)
            hue += 2 * std::numbers::pi;
        const int bin = std::min(int(hue / (2 * std::numbers::pi) * hueBins), hueBins - 1);
        const qreal weight = entry.weight * chroma;
        bins[bin] += weight;
        votes.push_back({bin, weight, lab});
    }
    if (votes.isEmpty())
        return fallback();

    // Komşu dilimler de yarım oyla sayılır: sınıra düşen benzer tonlar bölünmesin
    const auto score = [&](int i) {
        return bins[i] + 0.5 * (bins[(i + hueBins - 1) % hueBins] + bins[(i + 1) % hueBins]);
    };
    int best = 0;
    for (int i = 1; i < hueBins; ++i)
        if (score(i) > score(best))
            best = i;

    // Seçilen dilim ve komşularındaki renklerin ağırlıklı ortalaması
    qreal total = 0, a = 0, b = 0;
    for (const Vote &vote : votes) {
        const int distance =
            std::min((vote.bin - best + hueBins) % hueBins, (best - vote.bin + hueBins) % hueBins);
        if (distance > 1)
            continue;
        total += vote.weight;
        a += vote.weight * vote.lab.a;
        b += vote.weight * vote.lab.b;
    }
    a /= total;
    b /= total;
    // Duvar kağıtlarının renkleri yumuşak: ortalama biraz canlandırılır
    const qreal chroma = std::clamp(std::hypot(a, b) * 1.4, minChroma, maxChroma);
    return fromLchClipped(accentLightness, chroma, std::atan2(b, a));
}

QColor legible(const QColor &color, const QColor &surface, qreal minContrast)
{
    if (!color.isValid() || contrast(color, surface) >= minContrast)
        return color;
    const Lab lab = toLab(color);
    const qreal chroma = std::hypot(lab.a, lab.b);
    const qreal hue = std::atan2(lab.b, lab.a);
    // Açık yüzeyde koyulaştır, koyu yüzeyde aç. Arama aralığının bir ucu yeterli (siyah ya da
    // beyaz), öteki yetersiz (rengin kendisi).
    const bool darken = luminance(surface) > 0.18;
    qreal enough = darken ? 0 : 1, notEnough = lab.L;
    for (int i = 0; i < 24; ++i) {
        const qreal middle = (enough + notEnough) / 2;
        (contrast(fromLchClipped(middle, chroma, hue), surface) >= minContrast ? enough
                                                                               : notEnough) =
            middle;
    }
    return fromLchClipped(enough, chroma, hue);
}

QColor textOn(const QColor &accent)
{
    const QColor white(0xff, 0xff, 0xff);
    const QColor dark(0x1d, 0x1b, 0x19); // Theme.color.textPrimary (açık tema)
    const qreal onWhite = contrast(accent, white);
    return onWhite >= 3.0 || onWhite >= contrast(accent, dark) ? white : dark;
}

} // namespace ankaros::accent
