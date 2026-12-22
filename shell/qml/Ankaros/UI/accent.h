#pragma once

#include <QColor>
#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// Vurgu rengi hesabının QML yüzü (karar 0020). Hesabın kendisi accentcolor.h'de. Theme bunu
// kullanır: Theme.color.accent duvar kağıdından ya da kullanıcının seçtiği renkten türetilir.
class Accent : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;

    // entries: [[renk, ağırlık], ...] (WallpaperPalettes.weightedColors)
    Q_INVOKABLE QColor fromWallpaper(const QVariantList &entries) const;
    Q_INVOKABLE QColor legible(const QColor &color, const QColor &surface) const;
    Q_INVOKABLE QColor textOn(const QColor &accent) const;
};
