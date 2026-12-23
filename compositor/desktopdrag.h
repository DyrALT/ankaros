#pragma once

#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QQuickItem>
#include <QUrl>
#include <QtQml/qqmlregistration.h>
#include <QtWaylandCompositor/QWaylandQuickCompositor>
#include <QtWaylandCompositor/QWaylandSurface>

#include <memory>

// Uygulama pencereleri ile masaüstü arasında dosya sürükleme (docs/dosyalar.md). Masaüstü bir
// Wayland istemcisi olmadığı için uygulamalar ona dosya bırakamaz, o da uygulamalara veremez. Bu
// sınıf compositor'a, kendi soketinden, masaüstünün yerine geçen küçük bir istemci bağlar:
// masaüstünden sürüklenen dosyalar öbür uygulamalara standart wl_data_source ile gider,
// uygulamaların bıraktıkları wl_data_offer ile gelir. İstemci hiçbir şey çizmez.
class DesktopDrag : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QWaylandQuickCompositor *compositor READ compositor WRITE setCompositor NOTIFY
                   compositorChanged)
    // Bir uygulamanın sürüklemesi sürüyor (masaüstünün kendi sürüklemesi değil)
    Q_PROPERTY(bool fromApp READ fromApp NOTIFY fromAppChanged)
    // Sürüklerken imlecin yeri (sahne koordinatları)
    Q_PROPERTY(QPointF position READ position NOTIFY positionChanged)

public:
    explicit DesktopDrag(QObject *parent = nullptr);
    ~DesktopDrag() override;

    QWaylandQuickCompositor *compositor() const { return m_compositor; }
    void setCompositor(QWaylandQuickCompositor *compositor);
    bool fromApp() const { return m_fromApp; }
    QPointF position() const { return m_position; }

    // İstemciyi compositor'a bağlar (soket açıldıktan sonra)
    Q_INVOKABLE void open();
    // Masaüstünden sürükleme: başlat, taşı, bırak. window: imlecin altındaki pencere, yoksa null
    Q_INVOKABLE void start(const QString &uriList);
    Q_INVOKABLE void move(const QPointF &position, QQuickItem *window);
    Q_INVOKABLE void finish(const QPointF &position, QQuickItem *window);
    // Uygulamanın sürüklediği şey boş masaüstünün üstünde (desktop) ya da kabuğun üstünde
    Q_INVOKABLE void hover(const QPointF &position, bool desktop);

signals:
    void compositorChanged();
    void fromAppChanged();
    void positionChanged();
    // Uygulamanın sürüklemesi sırasında imleç oynadı: QML nerede olduğuna bakıp hover() çağırır
    void moved(QPointF position);
    // Masaüstüne dosya bırakıldı
    void dropped(const QList<QUrl> &urls, QPointF position);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Client;

    void dragStarted();
    void setFromApp(bool fromApp);
    void setPosition(const QPointF &position);

    QPointer<QWaylandQuickCompositor> m_compositor;
    // Küçük istemcinin yüzeyi, sunucu tarafında
    QPointer<QWaylandSurface> m_surface;
    std::unique_ptr<Client> m_client;
    bool m_fromApp = false;
    // Masaüstünün sürüklemesi: istek soketten dönene kadar sunucuda başlamış sayılmaz
    bool m_starting = false;
    bool m_started = false;
    bool m_dropWhenStarted = false;
    QPointer<QQuickItem> m_window;
    QPointF m_position;
};
