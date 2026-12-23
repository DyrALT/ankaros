# Paket Merkezi

`ankaros-packages` (`shell/apps/packages/`): uygulama mağazası. Debian deposundan uygulama, dosyadan `.deb`, `.rpm`
ve AppImage kurar, Windows programlarını açar, kurulu uygulamaları ve uyumluluk katmanlarını yönetir. Tasarımı Figma'da "Faz 5 · Paket Merkezi" ve "Faz 7 · Mağaza" sayfalarındadır.

Uygulama kullanıcının yetkisiyle çalışır. Kurma, kaldırma ve katman işlerini root servisi `ankaros-apps` yapar
([katmanlar.md](katmanlar.md)), her iş için kullanıcının şifresi istenir.

## Sayfalar

- **Keşfet:** seçilmiş uygulamalar (kategorilere göre) ve arama. Arama önce bu listede, sonra Debian deposunun tamamında
  yapılır. Karta tıklayınca uygulamanın sayfası açılır: tanıtım, sürüm, indirme ve disk boyutu, lisans.
- **Uygulamalar:** `ank kur` ya da Paket Merkezi ile kurulan paketler (sürüm, katman, boyut), süren kurulum ve
  başarısız olan son iş. "Aç" yalnızca başlat panelinde uygulaması olan paketlerde görünür. Windows programları
  kullanıcının kendi listesinden gelir, "Kaldır" onlarda Wine'ın kaldırma penceresini açar.
- **Katmanlar:** servisin desteklediği katmanlar, Debian 13, Fedora 45 ve Windows. Kurulur, güncellenir
  (`apt-get upgrade`, `dnf upgrade`) ve silinir. Silmek içindeki uygulamaları da siler, onay penceresi bunu söyler.

## Mağaza

- Liste `shell/qml/Ankaros/System/magaza.tsv`'dedir, sütunları dosyanın başında yazar. Arayüze gömülür, servis
  için imajda `/usr/share/ankaros/magaza.tsv`'ye kurulur. Her uygulamanın simgesi `magaza/<kimlik>.png`'dir (144
  piksel), uygulamanın kendi Debian paketinden alınmıştır ve onun lisansına tabidir.
- Listedekiler `--no-install-recommends` ile kurulur. Gereken dil, yazı tipi ve simge paketleri satırında yazılır, ilk paket
  ana pakettir. Depodan adıyla kurulanlar önerilen paketleriyle kurulur.
- Birden çok uygulama tek şifreyle sırayla kurulur (`depo-kur`, [katmanlar.md](katmanlar.md)). Biri kurulamazsa diğerleri
  yine kurulur. Debian katmanı yoksa önce o indirilir (yaklaşık 110 MB).
- Arama ve ayrıntılar kullanıcının yetkisiyle katmandaki `apt-cache`'ten okunur (`storecatalog.cpp`), bu yüzden katman
  kurulana kadar yalnızca seçilmiş uygulamalar aranır. Kütüphane, geliştirme ve veri paketleri sonuçlardan çıkarılır.
- Terminalden: `ank kur firefox`, `ank kaldir firefox`.

Listeye uygulama eklemek için: satırı yazın, boyutu boş bir Debian 13'te `apt-get install --print-uris
--no-install-recommends PAKETLER` ile ölçün, simgeyi ekleyin, uygulamayı QEMU'da açıp deneyin. `storedata_test` satırları
ve simgeleri denetler.

## İlk açılış

Masaüstü ilk kez açıldığında kullanılacak uygulamalar sorulur (`shell/qml/Ankaros/Shell/FirstRun.qml`). Altısı seçili gelir.
Kurulum arka planda sürdürülebilir. İnternet yoksa "Ağa bağlan" Ayarlar › Ağ'ı açar, bağlanınca ekran geri gelir. Seçim
bitince ya da "Şimdi değil" denince `shell.conf`'a `setupDone=true` yazılır ve bir daha sorulmaz. Uygulaması olan bir
sistemde hiç gösterilmez.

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
| `shell/qml/Ankaros/System/storecatalog.cpp` | Seçilmiş uygulamalar ve depoda arama (`StoreCatalog`) |
| `shell/qml/Ankaros/System/storedata.cpp` | Listenin ve apt çıktılarının çözümlenmesi |
| `shell/apps/packages/PasswordDialog.qml` | Bütün işlerin onay ve şifre penceresi |
| `system/apps/main.cpp` | İşi alt süreçte yapan servis |

Mac'te denemek için:

```bash
build/shell/apps/packages/ankaros-packages.app/Contents/MacOS/ankaros-packages --page layers
```

`--dialog pick|install|remove|store` bir iletişim penceresiyle açar, `--screenshot dosya.png` görüntüsünü kaydeder.
`--app firefox` uygulamanın sayfasını, `--search metin` aramayı, `--install firefox` kurma onayını açar. İlk açılış ekranı: `ankaros-shell-preview --first-run`.

## Bilinen eksikler

- Mağazadaki 16 uygulamadan Firefox, LibreOffice, Papers, VLC, Loupe ve Metin Düzenleyici imajda açılıp denendi (arm64).
  Diğerleri ve x86_64 denenmedi.
- Depodaki paketlerin açıklamaları İngilizcedir, kurulmadan simgeleri bilinmez. Sonuçlarda penceresi olmayan paketler
  de çıkabilir.
- Onay penceresinde uygulamanın adı ve simgesi değil, paketin adı (`code`) görünür: bunlar paketin büyük olan
  veri bölümündedir.
- `control` bölümü zstd ile sıkıştırılmış paketlerin bilgisi, Debian katmanı kurulu değilse gösterilemez. Paket
  yine kurulabilir.
- UTM'de (gerçek GPU) denenmedi.
