#include "accent.h"

#include "accentcolor.h"

QColor Accent::fromWallpaper(const QVariantList &entries) const
{
    QList<ankaros::accent::WeightedColor> colors;
    for (const QVariant &entry : entries) {
        const QVariantList pair = entry.toList();
        if (pair.size() == 2)
            colors.push_back({pair[0].value<QColor>(), pair[1].toReal()});
    }
    return ankaros::accent::fromWallpaper(colors);
}

QColor Accent::legible(const QColor &color, const QColor &surface) const
{
    return ankaros::accent::legible(color, surface);
}

QColor Accent::textOn(const QColor &accent) const
{
    return ankaros::accent::textOn(accent);
}
