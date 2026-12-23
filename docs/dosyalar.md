# Dosyalar

`ankaros-files` (`shell/apps/files/`): dosya yöneticisi. Tasarımı Figma'da "Faz 5 · Dosyalar" sayfasındadır.
Kullanıcının yetkisiyle çalışır, root servisi yoktur.

## Kullanım

- **Görünüm:** ızgara ya da liste, seçim `~/.config/ankaros/ankaros-files.conf`'ta kalır. Listede başlığa tıklamak o
  sütuna göre sıralar.
- **Seçim:** tıklama, Ctrl (ekle), Shift (aralık), boş yerden sürükleyerek dikdörtgen (ızgarada).
- **Sürükleme:** klasöre, kenar çubuğundaki yere ya da pencerenin boş yerine bırakılır. Aynı diskte taşır, başka
  diske ya da Ctrl basılıyken kopyalar.
- **Aynı ad:** Atla, İkisini de tut ("ad 2.txt") ya da Değiştir. Değiştirilen dosya çöp kutusuna gider.
- **Arama:** bulunulan klasörde ve altındakilerde ada göre, en çok 500 sonuç.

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
3. Diğerleri: katmanlara kurulan uygulamaların `.desktop` dosyalarındaki `MimeType` satırı. Hiçbiri uymuyorsa "Bunu
   açacak uygulama yok" denir: ankaros'un kendi metin düzenleyicisi ya da resim göstericisi yoktur.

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
| `shell/qml/Ankaros/Files/foldermodel.cpp` | Bir klasörün listesi: izleme, sıralama, seçim, arama (`FolderModel`) |
| `shell/qml/Ankaros/Files/filemanager.cpp` | İş sırası, çakışma sorusu, pano (`FileManager`) |
| `shell/qml/Ankaros/Files/*.qml` | Dosya öğesi, fare davranışı, sürükleme resmi, iletişim pencereleri |
| `shell/qml/Ankaros/Shell/DesktopFiles.qml` | Masaüstündeki dosyalar |
| `compositor/desktopdrag.cpp` | Masaüstü ile pencereler arasında sürükleme |
| `shell/apps/files/` | Pencere: kenar çubuğu, araç çubuğu, ızgara, liste, menü, kısayollar |

`fileoperations_test` ve `filetypes_test` `ctest` ile çalışır. Mac'te denemek için (gerçek dosyalarına dokunmasın diye
başka bir ev klasörüyle):

```bash
HOME=/tmp/deneme-ev build/shell/apps/files/ankaros-files.app/Contents/MacOS/ankaros-files
```

`--view grid|list`, `--show menu|details|conflict|rename` ve `--screenshot dosya.png` ekran görüntüsü içindir
(`conflict` gerçekten kopyalamayı dener, aynı adlı dosya yoksa kopyalar).

## Bilinen eksikler

- Çift tıklama QEMU'da (yazılımsal çizim) denenemiyor, Enter ile aynı kodu çalıştırır.
- Masaüstündeki öğelerin yeri değiştirilemez, ada göre dizilir. Ekrana sığmayan sütunlar görünmez.
- USB bellekler kendiliğinden bağlanmaz, kenar çubuğunda görünmez.
- Arşivler açılamaz, resimlerin küçük önizlemesi yoktur.
- Geri al (Ctrl+Z) yoktur, silinen dosya çöp kutusundan geri yüklenir.
