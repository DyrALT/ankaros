# Dosyalar

`ankaros-files` (`shell/apps/files/`): dosya yöneticisi. Tasarımı Figma'da "Faz 5 · Dosyalar" sayfasındadır.
Kullanıcının yetkisiyle çalışır. Yalnızca USB bellekleri bağlamak için bir root servisi vardır (`ankaros-disks`).

## Kullanım

- **Görünüm:** ızgara ya da liste, seçim `~/.config/ankaros/ankaros-files.conf`'ta kalır. Listede başlığa tıklamak o
  sütuna göre sıralar.
- **Seçim:** tıklama, Ctrl (ekle), Shift (aralık), boş yerden sürükleyerek dikdörtgen (ızgarada).
- **Sürükleme:** klasöre, kenar çubuğundaki yere ya da pencerenin boş yerine bırakılır. Aynı diskte taşır, başka
  diske ya da Ctrl basılıyken kopyalar.
- **Aynı ad:** Atla, İkisini de tut ("ad 2.txt") ya da Değiştir. Değiştirilen dosya çöp kutusuna gider.
- **Arama:** bulunulan klasörde ve altındakilerde ada göre, en çok 500 sonuç. Türkçe harfler ve büyük/küçük harf fark etmez.

| Kısayol | İş |
|---|---|
| Enter, çift tıklama | Aç |
| F2 | Yeniden adlandır |
| Del | Çöp kutusuna taşı (çöp kutusunda: kalıcı sil, sorar) |
| Ctrl+C / Ctrl+X / Ctrl+V | Kopyala / kes / yapıştır |
| Ctrl+A, Ctrl+F, Ctrl+H | Hepsini seç, ara, gizli dosyaları göster |
| Ctrl+Shift+N | Yeni klasör |
| Alt+Enter | Özellikler |
| Backspace, Alt+Sol / Alt+Sağ / Alt+Yukarı | Geri / ileri / üst klasör |
| Harfler | O harflerle başlayan dosyaya git |

## Masaüstü

`~/Masaüstü`'ndeki dosyalar masaüstünde sağ üstten aşağı doğru dizilir (`DesktopFiles.qml`). Aynı seçim, menü, kısayol
ve iletişim pencereleri kullanılır. Boş yere sağ tık masaüstü menüsünü açar: Yeni klasör, Yeni metin dosyası, Yapıştır
ve görünüm maddeleri ([masaustu-menusu.md](masaustu-menusu.md)). Giriş ekranında dosyalar gösterilmez.

Masaüstü bir Wayland uygulaması değil, compositor'ın parçasıdır. Pencerelerle konuşması bu yüzden ayrıca kuruldu:

- **Sürükleme** (`compositor/desktopdrag.cpp`): compositor kendi soketine, masaüstünün yerine geçen küçük bir istemci
  bağlar. Masaüstünden sürüklenen dosyalar uygulamalara standart yolla (`wl_data_source`, `text/uri-list`) gider,
  uygulamalardan masaüstüne bırakılanlar aynı yolla gelir. Qt'ye yama gerekmez. Başlık çubuğuna ya da alt çubuğa
  bırakmak iptaldir.
- **Sürükleme resmi:** uygulamanın verdiği resmi (`wl_data_device.start_drag` icon) compositor imlecin yanında çizer.
- **Pano:** compositor uygulamaların kopyaladığını kendi panosuna alır, masaüstünde kopyalanan dosyaları uygulamalara
  sunar (`ankaroscompositor.cpp`, [pano.md](pano.md)).
- **Klavye:** masaüstüne tıklanınca pencereler odağı bırakır, kısayollar masaüstüne gider.

## Dosyayı ne açar

`filetypes::openCommand` karar verir:

1. `.exe` ve `.msi`: Windows katmanı kuruluysa doğrudan `ankaros-windows`, değilse Paket Merkezi (önce katmanı kurar).
2. `.deb`, `.rpm`, AppImage: `ankaros-packages --open dosya`.
3. Arşivler: bulundukları klasöre çıkarılır (aşağıda). Kullanıcı o türe bir uygulama seçtiyse onunla açılır.
4. Diğerleri: katmanlara kurulan uygulamaların `.desktop` dosyalarındaki `MimeType` satırı. Sıra: kullanıcının
   seçtiği, türün kategorisinde önerilen (`categories()`, ör. PDF için Papers), türün kendisini açan, üst türünü açan
   (ör. C++ kaynağı için metin düzenleyici).

Hiçbiri uymuyorsa mağazadan o türü açan uygulamalar önerilir (`OpenDialogs.qml`), "Kur" Paket Merkezi'ni o
uygulamanın kurma onayıyla açar (`ankaros-packages --install papers`).

**Birlikte aç…** dosyayı açabilen bütün uygulamaları listeler. "Hep bununla aç" işaretlenirse seçim o tür için kalır.
Kategorilerin (Web, PDF, Belge…) uygulaması Ayarlar › Varsayılan uygulamalar'dan da seçilir. Seçimler
`~/.config/mimeapps.list`'tedir (freedesktop.org). Ev klasörü katmanlarla ortak olduğu için oradaki uygulamalar da okur.

## Arşivler

`archives.cpp`, libarchive ile: zip, 7z, rar, tar (gz, xz, bz2, zst) ve tek başına sıkıştırılmış dosyalar.

- Arşiv kendi klasörüne çıkar. İçinde tek bir öğe varsa o, birden çoksa arşivin adını taşıyan bir klasör oluşur. Var olan
  dosyanın üstüne yazılmaz.
- Önce gizli bir klasöre çıkarılır, iptal edilen ya da bozuk arşivden geriye bir şey kalmaz.
- Arşivdeki `..`, mutlak yollar ve bağlantılar klasörün dışına yazamaz, setuid bitleri alınmaz.
- Eski Windows zip'lerindeki Türkçe adlar (kod sayfası 857) düzeltilir.
- Şifreli zip'te şifre sorulur. Şifreli 7z ve rar açılamaz (libarchive desteklemiyor).
- **Sıkıştır** seçilenlerden yanlarına bir zip oluşturur.

## USB bellekler

Bellek takılınca masaüstünde bir kart çıkar, bellek Dosyalar'ın kenar çubuğunda kendi adıyla görünür. Çıkarmak için
adının yanındaki ok ya da sağ tık › Çıkar. "Çıkarılabilir" yazınca çekilebilir.

`ankaros-disks` (`system/disks/`, soket `/run/ankaros/disks.sock`, [karar 0027](kararlar/0027-usb-bellekler.md)):

- USB ve SD diskleri udev'den öğrenir. ankaros'un çalıştığı disk ve EFI bölümleri listelenmez.
- Bağlamayı kilitsiz masaüstü ister (`DiskCards.qml`): giriş ekranında ya da kilitliyken takılan bellek, kilit
  açılınca bağlanır.
- Bellekler `/run/media/<ad>`'a bağlanır, FAT, exFAT ve NTFS'te dosyalar bağlatan kullanıcınındır. Yazma korumalı
  bellek ve Windows'ta düzgün kapatılmamış NTFS yalnızca okunur açılır.
- Çıkarırken bekleyen yazmalar bitirilir, sonra disk kapatılır. Bir uygulama belleği kullanıyorsa söylenir.
- Katmanlardaki uygulamalar da belleği `/run/media`'da görür.

```bash
ankarosctl disk status        # bölüm, ad, durum, klasör
ankarosctl disk eject sda1
```

## Dosya işlemleri

- Kopya önce hedef klasörde gizli bir adla (`.ankaros-…`) yazılır, bitince gerçek adını alır. İptal edilen ya da
  yarıda kalan bir kopya tamamlanmış gibi görünmez.
- Aynı diskte taşımak yalnızca ad değiştirmektir. Başka diske taşırken asıl dosya, kopya bitince silinir.
- Çöp kutusu freedesktop.org biçimindedir (`~/.local/share/Trash`), `.deb` ve `.rpm` uygulamalarıyla ortaktır.
- Uzun işler ayrı bir iş parçacığındadır. Pencere kapatılırsa süren kopya durur.
- Sıralama Türkçe harflere ve sayılara göredir ("2" "10"dan önce). İmajdaki Qt'de ICU olmadığı için karşılaştırma
  `filetypes::compareNames`'tedir.

## Yapı

| Dosya | Görevi |
|---|---|
| `shell/qml/Ankaros/Files/fileoperations.cpp` | Kopyalama, taşıma, silme, çöp kutusu |
| `shell/qml/Ankaros/Files/filetypes.cpp` | Tür, simge, boyut ve tarih yazısı, sıralama, açan komut |
| `shell/qml/Ankaros/Files/archives.cpp` | Arşiv çıkarma, zip oluşturma |
| `shell/qml/Ankaros/Files/foldermodel.cpp` | Bir klasörün listesi: izleme, sıralama, seçim, arama (`FolderModel`) |
| `shell/qml/Ankaros/Files/filemanager.cpp` | İş sırası, çakışma sorusu, pano (`FileManager`) |
| `shell/qml/Ankaros/Files/*.qml` | Dosya öğesi, fare davranışı, sürükleme resmi, iletişim pencereleri |
| `shell/qml/Ankaros/Shell/DesktopFiles.qml` | Masaüstündeki dosyalar |
| `shell/qml/Ankaros/Shell/DiskCards.qml` | Takılan ve çıkarılan belleklerin kartları |
| `shell/qml/Ankaros/System/disks.cpp` | Disk servisinin istemcisi (`Disks`) |
| `system/disks/` | USB bellek servisi |
| `compositor/desktopdrag.cpp` | Masaüstü ile pencereler arasında sürükleme |
| `shell/apps/files/` | Pencere: kenar çubuğu, araç çubuğu, ızgara, liste, menü, kısayollar |

`fileoperations_test`, `filetypes_test`, `archives_test` ve (`system/`) `disks_test` `ctest` ile çalışır. Mac'te denemek için (gerçek dosyalarına dokunmasın diye
başka bir ev klasörüyle):

```bash
HOME=/tmp/deneme-ev build/shell/apps/files/ankaros-files.app/Contents/MacOS/ankaros-files
```

`--view grid|list`, `--show menu|details|conflict|rename|openwith|missing|password`, `--usb` (sahte bellek) ve `--screenshot dosya.png` ekran görüntüsü içindir
(`conflict` gerçekten kopyalamayı dener, aynı adlı dosya yoksa kopyalar).

## Bilinen eksikler

- Çift tıklama QEMU'da (yazılımsal çizim) denenemiyor, Enter ile aynı kodu çalıştırır.
- Masaüstündeki öğelerin yeri değiştirilemez, ada göre dizilir. Ekrana sığmayan sütunlar görünmez.
- USB bellekten silinen dosya bellekte değil, ev klasöründeki çöp kutusuna kopyalanır: büyük dosyada zaman alır.
- Şifreli bellekler (LUKS, BitLocker), şifreli 7z ve rar arşivleri açılamaz.
- Arşivin içine çıkarmadan bakılamaz, resimlerin küçük önizlemesi yoktur.
- Geri al (Ctrl+Z) yoktur, silinen dosya çöp kutusundan geri yüklenir.
