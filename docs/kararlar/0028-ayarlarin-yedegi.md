# 0028: Şifre ve ağ ayarları veri diskinde yedeklenir

- **Durum:** Kabul edildi
- **Tarih:** 2026-12-24

## Bağlam

Uygulamalar (karar 0017) ve ev klasörleri (karar 0023) veri diskinde. `/etc`'deki ayarlar kök dosya sisteminde
kaldı: sistem güncellenince şifre, kayıtlı Wi-Fi ağları, sabit IP ve otomatik giriş siliniyordu. Diske kurulmuş
bir sistemde bu aynı zamanda güvenlik sorunudur: şifre imajdaki "ankaros"a döner, imajda açık olan otomatik giriş
de geri gelirdi.

## Değerlendirilen seçenekler

- **`/etc`'yi veri diskiyle üst üste bağlamak (overlayfs):** Her değişiklik korunur, ama eski dosyalar yeni imajın
  servis ve ayar dosyalarını da örter, güncelleme yarım kalır.
- **Dosyaları veri diskine taşıyıp `/etc`'den bağlantı vermek:** `/etc/shadow` olmaz: sudo, `passwd` ve oturum
  yöneticisi dosyayı yenisiyle değiştirir, bağlantı kopar. Veri diski yoksa giriş yapılamaz.
- **Asılları `/etc`'de bırakıp veri diskinde yedek tutmak:** Programlar değişmez, veri diski yoksa sistem bugünkü
  gibi açılır.

## Karar

`ayar-yedegi` (`system/scripts/`) ayarları `/var/lib/ankaros/ayarlar`'da (yalnızca root okur) yedekler:
`session.conf`, `network.conf`, `wifi.conf` ve uid'si 1000 ve üstü kullanıcıların şifre hash'leri.

- Yedeklenen kök dosya sisteminde `/etc/ankaros/ayarlar-esitlendi` bulunur. İmajda bu dosya yoktur. Açılışta dosya
  yoksa ve yedek varsa sistem yenilenmiştir: yedek geri yüklenir. Dosya varsa `/etc` günceldir: yedek yenilenir.
  Böylece terminaldeki `passwd` ile değişen şifre de korunur.
- Oturum ve ağ servisleri bir ayarı kaydedince yedeği hemen yeniler. İkisi de açılışta veri diskini bekler.
- `/etc/shadow`'un yalnızca hash alanı değişir, root'a dokunulmaz.
- Dosyalar geçici adla yazılıp yerine taşınır. Geri yükleme yarım kalırsa yedeğin üstüne yazılmaz, sonraki açılışta
  baştan yapılır.

## Sonuçlar

- Şifre, ağlar ve otomatik giriş güncellemede korunur. Veri diski yoksa ya da değiştirilirse imajdakine dönülür.
- `/etc`'de elle yapılan diğer değişiklikler (yeni kullanıcı, `sudoers`) güncellemede silinir.
- Wi-Fi şifreleri ve şifre hash'leri veri diskinde de durur. Disk şifreli değildir, `/etc`'de olduğu gibi diski
  eline geçiren okuyabilir.
- Bu özellikten önceki bir imajdan ilk güncellemede yedek henüz yoktur, ayarlar o seferlik silinir.
