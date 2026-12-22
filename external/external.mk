include $(sort $(wildcard $(BR2_EXTERNAL_ANKAROS_PATH)/package/*/*.mk))

# ccache (BR2_CCACHE_USE_BASEDIR) derleyicinin yollarını göreli saklar. Başka derinlikteki bir klasörden
# gelen kayıt CMake'e sysroot'un /usr/include'unu yanlış tanıtabiliyor, qtsvg de onu zlib için
# -isystem ile ekleyince <cstdlib> stdlib.h'yi bulamıyor. -I ile eklenen sistem klasörünü gcc yok sayar.
QT6SVG_CONF_OPTS += -DCMAKE_NO_SYSTEM_FROM_IMPORTED=ON
