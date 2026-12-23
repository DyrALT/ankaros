#!/bin/sh
# Hedef kök dosya sistemi hazırlandıktan sonra, imaj oluşturulmadan önce çalışır.
set -e
TARGET_DIR="$1"
# Sürüm tek yerden gelir: depo kökündeki VERSION (git describe CI'daki sığ klonda etiketsiz kalabilir)
VERSION="$(tr -d '[:space:]' < "$(dirname "$0")/../../../VERSION")"

cat > "${TARGET_DIR}/usr/lib/os-release" <<OSREL
NAME="ankaros"
ID=ankaros
PRETTY_NAME="ankaros ${VERSION}"
VERSION_ID=${VERSION}
OSREL
ln -sf ../usr/lib/os-release "${TARGET_DIR}/etc/os-release"

# git dosya iznini saklamaz, sudo ayarları yalnızca root'a okunur olmalı (visudo -c denetler)
chmod 440 "${TARGET_DIR}"/etc/sudoers.d/*

# Wi-Fi firmware'leri sıkıştırılır, çekirdek .zst uzantılı dosyayı kendisi açar (FW_LOADER_COMPRESS_ZSTD).
# regulatory.db küçüktür ve imzasıyla birlikte olduğu gibi kalır.
FIRMWARE="${TARGET_DIR}/lib/firmware"
if [ -d "$FIRMWARE" ]; then
  # Intel'in her kart için birçok sürümü var, sürücü desteklediği en yenisini yükler: son ikisi kalır
  if [ -d "$FIRMWARE/intel/iwlwifi" ]; then
    (cd "$FIRMWARE/intel/iwlwifi" && find . -name '*.ucode' | sed -nE 's/^(.*)-([0-9]+)\.ucode$/\1 \2/p' \
      | sort -k1,1 -k2,2nr | awk '++count[$1] > 2 { print $1 "-" $2 ".ucode" }' | xargs -r rm -f)
  fi
  find "$FIRMWARE" -type f ! -name '*.zst' ! -name 'regulatory.db*' \
    -exec "${HOST_DIR}/bin/zstd" -19 -T0 -q -f --rm {} +
  find "$FIRMWARE" -type l ! -name '*.zst' | while read -r link; do
    target=$(readlink "$link")
    rm "$link"
    ln -sf "$target.zst" "$link.zst"
  done
  # Karşılığı imajda olmayan bağlantılar
  find "$FIRMWARE" -xtype l -delete
fi
