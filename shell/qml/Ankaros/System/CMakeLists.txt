# Ankaros.System: sistem servislerinin istemcileri (karar 0013). Session (ankaros-session), Network
# (ankaros-network), AppCatalog (uygulama listesi), SystemInfo (Ayarlar › Hakkında), Battery (alt çubuktaki pil), Audio (ses düzeyi, docs/ses.md), Packages (Paket Merkezi, docs/paket-merkezi.md),
# Disks (USB bellekler, docs/dosyalar.md), Updates (sistem güncellemeleri, docs/guncelleme.md). Compositor, kabuk ve uygulamalar bunları kullanır.
# Linux'ta C++ sınıfları servislerin Unix soketlerine bağlanır. Mac önizlemesinde aynı adlı sahte QML
# nesneleri (Session.qml, Network.qml) kullanılır, böylece arayüz servisler olmadan da denenebilir.
if(ANKAROS_SHELL_SHARED)
    qt_add_library(ankaros_system SHARED)
else()
    qt_add_library(ankaros_system STATIC)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    qt_add_qml_module(ankaros_system
        URI Ankaros.System
        VERSION 1.0
        SOURCES
            appcatalog.h
            appcatalog.cpp
            disks.h
            disks.cpp
            network.h
            network.cpp
            session.h
            session.cpp
            socketrequest.h
            socketrequest.cpp
            systeminfo.h
            systeminfo.cpp
            battery.h
            battery.cpp
            audio.h
            audio.cpp
            debpackage.h
            debpackage.cpp
            appimagefile.h
            appimagefile.cpp
            packages.h
            packages.cpp
            rpmpackage.h
            rpmpackage.cpp
            storecatalog.h
            storecatalog.cpp
            storedata.h
            storedata.cpp
            updates.h
            updates.cpp
    )
else()
    set_source_files_properties(Session.qml Network.qml SystemInfo.qml Battery.qml Audio.qml Packages.qml Disks.qml Updates.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
    qt_add_qml_module(ankaros_system
        URI Ankaros.System
        VERSION 1.0
        QML_FILES
            Session.qml
            Network.qml
            SystemInfo.qml
            Battery.qml
            Audio.qml
            Packages.qml
            Disks.qml
            Updates.qml
        SOURCES
            appcatalog.h
            appcatalog.cpp
            storecatalog.h
            storecatalog.cpp
            storedata.h
            storedata.cpp
    )
endif()

# Uygulama listesi /etc/ankaros/apps.json'dan okunur, dosya yoksa (Mac önizlemesi) modüle gömülü olandan
qt_add_resources(ankaros_system "apps"
    PREFIX "/qt/qml/Ankaros/System"
    FILES apps.json
)

# Mağaza: seçilmiş uygulamalar ve simgeleri (docs/paket-merkezi.md, "Katalog")
file(GLOB store_icons RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS magaza/*.png)
qt_add_resources(ankaros_system "store"
    PREFIX "/qt/qml/Ankaros/System"
    FILES magaza.tsv ${store_icons}
)

target_link_libraries(ankaros_system PRIVATE Qt6::Quick)
# searchtext.h (ortak arama kuralı)
target_include_directories(ankaros_system PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../UI)
ankaros_install_qml_module(ankaros_system Ankaros/System)
