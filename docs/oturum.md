# Oturum yönetimi

Masaüstü root olarak değil, bir kullanıcı hesabıyla çalışır. Ekrandaki compositor'ı oturum yöneticisi
`ankaros-session` başlatır. Bu, ya giriş ekranıdır ya da giriş yapmış kullanıcının masaüstüdür. Neden
böyle tasarlandığı: [karar 0010](kararlar/0010-oturum-yonetimi.md).

```
ankaros-init
└── ankaros-session (root)                 şifreleri yalnızca bu süreç görür
    ├── ankaros-compositor --login         giriş ekranı, ankaros-login kullanıcısı
    └── ankaros-compositor                 masaüstü, giriş yapan kullanıcı (ör. ankaros)
```

## Hesaplar

| Kullanıcı | Şifre | Gruplar | Görevi |
|---|---|---|---|
| `ankaros` | `ankaros` (kurulu sistemde kurulumda seçilen) | video, input, audio, users, netdev, sudo | Varsayılan kullanıcı |
| `ankaros-login` | yok, oturum açamaz | video, input | Giriş ekranını çalıştırır |
| `root` | kilitli, oturum açamaz | | Yönetici işleri, `sudo` ile |

- Hesaplar `external/board/qemu/users.txt`'te tanımlıdır (Buildroot kullanıcı tablosu).
- Şifre derleme sırasında hash'lenir. Ayarlar › Kullanıcı'dan değiştirilebilir.
- `video` ekran kartına, `input` klavye ve fareye erişim içindir. udev aygıt dosyalarını bu gruplara verir.

## Yönetici yetkisi

Ubuntu'daki gibidir ([karar 0025](kararlar/0025-sudo.md)): `sudo` grubundaki kullanıcı kendi şifresiyle root olarak
komut çalıştırır. Şifre 5 dakika boyunca yeniden sorulmaz.

```bash
sudo ankarosctl restart ankaros-network
sudo -i                                   # root kabuğu
```

- Root hesabının şifresi kilitlidir: seri konsoldan, `su` ile ya da giriş ekranından girilemez.
- Ayarlar `external/board/qemu/rootfs-overlay/etc/sudoers.d/ankaros`'tadır.
- `sudo` ankaros'un kendi sisteminde çalışır. Katmandaki uygulamalar onunla ankaros'ta root olamaz.

## Akış

1. init, udev hazır olunca `ankaros-session` servisini başlatır.
2. `ankaros-session` `/etc/ankaros/session.conf`'a bakar. `autologin` bir kullanıcı adıysa o kullanıcının
   masaüstünü doğrudan açar, boşsa giriş ekranını açar. Otomatik giriş yalnızca açılışta uygulanır.
3. Giriş ekranı kullanıcı adını ve şifreyi `ankaros-session`'a gönderir. Şifre doğruysa giriş ekranı
   kapatılır ve kullanıcının masaüstü açılır. Ekranı (DRM) aynı anda tek bir compositor tutabildiği için
   ikisi hiçbir zaman aynı anda çalışmaz.
4. Oturum kapatılınca giriş ekranı yeniden açılır.
5. Masaüstü çökerse aynı kullanıcıyla yeniden açılır. 10 saniye içinde art arda 3 kez çökerse giriş
   ekranına dönülür. Ekran kilitliyken çökerse yeniden açılmaz, giriş ekranına dönülür: yoksa
   compositor'ı öldürmek kilidi şifresiz aşmanın yolu olurdu. Kabuk kilitlenince bunu oturum
   yöneticisine bildirir (`lock`), kilidi oturum yöneticisinin doğruladığı şifre açar.

Her oturum için `/run/user/<uid>` hazırlanır (`XDG_RUNTIME_DIR`). Wayland soketi oradadır. Ortamın geri
kalanı (eglfs/KMS, dil, klavye) `/etc/profile.d/ankaros-grafik.sh`'den gelir. Compositor'ı `masaustu-baslat` betiği
başlatır: oturumda önce kullanıcının D-Bus'ını, PipeWire'ı ve WirePlumber'ı açar ([ses.md](ses.md)). Compositor'ın çıktısı
`/var/log/ankaros-compositor.log`'a, oturum yöneticisininki `/var/log/ankaros-session.log`'a yazılır.

Compositor ve açtığı uygulamalar günlük dosyasına doğrudan yazamaz: çıktıları bir boruyla oturum yöneticisine
gelir, dosyaya o yazar (`system/session/sessionlog.cpp`).

- Dosya 4 MB'ı geçince `ankaros-compositor.log.1` olur, en fazla iki dosya kalır. Durmadan çıktı veren bir
  uygulama kök dosya sistemini dolduramaz.
- Uygulamaların her satırının önünde oturum yöneticisinin yazdığı zaman vardır (`[  12.345] `). Oturum
  yöneticisinin kendi satırları (`--- ankaros-session: oturum (ankaros) ---`) zamansızdır, uygulamalar bunları
  taklit edemez.

## session.conf

```ini
# Açılışta şifre sorulmadan oturum açılacak kullanıcı. Boşsa giriş ekranı açılır.
autologin = ankaros
```

Geliştirme imajında otomatik giriş açıktır (`external/board/qemu/rootfs-overlay/etc/ankaros/`).
Ayarlar › Kullanıcı'dan kapatılabilir.

## Denetim soketi

`/run/ankaros/session.sock`, protokol `system/common/protocol.h`'de. Bağlanan sürecin kullanıcısı
`SO_PEERCRED` ile öğrenilir. Her komutu yalnızca yetkili olan kullanıcı gönderebilir:

| Komut | Kim gönderebilir | Ne yapar |
|---|---|---|
| `status` | herkes | Ekrandakini (`greeter`, `session`), kullanıcıyı ve otomatik giriş ayarını döner |
| `login`, kullanıcı, şifre | giriş ekranı, root | Şifre doğruysa oturumu açar |
| `lock` | oturumdaki kullanıcı | Ekranın kilitlendiğini bildirir |
| `unlock`, şifre | oturumdaki kullanıcı | Kilit ekranı için şifreyi doğrular, doğruysa kilit kalkar |
| `logout` | oturumdaki kullanıcı, root | Oturumu kapatır, giriş ekranına döner |
| `poweroff`, `reboot` | ekrandaki kullanıcı, root | init'e iletir |
| `autologin`, `on`/`off` | oturumdaki kullanıcı | `session.conf`'u yazar |
| `passwd`, eski, yeni | oturumdaki kullanıcı | Eski şifreyi doğrular, `/etc/shadow`'daki hash'i değiştirir, veri diskindeki yedeği yeniler ([karar 0028](kararlar/0028-ayarlarin-yedegi.md)) |

- Hatalı şifreden sonra 1,5 saniye boyunca yeni deneme kabul edilmez.
- Yalnızca uid'si 1000 ve üstü olan kullanıcılar oturum açabilir. Sistem kullanıcıları açamaz.
- Alanlar sekmeyle ayrıldığı için şifrede sekme, satır sonu ya da NUL bulunamaz ve şifre boş olamaz:
  kabuk ve `ankarosctl` bunları göndermeden açık bir hatayla reddeder, oturum yöneticisi de NUL
  içeren komutu reddeder (`crypt` NUL'da kestiği için şifre sessizce kısalırdı). `ankarosctl session passwd` şifreleri
  komut satırından değil stdin'den okur (terminalse yankısız sorar, değilse sırayla eski ve yeni şifreyi
  satır satır okur), böylece `ps`'te görünmezler. `session login` şifreyi hâlâ argümanla alır, yalnızca seri konsolda
  deneme içindir (gerçek girişi giriş ekranı yapar).
- Hata mesajları ("Şifre yanlış") doğrudan ekranda gösterilecek biçimde Türkçedir.

Denemek için (`sudo -i` ile):

```bash
ankarosctl session status
ankarosctl session logout                 # giriş ekranına döner
ankarosctl session login ankaros ankaros  # yalnızca geliştirme: şifre argümanla verilir, ps'te görünür
ankarosctl session passwd                 # şifreleri sorar (yankısız), argümanla verilmez
ankarosctl restart ankaros-session        # giriş ekranını ya da masaüstünü yeniden başlatır
```

## Arayüz

- **Giriş ekranı** (`LoginScreen.qml`): compositor `--login` ile açıldığında ekranın kendisidir. uid'si
  1000 ve üstü olan ilk kullanıcıyı gösterir. Sağ altta yeniden başlat ve kapat düğmeleri vardır.
  Giriş ekranı kullanıcının dosyalarını okuyamaz. Oturum yöneticisi bu kullanıcının temasını ve duvar
  kağıdını (`~/.config/ankaros/shell.conf`) okuyup `ANKAROS_DARK_MODE` ve `ANKAROS_WALLPAPER` ortam
  değişkenleriyle giriş ekranına verir. Kullanıcı vurgu rengini kendisi seçtiyse o da `ANKAROS_ACCENT`
  (`#rrggbb`) ile gider, seçmediyse giriş ekranı rengi duvar kağıdından türetir (karar 0020). Ayarlar ›
  Duvar kağıdı'nda "Kilit ve giriş ekranında da kullan" kapalıysa giriş ve kilit ekranında Ankara Taşı
  görünür.
- **Klavye düzeni:** Ayarlar › Klavye ve dil'den seçilir (Türkçe Q, Türkçe F, İngilizce ABD) ve
  `shell.conf`'a (`keyboardLayout`) yazılır.
  - **Anında uygulanması:** Compositor seçimi uygulamalara Wayland klavye haritasıyla hemen geçirir. Kendi
    arayüzündeki (başlat panelinde arama, kilit ekranında şifre) tuşları da xkbcommon ile yeni düzene
    çevirir (`compositor/keyboardlayout.cpp`). Bunun nedeni Qt'nin compositor'ın açılışta aldığı düzeni
    çalışırken değiştirmemesi.
  - **Sonraki açılışlar:** Oturum yöneticisi seçimi compositor'a baştan `XKB_DEFAULT_LAYOUT` ve
    `XKB_DEFAULT_VARIANT` ile verir. Giriş ekranına ayrıca `ANKAROS_KEYBOARD_LAYOUT` iletilir, böylece
    şifre kullanıcının düzeniyle yazılır.
  - **Seçim yoksa:** `/etc/profile.d/ankaros-grafik.sh`'deki varsayılan (Türkçe Q) kullanılır.
- **Ölçek:** Oturum yöneticisi ekranın çözünürlüğünü DRM'den okur (`/sys/class/drm/*/modes`). 2560 piksel ve
  daha geniş ekranlarda (Retina, UTM'nin Retina modu) compositor'ı `QT_SCALE_FACTOR=2` ile başlatır.
  Compositor ölçeği Wayland çıktısıyla uygulamalara bildirir, uygulamalar pencerelerini 2 kat
  çözünürlükle çizer. Seçilen ölçek oturum yöneticisinin günlüğünde görünür ("ekran: 3680x2300, ölçek 2").
- **Kilit ekranı** (`LockScreen.qml`): Süper+L ya da başlat panelindeki güç menüsünden Kilitle. Masaüstünün
  kilitlendiği andaki görüntüsü bulanık arka plan olur, arkadaki uygulamaların değişen içeriği görünmez.
  Tıklamalar ve tuşlar uygulamalara ulaşmaz.
- **Güç menüsü** (`PowerMenu.qml`, başlat panelinin sağ altı): Kilitle, Oturumu kapat, Yeniden başlat,
  Kapat.
- **Ayarlar › Kullanıcı** (`UserSettings.qml`): otomatik giriş anahtarı ve şifre değiştirme.

| Kilit ekranı, hatalı şifre | Ayarlar › Kullanıcı |
|---|---|
| ![Kilit ekranı](gorseller/vm-kilit-ekrani.png) | ![Ayarlar › Kullanıcı](gorseller/vm-ayarlar-kullanici.png) |

Kabuk oturum işlemlerini `Desktop.session` nesnesi üzerinden yapar. ankaros'ta bu, compositor'daki
C++ `Session` sınıfıdır (Ankaros.System, `shell/qml/Ankaros/System/session.cpp`) ve denetim soketine bağlanır. Mac önizlemesinde
aynı modülün `Session.qml`'i aynı üyeleri sahte olarak karşılar (şifre `ankaros`).

## Geliştirme

Şifre hash'i, `/etc/shadow` güncellemesi ve `session.conf` birim testleriyle denenir
(`system/tests/session_test.cpp`). Akışın tamamı QEMU'da `qemu-test.py`'nin tuş ve tıklama eylemleriyle
denenir. Örnek: kilitle, yanlış şifre gir, ekran görüntüsü al:

```bash
./scripts/qemu-test.py --expect-desktop --actions \
  "key meta_l-l; sleep 10; type yanlis; key ret; sleep 10" --screenshot kilit.png
```

Arayüz Mac önizlemesinde de denenebilir: `--login`, `--lock` ve Ayarlar uygulaması `--page user`
([tasarim-akisi.md](tasarim-akisi.md)).
