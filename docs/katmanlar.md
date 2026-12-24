# Uyumluluk katmanları

Başka dağıtımların uygulamaları, o dağıtımın kendi kök dosya sisteminde, yani bir **katmanda** çalışır
([karar 0016](kararlar/0016-uyumluluk-katmanlari.md)). Katmanlar veri diskindedir
([karar 0017](kararlar/0017-veri-diski.md)): `/var/lib/ankaros/katmanlar/<ad>/kok`.

## Komutlar

```bash
ank kur ./uygulama.deb                             # .deb, .rpm ya da AppImage kurar, başlat panelinde görünür
ank kaldir uygulama                                # ank ile kurulan paketi kaldırır
ank kaldir fedora/uygulama                         # aynı paket iki katmanda da kuruluysa
ank liste                                          # ank ile kurulan paketler
ank katman liste                                   # kurulu katmanlar, sürümleri ve boyutları
ank katman kur debian                              # Debian 13 katmanını indirir ve kurar (root)
ank katman calistir debian -- apt install foot     # root: katmana paket kurar
ank katman calistir debian -- foot                 # kullanıcı: katmandaki uygulamayı açar
ank katman hazirla debian                          # eski katmana dil ayarını ve yazı tiplerini ekler (root)
ank katman sil debian                              # katmanı ve içine kurulanları siler (root)
```

| Katman | Paketler | Paket yöneticisi | Kurulunca kapladığı yer |
|---|---|---|---|
| `debian` (Debian 13) | `.deb`, AppImage | `apt-get` | yaklaşık 450 MB |
| `fedora` (Fedora 45) | `.rpm` | `dnf` | yaklaşık 750 MB |
| `windows` (Debian 13 ve Wine) | `.exe`, `.msi` | yok, program kendi kurar ([windows.md](windows.md)) | 3,2 GB |

Yeni bir katman için `system/apps/appstore.h`'deki `layers` listesine, `ank`'ın `distribution` işlevine ve Paket
Merkezi'nin `Format.js`'ine satır eklenir.

## Paket kurma: `ankaros-apps`

`system/apps/`. Root olarak çalışan servis, soketi `/run/ankaros/apps.sock`. `ank kur`, `kaldir` ve `liste`
ona `ank-paket` üzerinden bağlanır.

- **Yetki:** Paket betikleri katmanda root olarak çalışır ve `/dev`, `/proc` paylaşıldığı için bu sistemde tam
  root yetkisi demektir. Bu yüzden kurma ve kaldırma kullanıcının şifresini ister (giriş ekranıyla aynı
  denetim, yanlış denemede 2 saniye bekler). Root'a şifre sorulmaz. `liste` yetki istemez.
- **Kurulum:** Tür dosya adından anlaşılır: `.deb` Debian'a, `.rpm` Fedora'ya kurulur. Katman yoksa indirilir.
  Paket `/tmp`'ye kopyalanır (katman ankaros'tan bunu görür) ve katmanda `apt-get install` ya da `dnf install`
  ile kurulur. Bağımlılıklar dağıtımın deposundan gelir, bunun için internet gerekir. Dosyadan kurulan paketin
  imzası denetlenmez (ikisinin de varsayılanı), depodan gelen bağımlılıklarınki denetlenir.
- **Aynı paket iki katmanda:** İkisi de kurulabilir. Uygulamalar adıyla ayırt edildiği için sonradan kurulanın
  adına katmanı eklenir ("Foot (Fedora 45)").
- **Uygulama listesi:** Paketin `/usr/share/applications/*.desktop` dosyaları okunur. `Type=Application` olan,
  gizli olmayanlar `/var/lib/ankaros/uygulamalar.json`'a yazılır. Terminalde çalışanlar (`Terminal=true`, ör. `htop`)
  ankaros'un Terminal'inde kendi `app_id`'siyle açılır (`ankaros-terminal --app-id … -e …`). Başlat paneli
  dosyayı izler, oturumu yeniden başlatmak gerekmez. Kayıt `kurulu.tsv`'dedir.
- **Simgeler:** `.desktop` dosyasındaki `Icon=` katmanda aranır: değer mutlak yolsa o dosya, değilse
  `usr/share/icons/hicolor/<N>x<N>/apps/<ad>.png` (128 ve üstü, en büyüğü), sonra `scalable/apps/<ad>.svg`,
  sonra küçük PNG'ler (Qt'nin SVG desteği sınırlıdır, bazı simgeleri açamaz),
  sonra `usr/share/pixmaps/<ad>.{svg,png}`. Bulunan resim `/var/lib/ankaros/simgeler/`e kopyalanır, yolu
  kayda ve `uygulamalar.json`'a `icon` alanı olarak yazılır, kaldırınca silinir. Katmanın içeriği güvenilmez:
  yol katman kökünün dışına çıkamaz, sembolik bağlantılar izlenmez (bu yüzden bağlantı olan simgeler
  bulunmaz), dosya normal, en çok 1 MiB ve gerçekten PNG ya da SVG olmalıdır. Kabukta `AppIcon`, uygulama
  ankaros'un kendi çizdiği simgeler arasındaysa onu, değilse uygulamanın logosunu olduğu gibi (kutucuğa
  sokmadan) gösterir. Simge yoksa genel simge görünür. Simge desteğinden önce kurulmuş paketlerin kaydında
  `icon` yoktur, simgeleri paket yeniden kurulunca gelir. Güvenlik ayrıntıları: yolda NUL ve kontrol
  karakteri reddedilir, `.desktop` dosyaları da aynı güvenli açıcıyla (en çok 64 KiB) okunur, SVG'de DTD,
  varlık tanımı ve `#` ile başlamayan başvurular, PNG'de 1024x1024'ten büyük boyut reddedilir.
- Debian'da paket betikleri soru soramaz (`DEBIAN_FRONTEND=noninteractive`), varsayılan cevap kullanılır. Yarıda
  kalmış bir kurulum varsa önce o tamamlanır (`dpkg --configure -a`). rpm betikleri zaten soru sormaz.
- Önce bağımlılıklar indirilir, kurma ayrı bir adımdır. Debian'da öncesinde paket listesi yenilenir
  (`apt-get update`), `dnf` bunu gerektiğinde kendisi yapar. Değişmiş ayar dosyalarında kullanıcınınki korunur.
- İşi servisin bir alt süreci yapar, aynı anda tek iş çalışır. Sürerken gelen `kur` ve `kaldir` istekleri
  "Başka bir işlem sürüyor" hatası alır, `liste` çalışır. Ayrıntılı çıktı `/var/log/ankaros-apps.log`'dadır.

### AppImage

AppImage, uygulamayı ve kütüphanelerinin çoğunu taşıyan tek dosyadır: bir ELF programı ve arkasına eklenmiş bir
squashfs. ankaros dosyayı hiç çalıştırmaz ve FUSE kullanmaz, içeriğini Debian katmanında açar (`system/apps/`):

1. `appimage.cpp` ELF başlığını okur: tür (yalnızca 2), işlemci ve squashfs'in başladığı yer (`hsqs` imzasıyla
   doğrulanır).
2. AppImage'ların sistemde beklediği kütüphaneler (`appImageLibraries`, `main.cpp`) eksikse `apt-get` ile kurulur.
   Yalnızca ilk AppImage'da, yaklaşık 70 MB indirme.
3. `unsquashfs` içeriği `nobody` kullanıcısıyla, ayrı bir süreç ad alanında açar: açıcıdaki bir hata root yetkisi
   vermez. Aşama durdurulabilir, diskte 512 MB'tan az yer kalırsa kurulum durur. Sonra dosyalar
   root'un olur, setuid bitleri silinir. Yer: katmanda `/opt/ankaros/<ad>.appimage/icerik`.
4. Uygulama `AppRun` ile, `APPDIR` verilerek başlatılır. `.desktop`'taki `--no-sandbox` atılır.

Katmanda systemd'nin programları var ama systemd çalışmıyor. Bazı AppImage'lar (ör. KeePassXC) kendilerini
`systemd-run` ile başlatmak ister, bu yüzden katmana komutu doğrudan çalıştıran bir karşılığı yazılır
(`/usr/local/bin/systemd-run`).

Paket adı dosya adından çıkar (`Obsidian-1.15.1-arm64.AppImage` -> `obsidian.appimage`). Aynı adla yeniden
kurmak eski sürümün yerine geçer. Kaldırmak klasörü siler, kütüphaneler katmanda kalır. AppImage'lar kendilerini
güncelleyemez (dosyaları root'undur), yeni sürüm yeniden kurulur.

### Soket komutları

Protokol diğer servislerle aynıdır (`system/common/protocol.h`): alanlar sekmeyle ayrılır, cevap `ok` ya da
`hata <mesaj>` ile biter. [Paket Merkezi](paket-merkezi.md) ve `ank` bunları kullanır.

| Komut | Görevi |
|---|---|
| `liste` | Kurulu paketler |
| `kur <dosya> <şifre>`, `kaldir <paket> <şifre>` | Cevap iş bitince gelir. Paket `katman/paket` biçiminde de olabilir |
| `depo-kur <ad,ad,…> <şifre>` | Debian deposundan sırayla kurar. Ad, `magaza.tsv`'deki kimlik ya da paket adıdır ([paket-merkezi.md](paket-merkezi.md)) |
| `katman-kur`, `katman-guncelle`, `katman-sil` `<ad> <şifre>` | Cevap iş bitince gelir |
| `durdur` | Süren işi durdurur. İşi başlatan kullanıcı ya da root, yalnızca indirme aşamalarında |
| `izle` | Durumu gönderir, bağlantı açık kalır, her değişiklikte yenisini gönderir |

`izle` satırları: `katman <ad> <başlık> <kurulu> <paket sayısı> <KiB>`,
`uygulama <paket> <ad> <katman başlığı> <sürüm> <KiB> <açılabilir> <katman>` ve iş sürerken
`is <komut> <ad> <aşama> <yüzde> <adım> <toplam> <durdurulabilir>` (yüzde bilinmiyorsa -1, aşamalar
henüz belli değilse adım ve toplam 0).

## Kurulum

- Kaynak linuxcontainers.org'un hazır kök dosya sistemleridir: `images/<debian/trixie ya da
  fedora/45>/arm64/default/<yapım>/`.
  En yeni yapım seçilir. `rootfs.tar.xz`'in SHA-256 özeti aynı klasördeki `SHA256SUMS` ile denetlenir, ikisi
  de HTTPS üzerinden gelir. Özet tutmazsa katman kurulmaz.
- Başka bir kaynak `ANK_KAYNAK` ortam değişkeniyle verilebilir (ör. testte yerel bir HTTP sunucusu).
- Fedora paketleri bazı dosyalara yetki (capability) verir. Bunun için çekirdekte `CONFIG_EXT4_FS_SECURITY`
  açıktır, yoksa bu paketler kurulamaz. Veri diski `nosuid` bağlanır: katmandaki setuid ve yetkili dosyalar
  ankaros'ta ayrıcalık kazandırmaz. Ayrı veri diski yoksa bu koruma da yoktur.

### Katmanın hazırlanması

`ank katman kur` sonunda, Paket Merkezi de katmanı güncellerken `ank katman hazirla` çalışır. Yinelenebilir, eski
katmanlara sonradan eklenen ayarlar da böyle gelir:

- **Türkçe:** Oturumun dili `tr_TR.UTF-8`, dağıtımların kök dosya sisteminde yoktur. Debian'da `locales`, Fedora'da
  `glibc-langpack-tr` kurulur. Kurulamazsa (internet yok) katman yine kullanılır, uygulamalar İngilizce açılır.
- **Yazı tipleri:** ankaros'un Inter, JetBrains Mono, Noto Sans CJK ve Noto Color Emoji'si `/run/ankaros/yazi-tipleri`
  olarak paylaşılır, `/etc/fonts/conf.d/09-ankaros.conf` ilk ikisini `sans-serif`, `system-ui` ve `monospace` yapar,
  Noto'yu yedek olarak ekler. GNOME'un istediği Adwaita Sans'ın yerine de Inter kullanılır.
- **Pencere düğmeleri:** kendi başlık çubuğunu çizen uygulamalara küçült ve büyüt düğmeleri.

## Çalıştırma: `ankaros-katman`

`system/katman/`. Komutu katmanın içinde çalıştırır:

- **Kullanıcı olarak:** Yeni bir kullanıcı ad alanı ve bağlama ad alanı açılır (`CONFIG_USER_NS`, çekirdek
  yapılandırma parçası `external/board/qemu/linux.fragment`). Kullanıcı kendi kimliğiyle kalır,
  root yetkisi gerekmez, setuid program yoktur. Katmanın root'a ait dosyaları `nobody` görünür.
- **Root olarak:** Yalnızca bağlama ad alanı açılır. `apt` ve `dnf` gibi paket yöneticileri böyle çalışır.
- Katmanda `/run` ve `/home` boş birer tmpfs'tir. ankaros'tan paylaşılanlar (`layer.h`, `sharedPaths`):
  - `/dev`, `/proc`, `/sys`, `/tmp`
  - `/etc/resolv.conf` (ad çözümü)
  - kullanıcının hesabı: katmanın `/etc/passwd` ve `/etc/group`'una eklenmiş görünür (LibreOffice ev klasörünü oradan
    bulur), katmanın dosyaları değişmez
  - ankaros'un yazı tipleri (`/run/ankaros/yazi-tipleri`)
  - USB bellekler (`/run/media`). Uygulama açıkken takılan ya da çıkarılan bellek de yansır, katmandaki bağlamalar
    ankaros'a sızmaz (`MS_SLAVE`)
  - kullanıcının ev klasörü ve `XDG_RUNTIME_DIR` (Wayland soketi). Buradaki `ankaros-baslat` soketi katmandan gelen
    istekleri reddeder, bir katman uygulaması ankaros'ta program başlatamaz ([mimari.md](mimari.md))
  - `/tmp`'deki X soketi de böylece katmana geçer, X11 uygulamaları `DISPLAY=:0` ile bağlanır
    ([xwayland.md](xwayland.md))
- Katmanın köküne `pivot_root` ile geçilir. `chroot` yetmez: çekirdek chroot içindeki sürece yeni kullanıcı ad
  alanı açtırmaz, Chromium ve Electron uygulamaları kendi sandbox'larını bununla kurar ve onsuz başlamaz.
- Katman bir sandbox değildir: uygulama kullanıcının dosyalarına erişir, dağıtımlarda paket kurmakla aynı.

## Denenen uygulamalar

| Uygulama | Sonuç |
|---|---|
| VS Code 1.151.1 (arm64 `.deb`, 2026-12-22, QEMU) | `ank kur` ile kuruluyor, başlat panelinde simgesiyle görünüyor, açılıyor. Türkçe harfler yazılıyor. Hem Wayland hem XWayland ile çalışıyor. |
| VS Code 1.151.1 (arm64 `.rpm`, 2026-12-22, QEMU) | Fedora katmanına `ank kur` ve Paket Merkezi ile kuruluyor, açılıyor. |
| KeePassXC 2.8.0 (arm64 AppImage, Qt, 2026-12-22, QEMU) | Kuruluyor, açılıyor. Kendi `.desktop` dosyasını `~/.local/share/applications`'a yazıyor, ankaros onu kullanmıyor. |
| Obsidian 1.15.1 (arm64 AppImage, Electron, 2026-12-22, QEMU) | Paket Merkezi'nden kuruluyor, açılıyor. |
| Firefox ESR 153 (Debian deposu, 2026-12-24, QEMU) | Katmanda `apt` ile kuruldu. Türkçe açılıyor, adres çubuğuna yazılıyor, siteler açılıyor. Bellek (sistemin tamamı): yaklaşık 950 MB. Çince ve Japonca harfler kutu görünüyor (yazı tipi yok). |
| LibreOffice 26.8 Writer ve Calc (Debian deposu, 2026-12-24, QEMU) | Katmanda `apt` ile kuruldu. Türkçe açılıyor, Writer bir metin dosyasını açıyor. Belge düzenleme ve kaydetme denenmedi. |
| Papers, Loupe, Metin Düzenleyici (mağaza, 2026-12-24, QEMU) | Açılıyor. Papers bir PDF'i, Loupe bir PNG'yi gösterdi. |
| VLC 3.0.24 (mağaza, 2026-12-24, QEMU) | XWayland ile açılıyor, MP4 oynatıyor, ses çıkışına bağlanıyor, tam ekran çalışıyor. İlk açılıştaki gizlilik penceresi kapandıktan sonra klavye kısayolları VLC yeniden açılana kadar çalışmıyor. |
| foot (Debian 1.21, Fedora 1.28, 2026-12-22, QEMU) | İki katmana birlikte kuruluyor, ayrı ayrı kaldırılıyor. |

Oturum `XDG_SESSION_TYPE=wayland` verdiği için Electron uygulamaları Wayland'i seçer. XWayland istenirse
`--ozone-platform=x11`. Kendi başlık çubuğunu çizen uygulamalarda küçült ve büyüt düğmeleri,
katmandaki `/usr/share/glib-2.0/schemas/90_ankaros.gschema.override` ile gelir. Dosyayı `ank katman hazirla` yazar.

UTM'de (gerçek GPU) VS Code henüz denenmedi. VS Code sistem D-Bus'ını (`/run/dbus`) bulamadığını günlüğe yazıyor,
çalışmasını engellemiyor.

## Bilinen eksikler

- QEMU'da otomatik denemede Paket Merkezi'nin şifre alanına bazen eksik ya da fazla harf yazılmıştı. Yeniden
  üretilemedi: iki denemede 18 harfin 18'i sırayla uygulamaya geldi, ikincisinde alanda da 18 nokta göründü. Nedeni
  bilinmiyor. Olası nedenler: alan odağı almadan yazmak ya da "bıraktı" olayı gecikince uygulamanın tuşu tekrarlaması.
- Compositor kesirli ölçek ve `text-input` sunmuyor ([wayland-protokolleri.md](wayland-protokolleri.md)).
  `linux-dmabuf` katmandaki uygulamayla (`glxgears`, Debian'ın Mesa'sı) denenmedi.
- Simgeler yalnızca `svg` ve `png` olarak okunur (`xpm` yok), hicolor'un standart boyutlarına bakılır.
- Yalnızca `ank` ile kurulanlar listelenir ve kaldırılır. `ank katman calistir debian -- apt install` ile
  kurulanlar başlat paneline gelmez.
