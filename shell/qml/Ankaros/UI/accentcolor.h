#pragma once

#include <QColor>
#include <QList>

// Vurgu renginin hesabı (karar 0020). Qt Quick'e bağlı değil, birim testi doğrudan kullanır.
// Renkler algısal olarak düzgün OKLab/OKLCH uzayında işlenir: açıklık değişince ton ve canlılık
// gözle görüldüğü gibi korunur.
namespace ankaros::accent {

struct WeightedColor
{
    QColor color;
    qreal weight = 1; // rengin ekranda kapladığı alan ve opaklığı
};

// Duvar kağıdından vurgu rengi: renkler tonlarına göre gruplanır, her renk ağırlığı ve canlılığı
// (chroma) kadar oy verir, en çok oyu alan tonun ortalaması seçilir. Canlılık belli bir aralığa,
// açıklık orta bir değere getirilir. Hiç renkli renk yoksa (gri tonlar) fallback() döner.
QColor fromWallpaper(const QList<WeightedColor> &colors);

// Rengi yüzeyin üzerinde okunur yapar: kontrast minContrast'tan azsa açıklığı (ton ve canlılık
// korunarak) yüzeyin tersi yönünde, gereken en az miktarda değiştirir. Yeterliyse renk aynen döner.
QColor legible(const QColor &color, const QColor &surface, qreal minContrast = 3.0);

// Vurgunun üstündeki yazı rengi: beyaz yeterince okunuyorsa beyaz, değilse daha okunur olanı.
QColor textOn(const QColor &accent);

// WCAG kontrast oranı (1-21)
qreal contrast(const QColor &a, const QColor &b);

// Duvar kağıdında renk yoksa: "Ankara Taşı" vurgusu
QColor fallback();

} // namespace ankaros::accent
