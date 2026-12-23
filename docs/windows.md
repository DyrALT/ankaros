# Windows programları

`.exe` ve `.msi` dosyaları Windows katmanında, [Wine](https://www.winehq.org) ile açılır
([karar 0021](kararlar/0021-windows-katmani.md)). Katman ilk Windows programında indirilir.

## Kullanım

- **Paket Merkezi:** "Dosyadan kur" ile `.exe` ya da `.msi` seçilir. Katman yoksa önce şifreyle kurulur, sonra
  program açılır.
- **Terminal:** `ank kur kurulum.exe` aynı işi yapar.
- Kurulan programlar başlat panelinde kendi simgeleriyle görünür.
- **Kaldırma:** Paket Merkezi'ndeki "Kaldır" Wine'ın kaldırma penceresini açar.

## İşlemciler

| İmaj | Wine | 64 bit program (x64) | 32 bit program (x86) |
|---|---|---|---|
| aarch64 | [Hangover](https://github.com/AndreRH/hangover) 11.16 | FEX ile çevrilir | box64 ile çevrilir |
| x86_64 | Debian'ın `wine` paketleri | doğrudan | doğrudan |

Hangover'da Wine'ın kendisi arm64'tür, yalnızca programın kendi kodu çevrilir. Sürümü ve SHA-256 özeti
`system/scripts/ank`'tadır (`wine_download`). Yeni sürüme geçerken ikisi birlikte değişir.

## Nasıl çalışır

1. `ankaros-apps` (root) `windows` katmanını kurar: Debian 13 ve Wine. Şifre yalnızca burada istenir.
2. `ankaros-windows` (`system/windows/main.cpp`) programı kullanıcının yetkisiyle katmanda açar. Root olarak
   çalışmayı reddeder.
3. Program kısayol oluşturunca Wine bir `.desktop` dosyası yazar. `ankaros-windows` bunları iki saniyede bir
   okuyup `uygulamalar.json`'a ekler, başlat paneli dosyayı izler ([uygulama-listesi.md](uygulama-listesi.md)).
   Kısayoldaki komut kullanılmaz, listeye yalnızca kısayolun kimliği yazılır.

4. Wine ekran ölçeğini X11'den öğrenmez. `ankaros-session` ölçeği `ANKAROS_OLCEK` ile verir, `ankaros-windows` onu
   Wine'ın DPI ayarına (`LogPixels`: 96 ya da 192) yazar. Yalnızca ölçek değişince yazılır (`onek/.ankaros-olcek`),
   `winecfg`'de seçilen DPI ezilmez.

| Yer | İçerik |
|---|---|
| `/var/lib/ankaros/katmanlar/windows` | Katman: Debian ve Wine |
| `/var/lib/ankaros/windows/<kullanıcı no>/onek` | Kullanıcının `C:` sürücüsü ve kayıt defteri |
| `/var/lib/ankaros/windows/<kullanıcı no>/uygulamalar.json` | Başlat panelindeki programlar |

Programlar ev klasöründe değil veri diskindedir: ev klasörü küçük kök bölümündedir (karar 0017). Klasör
yalnızca sahibine açıktır (`0700`).

## Disk kullanımı

aarch64'te ölçülen: katman 3,2 GB, her kullanıcının ilk programında oluşan `C:` sürücüsü 2,3 GB. Büyük kısmı
Wine'ın DLL'leridir ve hata ayıklama bilgisi içerir, ayıklanmaz. Katman silinirse kullanıcının programları ve
ayarları diskte kalır, katman yeniden kurulunca aynen açılır. Tümünü silmek için `onek` klasörü silinir.

## Denenenler

QEMU'da (aarch64), kullanıcı `ankaros` ile:

- 7-Zip 26.06'nın x64 ve x86 kurulum programları: sessiz (`/S`) kuruldu, x86 olanın penceresi de açıldı.
- 7-Zip File Manager (x64) kısayolundan açıldı: Türkçe menüler, alt çubukta kendi simgesi.
- Kaldırma penceresi iki programı da listeledi, kaldırılan program başlat panelinden de çıktı.
- Paket Merkezi'nden `.exe` seçilince kurulum penceresi açıldı.
- Retina ekranda (2880x1800, ölçek 2) kurulum penceresi ve File Manager normal boyutta: hem yeni kurulumda hem
  96 DPI ile kurulmuş Wine'da.

UTM'de 7-Zip'in x64 kurulum penceresi `ank kur` ile açıldı.

Denenmeyenler: x86_64 imajında Wine, `.msi`, 3B programlar.

## Sınırlar

- Wine yalıtım sağlamaz: program ev klasörünüzü okuyup değiştirebilir. Güvenmediğiniz programı açmayın.
- .NET (Mono) ve gömülü web sayfası (Gecko) bileşenleri kurulmaz, bunları isteyen programlar çalışmaz.
- Çekirdek sürücüsü ya da hile koruması isteyen programlar çalışmaz.
- Pencereler XWayland üzerinden gelir ([xwayland.md](xwayland.md)).
