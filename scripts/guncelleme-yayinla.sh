#!/bin/sh
# Yayınlanmış bir sürümün imajlarından imzalı güncelleme paketlerini hazırlayıp aynı GitHub Release'e ekler
# (docs/guncelleme.md). Gizli anahtar yalnızca bu bilgisayarda kullanılır.
#
#   YENILIKLER=yenilikler.txt ./scripts/guncelleme-yayinla.sh vX.Y.Z --anahtar DOSYA
#
# YENILIKLER: her satırı bir yenilik olan dosya, Ayarlar › Güncelleme'de görünür. gh, zstd ve OpenSSL 3 ister.
set -e
REPO=$(cd "$(dirname "$0")/.." && pwd)
TAG="$1"
KEY="$3"
fail() { echo "$*" >&2; exit 1; }
{ [ $# -eq 3 ] && [ "$2" = --anahtar ] && [ -f "$KEY" ] && [ -f "$YENILIKLER" ]; } \
  || fail "kullanım: YENILIKLER=DOSYA $0 vX.Y.Z --anahtar DOSYA"
YENILIKLER=$(cd "$(dirname "$YENILIKLER")" && pwd)/$(basename "$YENILIKLER")
export YENILIKLER

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cd "$REPO"
gh release download "$TAG" --dir "$WORK" --pattern 'ankaros-*.tar.gz' --pattern SHA256SUMS
(cd "$WORK" && sha256sum -c SHA256SUMS)
for arch in aarch64 x86_64; do
  tar xzf "$WORK/ankaros-$TAG-$arch.tar.gz" -C "$WORK"
  IMAGES="$WORK/ankaros-$TAG-$arch" SURUM="${TAG#v}" MIMARI="$arch" \
    ./scripts/guncelleme-paketi.sh "$WORK/paket" --anahtar "$KEY"
done
# Bildirimler en son: yüklenmemiş bir imaj duyurulmasın
gh release upload "$TAG" "$WORK"/paket/*.img.zst --clobber
gh release upload "$TAG" "$WORK"/paket/*.guncelleme.imza "$WORK"/paket/*.guncelleme --clobber
echo "$TAG güncellemesi yayında"
