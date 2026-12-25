#!/bin/sh
# ankaros-guncelle: imza, yazma, bir kez deneme, kalıcı yapma ve geri dönme. Diskin yerini dosyalar, bağlama ve
# e2fsprogs komutlarının yerini sahteleri tutar. GRUB'ın payı kurulum-test.py ile QEMU'da denenir.
set -u
SCRIPT="$1"
PACKAGE="$2"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
failures=0
check() { # açıklama, komut...
  what=$1
  shift
  "$@" || { echo "başarısız: $what"; failures=$((failures + 1)); }
}
for dir in /opt/homebrew/opt/openssl/bin /usr/local/opt/openssl/bin; do
  [ -x "$dir/openssl" ] && PATH="$dir:$PATH"
done
command -v zstd >/dev/null || { echo "zstd gerekli"; exit 1; }

# Sahte komutlar: root, bağlama (hedef klasörün yerine hazır bir klasör), e2fsprogs
mkdir -p "$WORK/bin" "$WORK/run" "$WORK/durum" "$WORK/anahtar" "$WORK/dev" "$WORK/sys/dev/block" "$WORK/diskler"
fake() { printf '#!/bin/sh\n%s\n' "$2" > "$WORK/bin/$1"; chmod +x "$WORK/bin/$1"; }
fake id 'echo 0'
fake flock 'exit 0'
fake e2fsck 'exit 0'
fake resize2fs 'exit 0'
fake sleep 'exit 0'
fake sync 'exit 0'
fake pidof 'echo 42'
# shellcheck disable=SC2016
fake mountpoint 'cat "$TEST/kok-aygiti"'
# shellcheck disable=SC2016
fake ankarosctl 'case "$1" in boot) cat "$TEST/isaretler" ;; reboot) touch "$TEST/yeniden-basladi" ;; esac'
# shellcheck disable=SC2016
fake mount 'for target; do :; done; rm -rf "$target"; case "$target" in
  */efi) ln -s "$TEST/efi" "$target" ;;
  */oteki) [ -d "$TEST/oteki" ] && ln -s "$TEST/oteki" "$target" ;;
esac'
# shellcheck disable=SC2016
fake umount 'if [ -L "$1" ]; then rm "$1" && mkdir "$1"; fi'

disk="$WORK/sys/devices/disk"
for part in "1 ankaros-efi" "2 ankaros-kok-a" "3 ankaros-kok-b" "4 ankaros-veri"; do
  n=${part%% *}
  mkdir -p "$disk/disk$n" "$WORK/sys/class/block"
  echo "$n" > "$disk/disk$n/partition"
  echo "PARTNAME=${part#* }" > "$disk/disk$n/uevent"
  echo 64 > "$disk/disk$n/size"
  ln -s "$disk/disk$n" "$WORK/sys/dev/block/8:$n"
  ln -s "$disk/disk$n" "$WORK/sys/class/block/disk$n"
  head -c 32768 /dev/zero > "$WORK/dev/disk$n"
done
echo 8:2 > "$WORK/kok-aygiti"
echo "root=x ankaros.yuva=a" > "$WORK/cmdline"
echo "VERSION_ID=0.6.0" > "$WORK/os-release"
: > "$WORK/isaretler"

ENV="$WORK/efi/EFI/BOOT/grubenv"
mkdir -p "$WORK/efi/EFI/BOOT"
{ printf '# GRUB Environment Block\nyuva=a\n'; head -c 1024 /dev/zero | tr '\0' '#'; } | head -c 1024 > "$ENV"

run() {
  TEST="$WORK" PATH="$WORK/bin:$PATH" ANKAROS_SYS="$WORK/sys" ANKAROS_DEV="$WORK/dev" ANKAROS_CMDLINE="$WORK/cmdline" \
    ANKAROS_CALISMA="$WORK/run" ANKAROS_DURUM="$WORK/durum" ANKAROS_ANAHTARLAR="$WORK/anahtar" \
    ANKAROS_RELEASE="$WORK/os-release" ANKAROS_ONBELLEK=/dev/null ANKAROS_ACILIS_SURESI="${LIMIT:-300}" \
    sh "$SCRIPT" "$@" > "$WORK/cikti" 2>&1
}
says() { grep -q "$1" "$WORK/cikti"; }
env_is() { [ "$(sed -n "s/^$1=//p" "$ENV")" = "$2" ]; }
slot_is() { head -c 20000 "$WORK/dev/$1" | cmp -s - "$2"; }

# 0.7.0 paketi
mkdir -p "$WORK/imaj" "$WORK/paket"
head -c 20000 /dev/urandom > "$WORK/imaj/rootfs.ext4"
"$PACKAGE" --anahtar-olustur "$WORK/gizli" >/dev/null 2>&1
"$PACKAGE" --anahtar-olustur "$WORK/baskasi" >/dev/null 2>&1
pack() { IMAGES="$WORK/imaj" SURUM="$1" MIMARI="${3:-$(uname -m)}" SIKISTIRMA=1 "$PACKAGE" "$WORK/paket/$1" --anahtar "$2" >/dev/null; }
manifest() { echo "$WORK/paket/$1/ankaros-${2:-$(uname -m)}.guncelleme"; }
pack 0.7.0 "$WORK/gizli"
NEW=$(manifest 0.7.0)

run kur "$NEW"
check "anahtar yokken kurulmaz" says "imzası geçersiz"
cp "$WORK/gizli.pub.pem" "$WORK/anahtar/ankaros.pem"
pack 0.7.1 "$WORK/baskasi"
run kur "$(manifest 0.7.1)"
check "başkasının imzası kabul edilmez" says "imzası geçersiz"
cp "$NEW" "$WORK/asil"
echo "yenilik = x" >> "$NEW"
run imza "$NEW"
check "yalnızca imza denetlenir" says "imzası geçersiz"
run kur "$NEW"
check "imzadan sonra değişen bildirim kabul edilmez" says "imzası geçersiz"
cp "$WORK/asil" "$NEW"
check "doğru imza kabul edilir" run imza "$NEW"
pack 0.6.0 "$WORK/gizli"
run kur "$(manifest 0.6.0)"
check "yeni olmayan sürüm kurulmaz" says "yeni değil"
pack 0.7.2 "$WORK/gizli" baska
run kur "$(manifest 0.7.2 baska)"
check "başka mimari kurulmaz" says "mimarisi"
cp "$WORK/paket/0.7.0/ankaros-0.7.0-$(uname -m).img.zst" "$WORK/imaj.zst"
echo bozuk >> "$WORK/paket/0.7.0/ankaros-0.7.0-$(uname -m).img.zst"
run kur "$NEW"
check "bozuk imaj kurulmaz" says "dosya bozuk"
check "reddedilenler bölüme dokunmaz" env_is deneme ""
cp "$WORK/imaj.zst" "$WORK/paket/0.7.0/ankaros-0.7.0-$(uname -m).img.zst"

check "kurulur" run kur "$NEW"
check "öteki bölüme yazıldı" slot_is disk3 "$WORK/imaj/rootfs.ext4"
check "çalışan bölüme dokunulmadı" cmp -s "$WORK/dev/disk2" "$WORK/dev/disk1"
check "bir kez denenecek" env_is deneme b
check "eskisi hâlâ kalıcı" env_is yuva a
check "ayar dosyası 1024 bayt" [ "$(wc -c < "$ENV")" -eq 1024 ]

grub() { sed 's/^deneme=b/########/' "$ENV" > "$ENV.yeni" && mv "$ENV.yeni" "$ENV"; }

# Yeni sürüm açılamadı: GRUB denemeyi silmiş, eski sistem açılmış
grub
mkdir -p "$WORK/oteki/usr/lib" "$WORK/oteki/etc/ankaros"
echo "VERSION_ID=0.7.0" > "$WORK/oteki/usr/lib/os-release"
run acilis
check "açılamayan sürüm yazılır" [ "$(cat "$WORK/durum/acilamadi")" = 0.7.0 ]
check "kalıcı sürüm değişmedi" env_is yuva a
run durum
check "durumda görünür" says "^acilamadi=0.7.0"

# Açıldı ama masaüstü gelmedi
run kur "$NEW"
grub
echo 8:3 > "$WORK/kok-aygiti"
echo "VERSION_ID=0.7.0" > "$WORK/os-release"
run geri-don
check "denetlenirken öteki bölüme dokunulmaz" says "denetleniyor"
LIMIT=0 run acilis
check "masaüstü gelmezse yeniden başlar" [ -e "$WORK/yeniden-basladi" ]
check "kalıcı olmadı" env_is yuva a

# Masaüstü geldi
echo "◆ masaüstü  1.2" > "$WORK/isaretler"
run acilis
check "masaüstü gelince kalıcı olur" env_is yuva b
check "deneme bitti" env_is aday ""

# Elle geri dönme
echo "VERSION_ID=0.6.0" > "$WORK/oteki/usr/lib/os-release"
touch "$WORK/oteki/etc/ankaros/ayarlar-esitlendi"
check "geri dönülür" run geri-don
check "eski sürüm denenecek" env_is deneme a
check "eski sürüm ayarları yedekten alacak" [ ! -e "$WORK/oteki/etc/ankaros/ayarlar-esitlendi" ]

# Kurulu olmayan sistem
echo "root=/dev/vda" > "$WORK/cmdline"
run durum
check "kurulu değilse desteklenmez" says "destek=hayir"
check "kurulu değilse açılışta bir şey yapmaz" run acilis

[ "$failures" -eq 0 ] || { cat "$WORK/cikti"; exit 1; }
echo "tamam"
