#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

// Bütün aramaların ortak kuralı: büyük/küçük harf, ı/i ve harflerin işaretleri (ş/s, ğ/g, ü/u, ö/o,
// ç/c, é/e) fark etmez. "duvar kagidi" "Duvar kağıdı"nı bulur. Yalnızca başlık dosyasıdır: Mağaza
// ve Dosyalar da kütüphaneye bağlanmadan kullanır.
namespace ankaros::searchtext {

// Karşılaştırılacak metin. Yalnızca Latin harflerindeki birleşen işaretler atılır, Japonca (が) ve
// Korece harfler birleşik kalır.
inline QString fold(const QString &text)
{
    QString result;
    const QString decomposed = text.normalized(QString::NormalizationForm_D);
    result.reserve(decomposed.size());
    for (const QChar c : decomposed) {
        if (c >= QChar(0x0300) && c <= QChar(0x036F))
            continue;
        result += c == QChar(0x0131) ? QLatin1Char('i') : c;
    }
    return result.toLower().normalized(QString::NormalizationForm_C);
}

// Aranan kelimeler, karşılaştırmaya hazır
inline QStringList words(const QString &query)
{
    return fold(query).simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
}

// Eşleşmenin yeri, küçük olan önce gösterilir: 0 başlık arananla başlıyor, 1 bütün kelimeler
// başlıkta, 2 bazıları yalnızca diğer yazılarda (anahtar kelimeler), -1 eşleşmiyor
inline int rank(const QString &query, const QString &title, const QString &other = {})
{
    const QStringList wanted = words(query);
    if (wanted.isEmpty())
        return -1;
    const QString name = fold(title);
    if (name.startsWith(wanted.join(QLatin1Char(' '))))
        return 0;
    const QString rest = fold(other);
    int result = 1;
    for (const QString &word : wanted) {
        if (name.contains(word))
            continue;
        if (!rest.contains(word))
            return -1;
        result = 2;
    }
    return result;
}

} // namespace ankaros::searchtext

// Aynı kural QML'de
class SearchText : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;

    Q_INVOKABLE static int rank(const QString &query, const QString &title,
                                const QString &other = {})
    {
        return ankaros::searchtext::rank(query, title, other);
    }
};
