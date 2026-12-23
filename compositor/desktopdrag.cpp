#include "desktopdrag.h"

#include <QCoreApplication>
#include <QLoggingCategory>
#include <QMouseEvent>
#include <QSocketNotifier>
#include <QtWaylandCompositor/QWaylandClient>
#include <QtWaylandCompositor/QWaylandDrag>
#include <QtWaylandCompositor/QWaylandQuickItem>
#include <QtWaylandCompositor/QWaylandSeat>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include <wayland-client.h>

Q_LOGGING_CATEGORY(lcDrag, "ankaros.drag")

namespace {

constexpr char uriListType[] = "text/uri-list";
// Sürüklenen adres listesi için sınır (bozuk bir uygulama belleği doldurmasın)
constexpr qsizetype maxListSize = 4 * 1024 * 1024;

QList<QUrl> parseUriList(const QByteArray &data)
{
    QList<QUrl> urls;
    for (const QByteArray &line : data.split('\n')) {
        const QByteArray text = line.trimmed();
        if (!text.isEmpty() && !text.startsWith('#'))
            urls.append(QUrl::fromEncoded(text));
    }
    return urls;
}

// Pencerenin içinde, noktanın altındaki Wayland yüzeyi (iç içe olanların en üsttekisi)
QWaylandQuickItem *surfaceItemAt(QQuickItem *item, const QPointF &scenePosition)
{
    const QList<QQuickItem *> children = item->childItems();
    for (auto child = children.crbegin(); child != children.crend(); ++child) {
        if (!(*child)->isVisible())
            continue;
        if (QWaylandQuickItem *found = surfaceItemAt(*child, scenePosition))
            return found;
    }
    auto *surfaceItem = qobject_cast<QWaylandQuickItem *>(item);
    if (surfaceItem && surfaceItem->surface() &&
        surfaceItem->contains(surfaceItem->mapFromScene(scenePosition)))
        return surfaceItem;
    return nullptr;
}

} // namespace

// Compositor'ın kendi soketine bağlanan istemci. Aynı iş parçacığında çalıştığı için hiçbir yerde
// beklemez (roundtrip yok): olaylar geldikçe işlenir.
struct DesktopDrag::Client
{
    explicit Client(DesktopDrag *owner)
        : owner(owner)
    {}

    ~Client()
    {
        delete reader;
        if (readFd >= 0)
            close(readFd);
        delete notifier;
        if (display)
            wl_display_disconnect(display);
    }

    bool connect(const QByteArray &socketName)
    {
        display = wl_display_connect(socketName.constData());
        if (!display)
            return false;
        wl_registry *registry = wl_display_get_registry(display);
        static const wl_registry_listener listener = {
            [](void *data, wl_registry *registry, uint32_t name, const char *interface,
               uint32_t version) {
                static_cast<Client *>(data)->bind(registry, name, interface, version);
            },
            [](void *, wl_registry *, uint32_t) {}};
        wl_registry_add_listener(registry, &listener, this);
        notifier = new QSocketNotifier(wl_display_get_fd(display), QSocketNotifier::Read);
        QObject::connect(notifier, &QSocketNotifier::activated, owner, [this] { dispatch(); });
        wl_display_flush(display);
        return true;
    }

    void dispatch()
    {
        // Okunacak veri olduğu biliniyor, beklemez
        if (wl_display_dispatch(display) < 0) {
            qCWarning(lcDrag) << "Masaüstü istemcisinin bağlantısı koptu:" << strerror(errno);
            notifier->setEnabled(false);
            broken = true;
            return;
        }
        wl_display_flush(display);
    }

    void bind(wl_registry *registry, uint32_t name, const char *interface, uint32_t version)
    {
        if (!strcmp(interface, wl_compositor_interface.name)) {
            compositor = static_cast<wl_compositor *>(
                wl_registry_bind(registry, name, &wl_compositor_interface, 1));
        } else if (!strcmp(interface, wl_seat_interface.name) && !seat) {
            seat = static_cast<wl_seat *>(wl_registry_bind(registry, name, &wl_seat_interface, 1));
        } else if (!strcmp(interface, wl_data_device_manager_interface.name) && version >= 3) {
            manager = static_cast<wl_data_device_manager *>(
                wl_registry_bind(registry, name, &wl_data_device_manager_interface, 3));
        }
        if (!compositor || !seat || !manager || device)
            return;
        surface = wl_compositor_create_surface(compositor);
        device = wl_data_device_manager_get_data_device(manager, seat);
        static const wl_data_device_listener listener = {
            [](void *data, wl_data_device *, wl_data_offer *offer) {
                static_cast<Client *>(data)->newOffer(offer);
            },
            [](void *data, wl_data_device *, uint32_t serial, wl_surface *, wl_fixed_t x,
               wl_fixed_t y,
               wl_data_offer *offer) { static_cast<Client *>(data)->enter(serial, x, y, offer); },
            [](void *data, wl_data_device *) { static_cast<Client *>(data)->clearOffer(); },
            [](void *data, wl_data_device *, uint32_t, wl_fixed_t x, wl_fixed_t y) {
                static_cast<Client *>(data)->position =
                    QPointF(wl_fixed_to_double(x), wl_fixed_to_double(y));
            },
            [](void *data, wl_data_device *) { static_cast<Client *>(data)->drop(); },
            [](void *data, wl_data_device *, wl_data_offer *) {
                static_cast<Client *>(data)->clearOffer();
            }};
        wl_data_device_add_listener(device, &listener, this);
    }

    bool ready() const { return device && !broken; }

    // Masaüstünden uygulamaya

    void startDrag(const QByteArray &list)
    {
        destroySource();
        uriList = list;
        source = wl_data_device_manager_create_data_source(manager);
        static const wl_data_source_listener listener = {
            [](void *, wl_data_source *, const char *) {},
            [](void *data, wl_data_source *, const char *, int32_t fd) {
                static_cast<Client *>(data)->send(fd);
            },
            [](void *data, wl_data_source *) { static_cast<Client *>(data)->destroySource(); },
            [](void *, wl_data_source *) {},
            [](void *data, wl_data_source *) { static_cast<Client *>(data)->destroySource(); },
            [](void *, wl_data_source *, uint32_t) {}};
        wl_data_source_add_listener(source, &listener, this);
        wl_data_source_offer(source, uriListType);
        wl_data_source_set_actions(source, WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY |
                                               WL_DATA_DEVICE_MANAGER_DND_ACTION_MOVE);
        wl_data_device_start_drag(device, source, surface, nullptr, 0);
        wl_display_flush(display);
    }

    void send(int fd)
    {
        // Compositor beklememeli: karşı taraf okumuyorsa kalanı yazılmaz. Boru 64 KB alır.
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
        const ssize_t written = write(fd, uriList.constData(), size_t(uriList.size()));
        if (written != uriList.size())
            qCWarning(lcDrag) << "Sürüklenen liste tam gönderilemedi:" << written << "/"
                              << uriList.size();
        close(fd);
    }

    void destroySource()
    {
        if (source)
            wl_data_source_destroy(source);
        source = nullptr;
    }

    // Uygulamadan masaüstüne

    void newOffer(wl_data_offer *newOffer)
    {
        clearOffer();
        offer = newOffer;
        hasFiles = false;
        static const wl_data_offer_listener listener = {
            [](void *data, wl_data_offer *, const char *type) {
                if (!strcmp(type, uriListType))
                    static_cast<Client *>(data)->hasFiles = true;
            },
            [](void *, wl_data_offer *, uint32_t) {}, [](void *, wl_data_offer *, uint32_t) {}};
        wl_data_offer_add_listener(offer, &listener, this);
    }

    void enter(uint32_t serial, wl_fixed_t x, wl_fixed_t y, wl_data_offer *entered)
    {
        position = QPointF(wl_fixed_to_double(x), wl_fixed_to_double(y));
        if (!entered || entered != offer)
            return;
        wl_data_offer_accept(offer, serial, hasFiles ? uriListType : nullptr);
        wl_data_offer_set_actions(offer,
                                  hasFiles ? WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY |
                                                 WL_DATA_DEVICE_MANAGER_DND_ACTION_MOVE
                                           : WL_DATA_DEVICE_MANAGER_DND_ACTION_NONE,
                                  hasFiles ? WL_DATA_DEVICE_MANAGER_DND_ACTION_MOVE
                                           : WL_DATA_DEVICE_MANAGER_DND_ACTION_NONE);
    }

    void clearOffer()
    {
        if (offer)
            wl_data_offer_destroy(offer);
        offer = nullptr;
    }

    void drop()
    {
        int fds[2];
        if (!offer || !hasFiles || reader || pipe2(fds, O_CLOEXEC | O_NONBLOCK) < 0)
            return;
        // Yazan taraf uygulamaya gider, onun beklemesi sorun değil
        fcntl(fds[1], F_SETFL, 0);
        wl_data_offer_receive(offer, uriListType, fds[1]);
        close(fds[1]);
        // Bırakmanın ardından gelen leave bunu yok etmesin, okuma bitince kapatılır
        dropOffer = offer;
        offer = nullptr;
        received.clear();
        readFd = fds[0];
        const QPointF dropPosition = position;
        reader = new QSocketNotifier(readFd, QSocketNotifier::Read);
        QObject::connect(reader, &QSocketNotifier::activated, owner,
                         [this, dropPosition] { read(dropPosition); });
    }

    void read(const QPointF &dropPosition)
    {
        char buffer[4096];
        ssize_t size = 0;
        while ((size = ::read(readFd, buffer, sizeof buffer)) > 0) {
            received.append(buffer, size);
            if (received.size() > maxListSize)
                break;
        }
        if (size < 0 && (errno == EAGAIN || errno == EINTR))
            return;
        reader->setEnabled(false);
        reader->deleteLater();
        reader = nullptr;
        close(readFd);
        readFd = -1;
        if (size == 0)
            wl_data_offer_finish(dropOffer);
        wl_data_offer_destroy(dropOffer);
        dropOffer = nullptr;
        wl_display_flush(display);
        if (size == 0)
            emit owner->dropped(parseUriList(received), dropPosition);
    }

    DesktopDrag *owner;
    wl_display *display = nullptr;
    wl_compositor *compositor = nullptr;
    wl_seat *seat = nullptr;
    wl_data_device_manager *manager = nullptr;
    wl_data_device *device = nullptr;
    wl_surface *surface = nullptr;
    QSocketNotifier *notifier = nullptr;
    bool broken = false;

    wl_data_source *source = nullptr;
    QByteArray uriList;

    wl_data_offer *offer = nullptr;
    wl_data_offer *dropOffer = nullptr;
    bool hasFiles = false;
    QPointF position;
    QSocketNotifier *reader = nullptr;
    int readFd = -1;
    QByteArray received;
};

DesktopDrag::DesktopDrag(QObject *parent)
    : QObject(parent)
{}

DesktopDrag::~DesktopDrag() = default;

void DesktopDrag::setCompositor(QWaylandQuickCompositor *compositor)
{
    if (m_compositor == compositor)
        return;
    m_compositor = compositor;
    emit compositorChanged();
}

void DesktopDrag::open()
{
    if (m_client || !m_compositor || !m_compositor->defaultSeat())
        return;
    connect(m_compositor, &QWaylandCompositor::surfaceCreated, this,
            [this](QWaylandSurface *surface) {
                // Yalnızca compositor'ın kendi süreci: istemcinin tek yüzeyi
                if (surface->client() && surface->client()->processId() == getpid())
                    m_surface = surface;
            });
    connect(m_compositor->defaultSeat()->drag(), &QWaylandDrag::dragStarted, this,
            &DesktopDrag::dragStarted);
    qApp->installEventFilter(this);
    m_client = std::make_unique<Client>(this);
    if (!m_client->connect(m_compositor->socketName()))
        qCWarning(lcDrag) << "Masaüstü istemcisi bağlanamadı, pencerelerle dosya sürüklenemez";
}

void DesktopDrag::start(const QString &uriList)
{
    if (!m_client || !m_client->ready() || !m_surface || m_fromApp)
        return;
    m_starting = true;
    m_started = false;
    m_dropWhenStarted = false;
    m_window = nullptr;
    m_client->startDrag(uriList.toLatin1());
}

// Bir istemcinin start_drag isteği compositor'a ulaştı
void DesktopDrag::dragStarted()
{
    if (!m_starting) {
        setFromApp(true);
        // İmleç bu arada durmuş olabilir, yeni bir hareket beklenmez
        emit moved(m_position);
        return;
    }
    m_starting = false;
    m_started = true;
    if (m_window)
        move(m_position, m_window);
    if (m_dropWhenStarted)
        finish(m_position, m_window);
}

void DesktopDrag::move(const QPointF &position, QQuickItem *window)
{
    setPosition(position);
    m_window = window;
    if (!m_started)
        return;
    QWaylandDrag *drag = m_compositor->defaultSeat()->drag();
    if (QWaylandQuickItem *item = window ? surfaceItemAt(window, position) : nullptr)
        drag->dragMove(item->surface(), item->mapToSurface(item->mapFromScene(position)));
    else
        drag->dragMove(nullptr, QPointF());
}

void DesktopDrag::finish(const QPointF &position, QQuickItem *window)
{
    move(position, window);
    if (m_starting) {
        m_dropWhenStarted = true;
        return;
    }
    if (!m_started)
        return;
    m_started = false;
    // Altında uygulama yoksa istemciye "iptal edildi" gider
    m_compositor->defaultSeat()->drag()->drop();
}

void DesktopDrag::hover(const QPointF &position, bool desktop)
{
    if (m_fromApp)
        m_compositor->defaultSeat()->drag()->dragMove(desktop ? m_surface.data() : nullptr,
                                                      position);
}

bool DesktopDrag::eventFilter(QObject *watched, QEvent *event)
{
    if (!watched->isWindowType())
        return false;
    if (event->type() == QEvent::MouseMove) {
        setPosition(static_cast<QMouseEvent *>(event)->scenePosition());
        // Pencerenin üstündeyken hedefi QWaylandQuickItem bulur, bu süzgeçten hemen sonra çalışır
        if (m_fromApp)
            emit moved(m_position);
    } else if (m_fromApp && event->type() == QEvent::MouseButtonRelease) {
        // Bırakmayı da QWaylandQuickItem yapar, durum ondan sonra kapansın
        QMetaObject::invokeMethod(this, [this] { setFromApp(false); }, Qt::QueuedConnection);
    }
    return false;
}

void DesktopDrag::setFromApp(bool fromApp)
{
    if (m_fromApp == fromApp)
        return;
    m_fromApp = fromApp;
    emit fromAppChanged();
}

void DesktopDrag::setPosition(const QPointF &position)
{
    if (m_position == position)
        return;
    m_position = position;
    emit positionChanged();
}
