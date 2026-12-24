# Ankaros.Files: klasör listesi, dosya işlemleri ve dosya bileşenleri (docs/dosyalar.md). Dosyalar
# uygulaması ve masaüstü kullanır. Hedefin adı ankaros_files olamaz: Qt, kaynak adlarında uygulamanınkiyle
# (ankaros-files) aynı sayıyor ve statik derlemede birinin dosyaları kayboluyor.
if(ANKAROS_SHELL_SHARED)
    qt_add_library(ankaros_filelib SHARED)
else()
    qt_add_library(ankaros_filelib STATIC)
endif()

qt_add_qml_module(ankaros_filelib
    URI Ankaros.Files
    VERSION 1.0
    DEPENDENCIES Ankaros.UI
    QML_FILES
        ConflictDialog.qml
        DetailsDialog.qml
        DragPreview.qml
        FileIcon.qml
        FileMenu.qml
        FileMouseArea.qml
        FileTile.qml
        JobCard.qml
        MessageDialog.qml
        NameField.qml
        OpenDialogs.qml
    SOURCES
        archives.h
        archives.cpp
        filemanager.h
        filemanager.cpp
        fileoperations.h
        fileoperations.cpp
        filetypes.h
        filetypes.cpp
        foldermodel.h
        foldermodel.cpp
    RESOURCES
        icons/archive.svg
        icons/audio.svg
        icons/code.svg
        icons/document.svg
        icons/folder.svg
        icons/image.svg
        icons/package.svg
        icons/pdf.svg
        icons/unknown.svg
        icons/video.svg
)

target_link_libraries(ankaros_filelib PRIVATE Qt6::Quick LibArchive::LibArchive)
# searchtext.h (ortak arama kuralı)
target_include_directories(ankaros_filelib PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../UI)
ankaros_install_qml_module(ankaros_filelib Ankaros/Files)
