################################################################################
#
# ankaros-shell
#
################################################################################

ANKAROS_SHELL_VERSION = 0.1.0
# Kaynak, reponun shell/ klasörü: Ankaros.UI, Ankaros.System ve Ankaros.Shell modülleri (karar 0013).
# Buildroot onu derleme klasörüne kopyalar.
ANKAROS_SHELL_SITE = $(BR2_EXTERNAL_ANKAROS_PATH)/../shell
ANKAROS_SHELL_SITE_METHOD = local
ANKAROS_SHELL_LICENSE = MIT, OFL-1.1 (Inter ve JetBrains Mono yazı tipleri), mağaza simgeleri kendi projelerinin lisansıyla
ANKAROS_SHELL_LICENSE_FILES = \
	qml/Ankaros/UI/fonts/Inter-LICENSE.txt \
	apps/terminal/fonts/JetBrainsMono-LICENSE.txt
ANKAROS_SHELL_SUPPORTS_IN_SOURCE_BUILD = NO
ANKAROS_SHELL_CMAKE_BACKEND = ninja

ANKAROS_SHELL_DEPENDENCIES = \
	host-qt6base \
	host-qt6declarative \
	host-qt6shadertools \
	qt6base \
	libarchive \
	libvterm \
	qt6declarative \
	qt6shadertools

# Modül staging'e de kurulur, çünkü compositor derlenirken qmllint ve qmlcachegen onu bulmalı.
ANKAROS_SHELL_INSTALL_STAGING = YES

ANKAROS_SHELL_CONF_OPTS = \
	-DQT_HOST_PATH=$(HOST_DIR) \
	-DANKAROS_SHELL_SHARED=ON \
	-DANKAROS_SHELL_PREVIEW=ON \
	-DANKAROS_SHELL_TESTS=OFF

# qmlcachegen, C++ yöntemlerini sıra numarasıyla çağıran kod üretir ve modüllerin tür bilgisini önce staging'de
# arar. Orada önceki derlemeden kalan bilgi varsa uygulama yanlış yöntemi çağırıp çöker. Ninja da üretilen kodu öteki
# modüllerin değişikliğine bağlamaz. Bu yüzden ikisi de her derlemede yenilenir.
define ANKAROS_SHELL_DROP_STALE_QML
	rm -rf $(STAGING_DIR)/usr/lib/qt6/qml/Ankaros
	find $(@D) -path '*/qmlcache/*_qml.cpp' -delete
endef
ANKAROS_SHELL_PRE_BUILD_HOOKS += ANKAROS_SHELL_DROP_STALE_QML

# Başlat panelindeki ve alt çubuktaki uygulamaların listesi (docs/uygulama-listesi.md) ve paket
# servisinin okuduğu mağaza listesi (docs/paket-merkezi.md)
define ANKAROS_SHELL_INSTALL_APPS
	$(INSTALL) -D -m 644 $(@D)/qml/Ankaros/System/apps.json $(TARGET_DIR)/etc/ankaros/apps.json
	$(INSTALL) -D -m 644 $(@D)/qml/Ankaros/System/magaza.tsv 		$(TARGET_DIR)/usr/share/ankaros/magaza.tsv
endef
ANKAROS_SHELL_POST_INSTALL_TARGET_HOOKS += ANKAROS_SHELL_INSTALL_APPS

# Arayüzün yazı tipleri uygulamalara gömülüdür. Dosya halleri uyumluluk katmanlarındaki uygulamalar
# içindir (docs/katmanlar.md)
define ANKAROS_SHELL_INSTALL_FONTS
	$(INSTALL) -d -m 755 $(TARGET_DIR)/usr/share/fonts/ankaros
	$(INSTALL) -m 644 $(@D)/qml/Ankaros/UI/fonts/*.ttf $(@D)/apps/terminal/fonts/*.ttf \
		$(TARGET_DIR)/usr/share/fonts/ankaros/
endef
ANKAROS_SHELL_POST_INSTALL_TARGET_HOOKS += ANKAROS_SHELL_INSTALL_FONTS

$(eval $(cmake-package))
