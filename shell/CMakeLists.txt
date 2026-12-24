# ankaros masaüstü kabuğu ve ortak QML modülleri (karar 0013):
#   Ankaros.UI      tema, simgeler, ortak bileşenler (qml/Ankaros/UI)
#   Ankaros.System  sistem servislerinin istemcileri: oturum, ağ (qml/Ankaros/System)
#   Ankaros.Files   dosya listesi ve dosya işlemleri, Dosyalar uygulaması ve masaüstü (qml/Ankaros/Files)
#   Ankaros.Shell   masaüstü: alt çubuk, başlat paneli, giriş ve kilit ekranı (qml/Ankaros/Shell)
# Modüller hem Mac önizlemesinde hem de compositor'da kullanılır.
cmake_minimum_required(VERSION 3.21)
project(ankaros-shell VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 6.9: RectangularShadow (QtQuick.Effects)
find_package(Qt6 6.9 REQUIRED COMPONENTS Quick)
# Dosyalar'da arşivler (Mac'te: brew install libarchive, bağlantısı olmadığı için yeri burada)
list(APPEND CMAKE_PREFIX_PATH /opt/homebrew/opt/libarchive)
find_package(LibArchive REQUIRED)
include(GNUInstallDirs)
qt_standard_project_setup(REQUIRES 6.5)

# Tüm QML modülleri tek bir klasörde toplanır, qmllint ve qmlls modülleri buradan bulur.
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml)

# Mac önizlemesinde modül önizleme uygulamasına statik olarak gömülür. ankaros imajında ise
# compositor'ın da kullanabilmesi için paylaşılan bir QML modülü olarak Qt'nin QML klasörüne kurulur.
option(ANKAROS_SHELL_SHARED "QML modüllerini paylaşılan modül olarak derle ve kur" OFF)

# Paylaşılan derlemede modülü Qt'nin QML klasörüne (Buildroot'ta /usr/qml) kurar. Modülü kullanan
# uygulamalar (compositor, Terminal, Ayarlar) onu buradan bulur.
function(ankaros_install_qml_module target path)
    if(NOT ANKAROS_SHELL_SHARED)
        return()
    endif()
    set(module_dir ${QT6_INSTALL_QML}/${path})
    install(TARGETS ${target} LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
    install(TARGETS ${target}plugin LIBRARY DESTINATION ${module_dir})
    string(REPLACE "/" "_" types ${path})
    string(TOLOWER ${target} lower)
    install(FILES
        ${QT_QML_OUTPUT_DIRECTORY}/${path}/qmldir
        ${QT_QML_OUTPUT_DIRECTORY}/${path}/${lower}.qmltypes
        DESTINATION ${module_dir}
    )
endfunction()

add_subdirectory(qml/Ankaros/UI)
add_subdirectory(qml/Ankaros/System)
add_subdirectory(qml/Ankaros/Files)
add_subdirectory(qml/Ankaros/Shell)

# Birim testleri (Mac'te ve CI'da). ankaros imajına girmez.
option(ANKAROS_SHELL_TESTS "Birim testlerini derle" ON)
if(ANKAROS_SHELL_TESTS)
    enable_testing()
    # wpctl çıktısının çözümlenmesi (Qt gerekmez)
    add_executable(wpctl_test qml/Ankaros/System/wpctl_test.cpp)
    target_include_directories(wpctl_test PRIVATE qml/Ankaros/System)
    add_test(NAME wpctl_test COMMAND wpctl_test)
    # .deb başlığının okunması (Paket Merkezi)
    add_executable(debpackage_test qml/Ankaros/System/debpackage_test.cpp
        qml/Ankaros/System/debpackage.cpp)
    target_include_directories(debpackage_test PRIVATE qml/Ankaros/System)
    target_link_libraries(debpackage_test PRIVATE Qt6::Core)
    add_test(NAME debpackage_test COMMAND debpackage_test)
    # .rpm başlığının okunması (Paket Merkezi)
    add_executable(rpmpackage_test qml/Ankaros/System/rpmpackage_test.cpp
        qml/Ankaros/System/rpmpackage.cpp)
    target_include_directories(rpmpackage_test PRIVATE qml/Ankaros/System)
    target_link_libraries(rpmpackage_test PRIVATE Qt6::Core)
    add_test(NAME rpmpackage_test COMMAND rpmpackage_test)
    # AppImage başlığı ve dosya adı (Paket Merkezi)
    add_executable(appimagefile_test qml/Ankaros/System/appimagefile_test.cpp
        qml/Ankaros/System/appimagefile.cpp)
    target_include_directories(appimagefile_test PRIVATE qml/Ankaros/System)
    target_link_libraries(appimagefile_test PRIVATE Qt6::Core)
    add_test(NAME appimagefile_test COMMAND appimagefile_test)
    # Mağaza listesi ve apt çıktıları (Paket Merkezi)
    add_executable(storedata_test qml/Ankaros/System/storedata_test.cpp
        qml/Ankaros/System/storedata.cpp)
    target_include_directories(storedata_test PRIVATE qml/Ankaros/System qml/Ankaros/UI)
    target_link_libraries(storedata_test PRIVATE Qt6::Qml)
    add_test(NAME storedata_test COMMAND storedata_test
        ${CMAKE_CURRENT_SOURCE_DIR}/qml/Ankaros/System/magaza.tsv)
    # Dosya işlemleri ve türleri (docs/dosyalar.md)
    foreach(name fileoperations filetypes)
        add_executable(${name}_test qml/Ankaros/Files/${name}_test.cpp qml/Ankaros/Files/${name}.cpp)
        target_include_directories(${name}_test PRIVATE qml/Ankaros/Files)
        target_link_libraries(${name}_test PRIVATE Qt6::Core)
        add_test(NAME ${name}_test COMMAND ${name}_test)
    endforeach()
    add_executable(archives_test qml/Ankaros/Files/archives_test.cpp qml/Ankaros/Files/archives.cpp
        qml/Ankaros/Files/fileoperations.cpp)
    target_include_directories(archives_test PRIVATE qml/Ankaros/Files)
    target_link_libraries(archives_test PRIVATE Qt6::Core LibArchive::LibArchive)
    add_test(NAME archives_test COMMAND archives_test)
    # Vurgu renginin hesabı (karar 0020)
    add_executable(accentcolor_test qml/Ankaros/UI/accentcolor_test.cpp
        qml/Ankaros/UI/accentcolor.cpp)
    target_include_directories(accentcolor_test PRIVATE qml/Ankaros/UI)
    target_link_libraries(accentcolor_test PRIVATE Qt6::Gui)
    add_test(NAME accentcolor_test COMMAND accentcolor_test)
    # Aramaların ortak kuralı: Türkçe harfler ve işaretler fark etmez
    add_executable(searchtext_test qml/Ankaros/UI/searchtext_test.cpp qml/Ankaros/UI/searchtext.h)
    target_include_directories(searchtext_test PRIVATE qml/Ankaros/UI)
    target_link_libraries(searchtext_test PRIVATE Qt6::Qml)
    add_test(NAME searchtext_test COMMAND searchtext_test)
endif()

# Uygulamalar (karar 0013)
add_subdirectory(apps/settings)
add_subdirectory(apps/terminal)
add_subdirectory(apps/packages)
add_subdirectory(apps/files)

option(ANKAROS_SHELL_PREVIEW "Kabuğu sıradan bir pencerede gösteren önizleme uygulamasını derle" ON)
if(ANKAROS_SHELL_PREVIEW)
    add_subdirectory(preview)
endif()
