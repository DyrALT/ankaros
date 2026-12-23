include $(sort $(wildcard $(BR2_EXTERNAL_ANKAROS_PATH)/package/*/*.mk))

# ccache (BR2_CCACHE_USE_BASEDIR) derleyicinin yollarını göreli saklar. Başka derinlikteki bir klasörden
# gelen kayıt CMake'e sysroot'un /usr/include'unu yanlış tanıtabiliyor, qtsvg de onu zlib için
# -isystem ile ekleyince <cstdlib> stdlib.h'yi bulamıyor. -I ile eklenen sistem klasörünü gcc yok sayar.
QT6SVG_CONF_OPTS += -DCMAKE_NO_SYSTEM_FROM_IMPORTED=ON
# qtwayland de aynı hatayı veriyor, ama yalnızca sonradan yeniden derlenince (ör. yeni bir yama).
QT6WAYLAND_CONF_OPTS += -DCMAKE_NO_SYSTEM_FROM_IMPORTED=ON

# Buildroot'ta seçeneği olmayan ya da seçeneği eksik kalan Wi-Fi firmware'leri: Qualcomm WCN6855 ve QCA6390
# (ath11k), Intel AX201/AX211 (12. nesil ve sonrası anakartlar), BE201 (Wi-Fi 7) ve eski kartlar, MediaTek
# MT7961'in yeni sürümü, Realtek RTL8812AE ve RTL8723BE, Broadcom'un brcmsmac sürücüsü. Dosya listesi derleme
# sırasında okunduğu için buradan eklenebilir.
ifeq ($(BR2_PACKAGE_LINUX_FIRMWARE),y)
LINUX_FIRMWARE_FILES += \
	ath11k/WCN6855/hw2.0/* \
	ath11k/QCA6390/hw2.0/* \
	brcm/bcm43xx-0.fw brcm/bcm43xx_hdr-0.fw \
	intel/iwlwifi/iwlwifi-so-a0-hr-b0* \
	intel/iwlwifi/iwlwifi-so-a0-gf4-a0* \
	intel/iwlwifi/iwlwifi-bz-* \
	intel/iwlwifi/iwlwifi-100-* intel/iwlwifi/iwlwifi-5150-* \
	intel/iwlwifi/iwlwifi-6000-* intel/iwlwifi/iwlwifi-6050-* \
	mediatek/WIFI_MT7961_patch_mcu_1a_2_hdr.bin mediatek/WIFI_RAM_CODE_MT7961_1a.bin \
	mediatek/mt7610u.bin mediatek/mt7650e.bin \
	rtlwifi/rtl8812aefw*.bin rtlwifi/rtl8723befw_36.bin
LINUX_FIRMWARE_ALL_LICENSE_FILES += LICENSE.QualcommAtheros_ath10k LICENSE.qcom
endif
