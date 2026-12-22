# 0020: Vurgu rengi duvar kağıdından türetilir ya da kullanıcı seçer

- **Durum:** Kabul edildi
- **Tarih:** 2026-11-09

## Bağlam

Sistemin vurgu rengi (Başlat düğmesi, arama kutusunun çerçevesi, seçili öğeler, anahtarlar, Terminal'in
imleci ve istemi) `Theme.qml`'de sabit bir turuncuydu (`#c0674e`, tasarımdaki "Ankara Taşı"). Terminal
istemi aynı rengi `/etc/profile.d/ankaros-kabuk.sh`'ta ayrıca elle yazıyordu. Tema değiştirilebilir
olmalı ve işe renklerle başlanıyor: vurgu duvar kağıdına uysun, kullanıcı isterse kendisi seçsin.

Duvar kağıtları resim değil, `Wallpaper.qml`'in çizdiği dört renk paleti (renk geçişi ve renk
lekeleri).

## Değerlendirilen seçenekler

- **Her palete elle bir vurgu yazmak:** En kolayı, ama yeni duvar kağıdında (ileride resim) yine elle
  seçim gerekir.
- **Çizilmiş duvar kağıdının görüntüsünden (grabToImage) renk çıkarmak:** Resimlere de uyar, ama her
  süreç (masaüstü, Ayarlar, Terminal, giriş ekranı) duvar kağıdını çizmeden rengi bilemez ve hesap
  eşzamansız olur.
- **Paletin renklerinden hesaplamak:** Palet her süreçte zaten var (QML), hesap anlık ve her yerde aynı
  sonucu verir. Aynı fonksiyon ileride küçültülmüş bir resmin pikselleriyle de çalışır.

## Karar

- **Hesap** (`shell/qml/Ankaros/UI/accentcolor.cpp`, QML'de `Accent` tekil nesnesi) algısal olarak düzgün
  OKLCH renk uzayında yapılır:
  - Paletin renkleri ekranda kapladıkları alan ve opaklıklarıyla ağırlıklanır (`WallpaperPalettes`).
  - Her renk ağırlığı ve canlılığı (chroma) kadar 15 derecelik bir ton dilimine oy verir. Gri tonlar oy
    vermez, komşu dilimler yarım oyla sayılır.
  - En çok oyu alan tonun ortalaması alınır, canlılığı 0,10-0,17 aralığına, açıklığı 0,62'ye getirilir.
    Hiç renk yoksa Ankara Taşı vurgusu kullanılır.
- **Okunurluk:** Duvar kağıdından gelen ve kullanıcının seçtiği renk, pencere yüzeyine karşı en az 3:1
  kontrastta olacak şekilde düzeltilir (WCAG'ın arayüz öğeleri için istediği oran). Açık temada
  koyulaştırılır, koyu temada açılır. Ton ve canlılık korunur, değişiklik gereken en az miktardadır.
  Yeterli kontrastı olan renk aynen kalır. Vurgunun üstündeki yazı (`textOnAccent`) beyazdır, beyaz 3:1'i
  tutturamıyorsa koyu yazı kullanılır.
- **Saklama:** `shell.conf`'un `[appearance]` bölümünde `accentMode` (`wallpaper` ya da `custom`) ve
  `accentColor` (`#rrggbb`). Türetilen renk saklanmaz, her süreç kendisi hesaplar. Geçersiz bir değer
  "duvar kağıdından" sayılır.
- **Yayılma:**
  - **Kabuk, compositor, Ayarlar, Terminal:** `Theme.color.accent` `Appearance`'a bağlı. Dosya izlendiği
    için (karar 0015) değişiklik hepsine anında yansır.
  - **Giriş ekranı:** Kullanıcının dosyasını okuyamaz. Kullanıcı bir renk seçtiyse oturum yöneticisi onu
    `ANKAROS_ACCENT` ile verir, seçmediyse giriş ekranı rengi kendi duvar kağıdından türetir.
  - **Terminal istemi:** Terminal kabuğu `ANKAROS_ACCENT_RGB` (`r;g;b`) ile başlatır,
    `ankaros-kabuk.sh` istemi bu renkle kurar. Değişken yoksa (seri konsol) ya da biçimi yanlışsa Ankara
    Taşı kullanılır.
- **Ayarlar › Görünüm › Vurgu rengi:** "Duvar kağıdından" ve sekiz hazır renk. Örnekler, rengin bu temada
  gerçekte görüneceği hali gösterir.

## Sonuçlar

- Ankara Taşı duvar kağıdıyla vurgu eskisine çok yakın (açık temada `#ba664b`). Bozkır'da hardal, Kehribar'da
  turuncu, Gece'de çivit mavisi çıkar.
- Renk değişince açık Terminal sekmelerindeki istem eski renkte kalır (kabuk istemini başlarken kurar),
  yeni sekmeler yeni rengi alır. İmleç ve seçim hemen değişir.
- Ankaros.UI'yi kullanmayan uygulamalar (Wayland ve XWayland üzerindeki GTK/Qt uygulamaları) vurgu rengini
  almaz. Bunlar rengi `xdg-desktop-portal`'ın `org.freedesktop.appearance accent-color` ayarından okur,
  sistemde portal yok. Portal eklendiğinde aynı değer oradan da verilebilir.
- Resim duvar kağıdı eklenirse `accent::fromWallpaper` küçültülmüş resmin pikselleriyle çağrılır.
