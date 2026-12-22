# 0021: Windows programları için Wine katmanı, arm64'te Hangover ile

- **Durum:** Kabul edildi
- **Tarih:** 2026-12-23

## Bağlam

Karar 0016 `.exe` dosyalarını bir Windows katmanına (Wine) ayırmıştı, ama x86_64 desteğinden sonraya
bırakmış ve ARM'de x86 çevirmeni planlanmadığını yazmıştı. x86_64 imajı artık var (karar 0018). Geliştirme
ve UTM ise arm64'te sürüyor, Windows programlarının neredeyse tamamı da x86 ya da x64 için yayımlanıyor:
çevirmensiz bir Windows katmanı orada işe yaramazdı.

Bir kısıt daha var: Windows kurulum programları güvenilmez dosyalardır ve paket yöneticisi yoktur. Diğer
katmanlardaki gibi root yetkisiyle kurulmamalılar.

## Değerlendirilen seçenekler

- **Yalnızca x86_64'te Wine:** Küçük ve basit. arm64 kullanıcıları hiçbir Windows programını açamaz.
- **Wine'ın tamamını FEX ya da box64 altında çalıştırmak:** Wine'ın kendisi de çevrilir, yavaştır. x86_64
  bir kök dosya sistemi de ister.
- **Hangover:** Wine arm64 olarak derlenir, yalnızca programın kendi kodu çevrilir (x64 için FEX, 32 bit için
  box64). Debian 13 arm64 paketleri yayımlanıyor. Debian deposunda olmadığı için güncellemesini biz izleriz.
- **Windows'u sanal makinede çalıştırmak:** Uyumluluğu en yüksek seçenek. Windows lisansı, 20 GB'tan fazla
  disk ve iç içe sanallaştırma ister. UTM'de (Apple M3'ten önce) iç içe sanallaştırma yoktur.

## Karar

- `windows` adlı ayrı bir katman: Debian 13 kök dosya sistemi ve Wine. Debian katmanından ayrıdır, Wine'ın
  bağımlılıkları ve x86_64'teki i386 paketleri `.deb` uygulamalarını etkilemez.
- arm64'te Hangover'ın paketleri, x86_64'te Debian'ın kendi `wine` paketleri kurulur. Hangover'ın sürümü ve
  SHA-256 özeti `ank` betiğinde sabittir.
- Katmanı root servisi kurar (şifreyle). Programlar ise **her zaman kullanıcının yetkisiyle** açılır
  (`ankaros-windows`), root olarak çalıştırmayı reddeder.
- Her kullanıcının programları veri diskinde kendi klasöründedir (`/var/lib/ankaros/windows/<kullanıcı no>`).
- Sanal makinede Windows yapılmayacak.

## Sonuçlar

- Karar 0016'nın "ARM'de x86 çevirmeni planlanmıyor" maddesi Windows katmanı için geçersizdir. Linux
  uygulamaları için geçerlidir.
- Wine sandbox değildir: program kullanıcının ev klasörüne erişir. Sisteme ve başka kullanıcılara dokunamaz.
- Disk kullanımı yüksektir (ölçümler: [windows.md](../windows.md)).
- Hangover'ın yeni sürümlerini biz izleriz: sürüm ve özet elle değiştirilir.
- Hile koruması ya da çekirdek sürücüsü isteyen programlar çalışmaz.
