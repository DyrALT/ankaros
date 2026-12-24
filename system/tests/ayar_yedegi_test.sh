#!/bin/sh
# ayar-yedegi: imaj değişince (yeni kök, aynı veri diski) ayarların korunması
set -u
SCRIPT="$1"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
failures=0
check() { # açıklama, komut...
  what=$1
  shift
  "$@" || { echo "başarısız: $what"; failures=$((failures + 1)); }
}
run() { ANKAROS_KOK="$WORK/kok" sh "$SCRIPT" "$1" >/dev/null; }
hash_of() { sed -n "s/^$1:\([^:]*\):.*/\1/p" "$WORK/kok/etc/shadow"; }

# İmajdaki gibi yeni bir kök, veri diski korunur
image() {
  mkdir -p "$WORK/kok/var/lib/ankaros"
  rm -rf "$WORK/kok/etc"
  mkdir -p "$WORK/kok/etc/ankaros"
  printf 'root:x:0:0::/root:/bin/sh\nankaros:x:1000:1000::/home/ankaros:/bin/sh\ngiris:x:100:100::/:/bin/false\n' \
    > "$WORK/kok/etc/passwd"
  # shellcheck disable=SC2016
  printf 'root:*:1::::::\nankaros:$6$imaj$a/b.c:1:0:99999:7:::\ngiris:*:1::::::\n' > "$WORK/kok/etc/shadow"
  chmod 600 "$WORK/kok/etc/shadow"
  echo "autologin = ankaros" > "$WORK/kok/etc/ankaros/session.conf"
}

ETC="$WORK/kok/etc"
SAVED="$WORK/kok/var/lib/ankaros/ayarlar"
# shellcheck disable=SC2016
NEW='$6$yeni$x/y.z&\1'

image
run kaydet
check "eşitlenmeden yedek alınmaz" [ ! -e "$SAVED" ]
run esitle
check "ilk açılışta yedek alınır" [ -s "$SAVED/sifreler" ]
check "sistem kullanıcıları yedeklenmez" [ "$(wc -l < "$SAVED/sifreler")" -eq 1 ]

# Kullanıcı ayarlarını değiştirir
awk -F: -v OFS=: -v h='$6$yeni$x/y.z&\\1' '$1 == "ankaros" { $2 = h } { print }' "$ETC/shadow" > "$ETC/s"
mv "$ETC/s" "$ETC/shadow"
echo "autologin =" > "$ETC/ankaros/session.conf"
echo "network = 6576" > "$ETC/ankaros/wifi.conf"
run kaydet

# Güncelleme
image
run kaydet
check "geri yüklenmeden yedeğin üstüne yazılmaz" grep -q yeni "$SAVED/sifreler"
run esitle
check "şifre korunur" [ "$(hash_of ankaros)" = "$NEW" ]
check "root kilitli kalır" [ "$(hash_of root)" = "*" ]
check "diğer alanlar korunur" grep -q ':1:0:99999:7:::$' "$ETC/shadow"
check "satırlar korunur" [ "$(wc -l < "$ETC/shadow")" -eq 3 ]
check "otomatik giriş kapalı kalır" grep -qx "autologin =" "$ETC/ankaros/session.conf"
check "Wi-Fi ağları korunur" grep -qx "network = 6576" "$ETC/ankaros/wifi.conf"
check "wifi.conf'u yalnızca root okur" [ "$(find "$ETC/ankaros/wifi.conf" -perm 600)" ]
check "shadow'un izinleri korunur" [ "$(find "$ETC/shadow" -perm 600)" ]
check "yedek klasörü kapalı" [ "$(find "$SAVED" -prune -perm 700)" ]

# Güncelleme olmadan: yedeksiz değişen ayar (ör. passwd komutu) açılışta eskisine dönmez
sed -i.eski 's/yeni/elle/' "$ETC/shadow"
rm "$ETC/ankaros/wifi.conf"
run esitle
check "elle değişen şifre korunur" [ "$(hash_of ankaros | cut -c4-7)" = elle ]
check "yedek yenilenir" grep -q elle "$SAVED/sifreler"
check "silinen ayar yedekten de silinir" [ ! -e "$SAVED/wifi.conf" ]

# Bozuk yedek (boş dosya) imajın şifresini silmez
image
: > "$SAVED/sifreler"
run esitle
check "boş yedekte imajın şifresi kalır" [ "$(hash_of ankaros | cut -c4-7)" = imaj ]
check "yarım dosya kalmaz" [ -z "$(find "$WORK/kok" -name "*+" -o -name "*.yeni.*")" ]

[ "$failures" -eq 0 ] && echo "ayar_yedegi_test: tamam"
exit "$failures"
