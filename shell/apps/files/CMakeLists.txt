# Dosyalar (docs/dosyalar.md): dosya yöneticisi. Ankaros.Files, Ankaros.System ve Ankaros.UI'yi kullanır.
qt_add_executable(ankaros-files MACOSX_BUNDLE main.cpp)

qt_add_qml_module(ankaros-files
    URI Ankaros.Apps.Files
    VERSION 1.0
    QML_FILES
        Main.qml
        FilesPanel.qml
        Sidebar.qml
        Toolbar.qml
        FileGrid.qml
        FileList.qml
        FileMenu.qml
        JobCard.qml
)

target_link_libraries(ankaros-files PRIVATE Qt6::Quick)
if(NOT ANKAROS_SHELL_SHARED)
    target_link_libraries(ankaros-files PRIVATE ankaros_uiplugin ankaros_filelibplugin)
    target_compile_definitions(ankaros-files PRIVATE ANKAROS_SHELL_STATIC)
endif()

install(TARGETS ankaros-files
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
