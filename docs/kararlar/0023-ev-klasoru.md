# 0023: Ev klasörleri veri diskinde

- **Durum:** Kabul edildi
- **Tarih:** 2026-12-23

## Bağlam

Karar 0017 uygulamaları veri diskine aldı, ev klasörlerini kök dosya sisteminde bıraktı. Sistem güncellenince kök
dosya sistemi baştan yazılıyor, kullanıcının dosyaları ve ayarları siliniyordu. Kök dosya sisteminde yaklaşık
500 MB boş yer var. Dosya yöneticisi ve masaüstündeki dosyalar gelince ikisi de kabul edilemez.

## Değerlendirilen seçenekler

- **`/home` için üçüncü bir disk ya da bölüm:** Uygulamalarla dosyalar arasında yeri baştan bölmek gerekir. Kurulmuş
  sistemlerin bölümleri de değişirdi.
- **Kullanıcının ev klasörünü `/etc/passwd`'de değiştirmek:** Yol her yerde değişir (`/var/lib/ankaros/ev/...`),
  katmanlar yalnızca `/home` altını paylaşır.
- **Veri diskindeki bir klasörü `/home`'a bağlamak (bind mount):** Yol aynı kalır, disk düzeni değişmez.

## Karar

`veri` servisi veri diskini bağladıktan sonra `/var/lib/ankaros/ev` klasörünü `/home`'a bağlar.

- Kök dosya sistemindeki bir ev klasörü veri diskinde yoksa önce kopyalanır. Kopya geçici adla yapılır, bitince
  asıl adını alır. Var olan bir ev klasörünün üstüne yazılmaz.
- Kopyalama başarısız olursa, veri diski yoksa ya da salt okunursa `/home` kök dosya sisteminde kalır.
- `nosuid,nodev` ev klasörleri için de geçerlidir.
- Masaüstü ilk açılınca kullanıcının klasörleri (Masaüstü, Belgeler, İndirilenler, Resimler, Müzik, Videolar) ve
  `~/.config/user-dirs.dirs` oluşturulur (`masaustu-baslat`).

## Sonuçlar

- Dosyalar ve ayarlar güncellemede korunur. İmajdaki `/home` değişirse eski kullanıcılara yansımaz.
- Şifreler `/etc/shadow`'dadır, güncellemede imajdakine döner. [Karar 0028](0028-ayarlarin-yedegi.md) ile korunur.
- Uygulamalar ve dosyalar aynı alanı paylaşır: disk dolarsa ikisi de etkilenir.
