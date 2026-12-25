#!/bin/sh
# Derlenmiş imajdan diske kurulu ankaros'ların kuracağı güncelleme paketini hazırlar (docs/guncelleme.md).
#
#   ./scripts/guncelleme-paketi.sh ÇIKTI_KLASÖRÜ                  imajı sıkıştırır, bildirimi yazar
#   ./scripts/guncelleme-paketi.sh ÇIKTI_KLASÖRÜ --anahtar DOSYA  ayrıca bildirimi imzalar
#   ./scripts/guncelleme-paketi.sh --anahtar-olustur DOSYA        yeni imza anahtarı: DOSYA (gizli, paylaşılmaz)
#                                                                 ve DOSYA.pub.pem (imaja konur)
#
# IMAGES: imajların klasörü. SURUM: varsayılan VERSION dosyası. YENILIKLER: her satırı bir yenilik olan dosya.
# zstd ve OpenSSL 3 ister (macOS: brew install zstd openssl, macOS'un kendi openssl'i Ed25519 bilmez).
set -e
REPO=$(cd "$(dirname "$0")/.." && pwd)
IMAGES="${IMAGES:-$HOME/OrbStack/ankaros-build/home/$USER/ankaros-output/images}"
[ -d "$IMAGES" ] || IMAGES="$HOME/ankaros-output/images"
for dir in /opt/homebrew/opt/openssl/bin /usr/local/opt/openssl/bin; do
  [ -x "$dir/openssl" ] && PATH="$dir:$PATH" && break
done

fail() { echo "$*" >&2; exit 1; }

if [ "$1" = --anahtar-olustur ]; then
  [ $# -eq 2 ] || fail "kullanım: $0 --anahtar-olustur DOSYA"
  [ ! -e "$2" ] || fail "$2 zaten var, üstüne yazılmadı"
  (umask 077 && openssl genpkey -algorithm ed25519 -out "$2")
  openssl pkey -in "$2" -pubout -out "$2.pub.pem"
  echo "Gizli anahtar: $2 (yedekle, kimseyle paylaşma)"
  echo "Açık anahtar:  $2.pub.pem"
  exit 0
fi

OUT="$1"
KEY=""
[ "$2" != --anahtar ] || KEY="$3"
{ [ -n "$OUT" ] && { [ $# -eq 1 ] || { [ $# -eq 3 ] && [ -f "$KEY" ]; }; }; } \
  || fail "kullanım: $0 ÇIKTI_KLASÖRÜ [--anahtar DOSYA]"
[ -f "$IMAGES/rootfs.ext4" ] || fail "imaj bulunamadı: $IMAGES/rootfs.ext4"
ARCH="${MIMARI:-aarch64}"
[ ! -f "$IMAGES/bzImage" ] || ARCH=x86_64
VERSION="${SURUM:-$(tr -d '[:space:]' < "$REPO/VERSION")}"
NAME="ankaros-$VERSION-$ARCH"
MANIFEST="$OUT/ankaros-$ARCH.guncelleme" # adı sürümden bağımsız: "son sürüm" adresinden istenir
sum() { sha256sum | cut -d ' ' -f 1; }

mkdir -p "$OUT"
zstd -"${SIKISTIRMA:-19}" -T0 -q -f -c < "$IMAGES/rootfs.ext4" > "$OUT/$NAME.img.zst"
{
  echo "surum = $VERSION"
  echo "mimari = $ARCH"
  echo "dosya = $NAME.img.zst"
  echo "boyut = $(wc -c < "$OUT/$NAME.img.zst" | tr -d ' ')"
  echo "ozet = $(sum < "$OUT/$NAME.img.zst")"
  echo "acik_boyut = $(wc -c < "$IMAGES/rootfs.ext4" | tr -d ' ')"
  echo "acik_ozet = $(sum < "$IMAGES/rootfs.ext4")"
  [ -z "$YENILIKLER" ] || sed -e '/^[[:space:]]*$/d' -e 's/^/yenilik = /' "$YENILIKLER"
} > "$MANIFEST"
[ -z "$KEY" ] || openssl pkeyutl -sign -inkey "$KEY" -rawin -in "$MANIFEST" -out "$MANIFEST.imza"
ls -l "$OUT/$NAME".* "$MANIFEST"*
