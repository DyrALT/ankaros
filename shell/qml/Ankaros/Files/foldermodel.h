#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QPointer>
#include <QSet>
#include <QThread>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <memory>

// Bir klasörün içindekiler ve seçim. Dosyalar uygulaması ve masaüstü kullanır (docs/dosyalar.md).
// Klasör değişince liste kendiliğinden güncellenir, seçim ve kaydırma korunur. Yol çöp kutusuysa
// tarih silinme tarihi, origin eski yeridir. query doluysa alt klasörlerde de aranır.
class FolderModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY pathChanged)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    // name, date, type, size
    Q_PROPERTY(QString sortKey READ sortKey NOTIFY sortChanged)
    Q_PROPERTY(bool descending READ descending NOTIFY sortChanged)
    Q_PROPERTY(bool showHidden READ showHidden WRITE setShowHidden NOTIFY showHiddenChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool searching READ searching NOTIFY searchingChanged)
    // Klasör açılamadıysa nedeni
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(bool trash READ isTrash NOTIFY pathChanged)

    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)
    // Seçili dosyaların toplam boyutu. Seçimde klasör varsa boş: içi sayılmaz.
    Q_PROPERTY(QString selectedSize READ selectedSize NOTIFY selectionChanged)
    // Klavyenin ve Shift+tıklamanın başladığı satır, yoksa -1
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY selectionChanged)

public:
    enum Role
    {
        PathRole = Qt::UserRole + 1,
        NameRole,
        FolderRole,
        IconRole,
        TypeRole,
        SizeRole,
        DateRole,
        OriginRole,
        SelectedRole,
    };

    explicit FolderModel(QObject *parent = nullptr);
    ~FolderModel() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString path() const { return m_path; }
    void setPath(const QString &path);
    QString query() const { return m_query; }
    void setQuery(const QString &query);
    QString sortKey() const { return m_sortKey; }
    bool descending() const { return m_descending; }
    bool showHidden() const { return m_showHidden; }
    void setShowHidden(bool show);
    int count() const { return int(m_entries.size()); }
    bool searching() const { return m_searching; }
    QString error() const { return m_error; }
    bool isTrash() const;
    int selectedCount() const { return int(m_selected.size()); }
    QString selectedSize() const;
    int currentIndex() const;

    // Aynı sütun yeniden istenirse yön değişir
    Q_INVOKABLE void sortBy(const QString &key);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE QString pathAt(int row) const;
    Q_INVOKABLE bool isFolder(int row) const;
    Q_INVOKABLE bool isSelected(int row) const;
    Q_INVOKABLE int indexOf(const QString &path) const;

    Q_INVOKABLE QStringList selectedPaths() const;
    Q_INVOKABLE void select(int row);
    Q_INVOKABLE void toggle(int row);
    Q_INVOKABLE void selectTo(int row);
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();
    // Seçim dikdörtgeni: verilen satırlar, keep ise base'e eklenerek
    Q_INVOKABLE void selectRows(const QList<int> &rows, const QStringList &base);
    // Dosyalar henüz listede olmayabilir (yeni oluşturuldular), görününce seçilirler
    Q_INVOKABLE void selectPaths(const QStringList &paths);
    // Harfe basınca o harfle başlayan sonraki dosya
    Q_INVOKABLE int findByPrefix(const QString &prefix) const;

signals:
    void pathChanged();
    void queryChanged();
    void sortChanged();
    void showHiddenChanged();
    void countChanged();
    void searchingChanged();
    void errorChanged();
    void selectionChanged();
    // selectPaths ile istenen dosyalar listeye geldi
    void revealed(int row);

private:
    struct Entry
    {
        QString path;
        QString name;
        QString origin;
        QString icon;
        QString type;
        QDateTime time;
        qint64 size = 0;
        bool folder = false;

        bool operator==(const Entry &other) const = default;
    };

    static Entry makeEntry(const QFileInfo &file);
    QList<Entry> readFolder();
    void startSearch();
    void stopSearch();
    void apply(QList<Entry> entries);
    bool lessThan(const Entry &a, const Entry &b) const;
    void setSelection(QSet<QString> selected);
    void setError(const QString &error);

    QString m_path;
    QString m_query;
    QString m_sortKey = QStringLiteral("name");
    QString m_error;
    QString m_current;
    QList<Entry> m_entries;
    QSet<QString> m_selected;
    QStringList m_wanted;
    QFileSystemWatcher m_watcher;
    QTimer m_refresh;
    QPointer<QThread> m_search;
    std::shared_ptr<std::atomic<bool>> m_searchCancelled;
    bool m_descending = false;
    bool m_showHidden = false;
    bool m_searching = false;
};
