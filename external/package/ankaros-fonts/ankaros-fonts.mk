################################################################################
#
# ankaros-fonts
#
################################################################################

ANKAROS_FONTS_VERSION = 1
# Sürüm arşivleri bütün ağırlıkları içerdiği için çok büyük (Noto Sans CJK 95 MB), depoların sürüm
# etiketinden yalnızca gereken dosyalar iner. Bold (20 MB daha) kurulmaz, kalını FreeType yapar.
ANKAROS_FONTS_CJK_VERSION = Sans2.004
ANKAROS_FONTS_EMOJI_VERSION = v2.051
ANKAROS_FONTS_SITE = https://raw.githubusercontent.com/notofonts/noto-cjk/$(ANKAROS_FONTS_CJK_VERSION)/Sans/OTC
ANKAROS_FONTS_SOURCE = NotoSansCJK-Regular.ttc
# CBDT (resim) biçimi: COLRv1 5 MB daha küçük ama katmanlardaki her program çizemiyor
ANKAROS_FONTS_EXTRA_DOWNLOADS = \
	https://raw.githubusercontent.com/googlefonts/noto-emoji/$(ANKAROS_FONTS_EMOJI_VERSION)/fonts/NotoColorEmoji.ttf \
	https://raw.githubusercontent.com/googlefonts/noto-emoji/$(ANKAROS_FONTS_EMOJI_VERSION)/fonts/LICENSE
ANKAROS_FONTS_LICENSE = OFL-1.1
# İki yazı tipinin lisans metni aynı
ANKAROS_FONTS_LICENSE_FILES = LICENSE
ANKAROS_FONTS_DEPENDENCIES = fontconfig

define ANKAROS_FONTS_EXTRACT_CMDS
	cp $(ANKAROS_FONTS_DL_DIR)/NotoSansCJK-Regular.ttc $(ANKAROS_FONTS_DL_DIR)/NotoColorEmoji.ttf \
		$(ANKAROS_FONTS_DL_DIR)/LICENSE $(@D)/
endef

# ankaros klasörü katmanlarla paylaşılır (system/katman/layer.cpp), Debian, Fedora ve Windows
# uygulamaları da bu yazı tiplerini görür
define ANKAROS_FONTS_INSTALL_TARGET_CMDS
	$(INSTALL) -d -m 755 $(TARGET_DIR)/usr/share/fonts/ankaros/noto
	$(INSTALL) -m 644 $(@D)/NotoSansCJK-Regular.ttc $(@D)/NotoColorEmoji.ttf $(@D)/LICENSE \
		$(TARGET_DIR)/usr/share/fonts/ankaros/noto/
	$(INSTALL) -D -m 644 $(ANKAROS_FONTS_PKGDIR)/61-ankaros-noto.conf \
		$(TARGET_DIR)/etc/fonts/conf.d/61-ankaros-noto.conf
endef

$(eval $(generic-package))
