# Paket Merkezi (docs/paket-merkezi.md). Ankaros.UI ve Ankaros.System modüllerini kullanır.
qt_add_executable(ankaros-packages MACOSX_BUNDLE main.cpp)

qt_add_qml_module(ankaros-packages
    URI Ankaros.Apps.Packages
    VERSION 1.0
    QML_FILES
        Main.qml
        Format.js
        PackagesPanel.qml
        AppsPage.qml
        AppPage.qml
        DiscoverPage.qml
        LayersPage.qml
        ListRow.qml
        PickDialog.qml
        PasswordDialog.qml
)

target_link_libraries(ankaros-packages PRIVATE Qt6::Quick)
if(NOT ANKAROS_SHELL_SHARED)
    target_link_libraries(ankaros-packages PRIVATE ankaros_uiplugin ankaros_systemplugin)
    target_compile_definitions(ankaros-packages PRIVATE ANKAROS_SHELL_STATIC)
endif()

install(TARGETS ankaros-packages
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
