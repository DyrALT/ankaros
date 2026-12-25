# Yol haritası

ankaros'un hedefi: **hızlı** ve **kendine özel bir masaüstü deneyimi** sunan bir sistem.

## Faz 0: Açılan en küçük sistem (`v0.1.0`), tamamlandı

- [x] Derleme ortamı: OrbStack'te Debian arm64 makinesi
- [x] Buildroot 2026.02 LTS, BR2_EXTERNAL yapısı
- [x] Linux 6.18 + glibc + BusyBox + eudev yapılandırması
- [x] Derleme, ilerleme ve QEMU betikleri
- [x] Kod stili ayarları ve ekip belgeleri
- [x] İmajın QEMU'da açılıp giriş istemi göstermesi (açılıştan girişe ~10 sn, 34 MB RAM, 18 MB disk)
- [x] CI'da imaj derlemesi (GitHub'ın arm64 makinesinde, ilk derleme ~40 dk)
- [x] Kabuk prototipi Mac'te çalışıyor (`shell/preview`)

## Faz 1: Grafik masaüstü (`v0.2.0`), tamamlandı

- [x] Figma'da masaüstü tasarımı: dört varyasyon çizildi, B · Ankara Taşı seçildi
- [x] Kabuğun QML ile tasarıma göre yazılması (Mac önizlemesinde)
Ayrıntılı plan: [faz-1-plani.md](faz-1-plani.md)

- [x] Figma'da pencere başlık çubuğu (düğme konumu ve stili varyantları) ve Görünüm ayarları ekranı
- [x] A: Buildroot'a Qt 6 (qtbase, qtdeclarative, qtwayland), Mesa (virgl, softpipe), libinput, weston-terminal eklenmesi
- [x] B: Qt Wayland Compositor ile compositor: pencere açma, taşıma, odak, kapatma, ankaros başlık çubuğu
- [x] C: Pencere katmanı, gerçek çalışma göstergeleri, uygulama açma, küçültme/büyütme, Görünüm ayarları
  - Uygulama listesinin dosyadan okunması Faz 2'ye kaldı
- [x] D: Açılışta giriş istemi yerine doğrudan masaüstü
- [x] E: QEMU'da otomatik açılış testi, UTM'de GPU hızlandırmalı test
  - [x] CI'da açılış testi (`qemu-test.py --expect-desktop`)
  - [x] UTM rehberi ([utm.md](utm.md))
  - [x] UTM'de virgl ile GPU hızlandırmasının doğrulanması (`scripts/utm-olustur.sh`)
  - [x] `v0.2.0`

## Faz 2: Sistem servisleri (`v0.3.0`), tamamlandı

Ayrıntılı plan: [faz-2-plani.md](faz-2-plani.md)

- [x] A: Uygulama listesinin `/etc/ankaros/apps.json`'dan okunması
- [x] B: Kendi init sistemimiz (`ankaros-init`, C++)
- [x] C: Figma'da giriş ekranı, kilit ekranı, güç menüsü, Kullanıcı ve Ağ ayarları
- [x] D: Oturum yönetimi: kullanıcı hesabı, giriş ve kilit ekranı, otomatik giriş
- [x] E: Kablolu ağ servisi ve Ayarlar › Ağ
- [x] F: Açılış süresinin ölçülüp raporlanması ([acilis-suresi.md](acilis-suresi.md))
- [x] `v0.3.0`

## Faz 3: Uygulamalar (`v0.4.0`), tamamlandı

Ayrıntılı plan: [faz-3-plani.md](faz-3-plani.md)

- [x] A: Ortak modüller: Ankaros.UI (bileşenler) ve Ankaros.System (servis istemcileri)
- [x] B: Figma'da Terminal, Ayarlar uygulaması ve Paket Merkezi
- [x] C: Ayarlar uygulaması (Duvar kağıdı, Alt çubuk, Hakkında sayfaları)
- [x] D: Terminal (libvterm)
- ~~E: Kendi uygulama paketimiz, F: Paket Merkezi~~: yerine Faz 4'teki uyumluluk katmanları
  ([karar 0016](kararlar/0016-uyumluluk-katmanlari.md))
- [x] E: Figma'da masaüstü cilası (Alt+Tab, yaslama, hızlı ayarlar, takvim, tüm uygulamalar, Klavye ve dil)
- [x] F: Pencere yönetimi: boyutlandırma, yaslama, Alt+Tab, animasyonlar, kısayollar
- [x] G: Alt çubuk ve başlat paneli
- [x] H: Ayarlar › Klavye ve dil
- [x] `v0.4.0`

## Faz 4: Başka sistemlerin uygulamaları (`v0.5.0`), tamamlandı

Ayrıntılı plan: [faz-4-plani.md](faz-4-plani.md)

- [x] A: Ses (PipeWire) ve D-Bus ([ses.md](ses.md)): imaj derlendi, QEMU'da ses aygıtı ve wpctl denendi; arayüz (kaydırıcı, sessiz düğmesi, simge) ekranda denendi
- [x] B: Compositor'ın eksik Wayland protokolleri ([wayland-protokolleri.md](wayland-protokolleri.md)). VS Code çalışıyor ([katmanlar.md](katmanlar.md))
- [x] C: Veri diski, kapsayıcı başlatıcısı ve Debian katmanı
- [x] D: `ankaros-apps` servisi ve `ank` komutu: `.deb` kurma
- [x] `v0.5.0`. Planın E–H adımları Faz 5'e taşındı, sonraki fazların numarası birer kaydı

## Faz 5: Paket Merkezi ve diğer katmanlar (`v0.6.0`), tamamlandı

Ayrıntılı plan: [faz-4-plani.md](faz-4-plani.md), E–H adımları

- [x] E: Figma'da Paket Merkezi
- [x] F: Paket Merkezi ([paket-merkezi.md](paket-merkezi.md))
- [x] G: XWayland ([xwayland.md](xwayland.md)): xwayland-satellite ile, ilk X11 uygulamasında başlar
- [x] H1: Fedora katmanı (`.rpm`)
- [x] H2: AppImage
- [x] `v0.6.0`

## Faz 6: x86_64 ve Windows uygulamaları (`v0.7.0`), sıradaki

- [x] x86_64 için imaj (Buildroot), CI'da iki mimari ([karar 0018](kararlar/0018-x86-64-imaji.md))
- [x] Windows katmanı: Wine ile `.exe` çalıştırma ([windows.md](windows.md), [karar 0021](kararlar/0021-windows-katmani.md))
- Windows'u sanal makinede çalıştırma: yapılmayacak ([karar 0021](kararlar/0021-windows-katmani.md))

## Faz 7: Dağıtım (`v0.8.0`)

- [x] Kurulum programı: metin ekranında ([kurulum.md](kurulum.md), [karar 0022](kararlar/0022-kurulum-diski.md))
- [x] USB'den açılan kurulum imajı (ISO yerine `.img`)
- [ ] Gerçek donanımda test
- [x] Kablosuz ağ (Wi-Fi): sürücüler, firmware, `wpa_supplicant`, Ayarlar › Ağ ve hızlı ayarlar ([docs/ag.md](ag.md)).
  Sanal kartla denendi, gerçek kart bekliyor
- [ ] Ekran kartı hızlandırması, Wi-Fi'den sonra, yalnızca x86_64 imajında:
  - Intel (`i915`, Mesa `iris`) ve AMD (`amdgpu`, Mesa `radeonsi`), firmware dosyalarıyla. İkisi de Mesa'nın LLVM ile
    derlenmesini ister: derleme uzar, imaj büyür.
  - Sürücü çalışmazsa bugünkü yazılımla çizime dönülmeli.
  - Sanal makinede yalnızca bir şeyi bozmadığı görülür, hızlandırma gerçek bilgisayarda denenmeli. NVIDIA kapsam dışı.
- [x] Uygulama mağazası ve ilk açılış ekranı ([paket-merkezi.md](paket-merkezi.md), [karar 0026](kararlar/0026-magaza.md))
- [x] Dosyaları uygun uygulamayla açma, USB bellekler, arşivler
- [x] Günlük pürüzler: açılış göstergesi, Türkçe harfe duyarsız arama, Çince/Japonca/Korece ve emoji yazı tipleri
- [x] Şifre, ağlar ve otomatik giriş sistem güncellenince korunuyor ([karar 0028](kararlar/0028-ayarlarin-yedegi.md))
- [x] İki sistem bölümü: imzalı güncelleme, açılmayan sürümden eskisine dönüş ([karar 0029](kararlar/0029-iki-sistem-bolumu.md))
- [x] Güncellemenin indirilmesi, Ayarlar › Güncelleme sayfası ve bildirimleri
- [ ] Projenin imza anahtarı ve ilk imzalı güncelleme
