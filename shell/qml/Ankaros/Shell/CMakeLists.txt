if(ANKAROS_SHELL_SHARED)
    qt_add_library(ankaros_shell SHARED)
else()
    qt_add_library(ankaros_shell STATIC)
endif()

qt_add_qml_module(ankaros_shell
    URI Ankaros.Shell
    VERSION 1.0
    DEPENDENCIES Ankaros.UI Ankaros.Files
    QML_FILES
        Desktop.qml
        DesktopFiles.qml
        DesktopMenu.qml
        DiskCards.qml
        LaunchCards.qml
        UpdateCards.qml
        NoticeCard.qml
        TaskBar.qml
        TaskItem.qml
        Clock.qml
        StartMenu.qml
        AppTile.qml
        RecommendedItem.qml
        WindowChrome.qml
        WindowSwitcher.qml
        CalendarPopup.qml
        QuickSettings.qml
        SettingsIndex.js
        BigClock.qml
        ErrorPill.qml
        FirstRun.qml
        GlassIconButton.qml
        LockBackground.qml
        LockScreen.qml
        LoginScreen.qml
        PasswordField.qml
        PowerMenu.qml
)

target_link_libraries(ankaros_shell PRIVATE Qt6::Quick ankaros_ui)

ankaros_install_qml_module(ankaros_shell Ankaros/Shell)
