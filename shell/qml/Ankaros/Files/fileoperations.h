#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

#include <atomic>
#include <functional>

// Dosya işlemleri: kopyalama, taşıma, çöp kutusu (docs/dosyalar.md). Arayüz ve iş parçacığı
// içermez, uzun işlemler FileManager'ın iş parçacığında çalışır. İşlevler başarısız olunca
// kullanıcıya gösterilecek metni, başarılı olunca boş metin döndürür.
namespace fileoperations {

// Süren işin ilerlemesi ve durdurulması. advanced, yazılan bayt sayısıyla çağrılır.
struct Context
{
    std::function<void(qint64)> advanced;
    const std::atomic<bool> *cancelled = nullptr;

    bool stopped() const { return cancelled && cancelled->load(); }
};

// Bir ad dosya adı olabilir mi. Olamazsa nedeni.
QString nameError(const QString &name);
// Klasörde kullanılmayan bir ad: "rapor.pdf" varsa "rapor 2.pdf"
QString freeName(const QString &folder, const QString &name);
// Öğe var mı (kırık sembolik bağlantı da vardır)
bool exists(const QString &path);
// path, folder'ın kendisi ya da içindeki bir şey mi
bool isInside(const QString &path, const QString &folder);
// Dosyaların toplam boyutu, bayt
qint64 totalSize(const QStringList &paths, const std::atomic<bool> *cancelled = nullptr);

// target henüz yokken. Kopya gizli, geçici bir adla yapılır, bitince asıl adını alır: yarım kalan
// bir kopya klasörde görünmez.
QString copy(const QString &source, const QString &target, const Context &context = {});
// Aynı dosya sistemindeyse yeniden adlandırır, değilse kopyalayıp kaynağı siler
QString move(const QString &source, const QString &target, const Context &context = {});
// Kalıcı olarak siler. Sembolik bağlantının gösterdiği yere dokunmaz.
QString remove(const QString &path);

// Çöp kutusu (freedesktop.org Trash 1.0): ~/.local/share/Trash/files ve info. Masaüstü
// uygulamalarının sildikleri de oradadır.
struct TrashEntry
{
    QString path;     // çöp kutusundaki dosya
    QString original; // silinmeden önceki yolu, bilinmiyorsa boş
    QDateTime deleted;
};
QString trashFolder(); // files klasörü
QString moveToTrash(const QString &path, const Context &context = {});
QList<TrashEntry> trashEntries();
// restored: geri yüklenen dosyanın yolu (eski yerinde aynı adlı bir dosya varsa yeni bir ad alır)
QString restore(const QString &trashedPath, QString *restored = nullptr);
// Çöp kutusundaki bir öğeyi kaydıyla birlikte kalıcı olarak siler
QString removeFromTrash(const QString &trashedPath);

} // namespace fileoperations
