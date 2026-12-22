#!/bin/sh
# İmajlar oluştuktan sonra kurulum diskini (ankaros-kurulum.img) hazırlar (docs/kurulum.md).
set -e
BOARD=$(cd "$(dirname "$0")" && pwd)/kurulum
IMAGES="$1"
if [ -f "$IMAGES/bzImage" ]; then
  kernel=bzImage
  console=ttyS0
else
  kernel=Image
  console=ttyAMA0
fi

fill() { sed -e "s/@CEKIRDEK@/$kernel/" -e "s/@KONSOL@/$console/" "$BOARD/$1" > "$2"; }
fill canli.cfg "$IMAGES/efi-part/EFI/BOOT/grub.cfg"
fill kurulu.cfg "$IMAGES/efi-part/EFI/BOOT/kurulu.cfg"

work=$(mktemp -d "$IMAGES/kurulum.XXXXXX")
trap 'rm -rf "$work"' EXIT
fill genimage.cfg "$work/genimage.cfg"
mkdir "$work/bos"
genimage --rootpath "$work/bos" --tmppath "$work/tmp" --inputpath "$IMAGES" --outputpath "$work/out" \
  --config "$work/genimage.cfg"
mv "$work/out/ankaros-kurulum.img" "$IMAGES/"
