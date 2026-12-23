# Paket Merkezi

`ankaros-packages` (`shell/apps/packages/`): `.deb`, `.rpm` ve AppImage dosyalarını kurar, Windows programlarını açar, kurulu uygulamaları ve uyumluluk
katmanlarını yönetir. Tasarımı Figma'da "Faz 5 · Paket Merkezi" sayfasındadır.

Uygulama kullanıcının yetkisiyle çalışır. Kurma, kaldırma ve katman işlerini root servisi `ankaros-apps` yapar
([katmanlar.md](katmanlar.md)), her iş için kullanıcının şifresi istenir.

## Sayfalar

- **Uygulamalar:** `ank kur` ya da Paket Merkezi ile kurulan paketler (sürüm, katman, boyut), süren kurulum ve
  başarısız olan son iş. "Aç" yalnızca başlat panelinde uygulaması olan paketlerde görünür. Windows programları
  kullanıcının kendi listesinden gelir, "Kaldır" onlarda Wine'ın kaldırma penceresini açar.
- **Katmanlar:** servisin desteklediği katmanlar, Debian 13, Fedora 45 ve Windows. Kurulur, güncellenir
  (`apt-get upgrade`, `dnf upgrade`) ve silinir. Silmek içindeki uygulamaları da siler, onay penceresi bunu söyler.

## Dosyadan kurma

1. "Paket seç" ev klasöründeki ve bir alt düzeydeki klasörlerdeki `.deb`, `.rpm`, AppImage, `.exe`
   ve `.msi` dosyalarını yeniden eskiye listeler.
2. Onay penceresi paketin adını, yayıncısını, sürümünü ve boyutunu gösterir. Bilgiler `.deb`'in
   `control` bölümünden (`debpackage.cpp`) ya da `.rpm`'in başlığından (`rpmpackage.cpp`) okunur. AppImage'ın
   işlemcisi ELF başlığından, adı ve sürümü dosya adından gelir (`appimagefile.cpp`). Dosya güvenilmez olduğu için bunu root servisi değil, uygulama
   kullanıcının yetkisiyle yapar, boyutlar sınırlıdır. Başka bir işlemci için olan paket burada reddedilir.
3. Şifre doğruysa pencere kapanır, listede aşama ve yüzde görünür. "Durdur" yalnızca indirme aşamalarında
   etkindir: paket kurulurken kesmek katmanı bozabilir.

Dosyalar uygulamasında bir pakete çift tıklamak da aynı pencereyi açar (`ankaros-packages --open dosya`,
[dosyalar.md](dosyalar.md)).

`.exe` ve `.msi` dosyaları paket değildir: seçilince kullanıcının yetkisiyle açılır, şifre sorulmaz. Windows
katmanı kurulu değilse önce onun için şifre istenir, katman kurulunca dosya kendiliğinden açılır
([windows.md](windows.md)).

Pencere kapatılırsa iş sürer, yeniden açılınca ilerleme görünür. Hata mesajı ise yalnızca işi başlatan pencerede
kalır, ayrıntı `/var/log/ankaros-apps.log`'dadır.

## Yapı

| Dosya | Görevi |
|---|---|
| `shell/qml/Ankaros/System/packages.cpp` | Servisin istemcisi (`Packages`): `izle` aboneliği, işler |
| `shell/qml/Ankaros/System/Packages.qml` | Mac önizlemesi için sahte liste. Şifre `ankaros`, `zoom` bilerek başarısız olur |
| `shell/apps/packages/PasswordDialog.qml` | Bütün işlerin onay ve şifre penceresi |
| `system/apps/main.cpp` | İşi alt süreçte yapan servis |

Mac'te denemek için:

```bash
build/shell/apps/packages/ankaros-packages.app/Contents/MacOS/ankaros-packages --page layers
```

`--dialog pick|install|remove` bir iletişim penceresiyle açar, `--screenshot dosya.png` görüntüsünü kaydeder.

## Bilinen eksikler

- Onay penceresinde uygulamanın adı ve simgesi değil, paketin adı (`code`) görünür: bunlar paketin büyük olan
  veri bölümündedir.
- `control` bölümü zstd ile sıkıştırılmış paketlerin bilgisi, Debian katmanı kurulu değilse gösterilemez. Paket
  yine kurulabilir.
- UTM'de (gerçek GPU) denenmedi.
