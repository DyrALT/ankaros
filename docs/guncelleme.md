# Sistem güncellemesi

Diske kurulmuş ankaros ([kurulum.md](kurulum.md)) yeni sürümleri kendisi bulur, indirir ve kurar. Kullanıcı
Ayarlar › Güncelleme'den izler ve istediği zaman yeniden başlatır. Neden böyle yapıldığı:
[karar 0029](kararlar/0029-iki-sistem-bolumu.md).

| Parça | Görevi |
|---|---|
| `ankaros-updates` (`system/updates/`) | Günde bir denetler, indirir, kurdurur. Durumu `/run/ankaros/updates.sock`'tan verir |
| `guncelleme-indir` | Bildirimi ve imajı GitHub Releases'ten indirir, yarım kalanı sürdürür |
| `ankaros-guncelle` | İmzayı denetler, imajı öteki bölüme yazar, geri döner |
| `UpdateSettings.qml`, `UpdateCards.qml` | Ayarlar sayfası, masaüstündeki bildirim |

## Denetleme ve indirme

- Açılıştan bir dakika sonra ve günde bir denetlenir, ulaşılamazsa yarım saatte bir yeniden denenir. Kullanıcı
  denetlemediyse bağlantı sorunu gösterilmez.
- Adres sabittir: `releases/latest/download/ankaros-MİMARİ.guncelleme`. İmzası tutmayan bildirim diske alınmaz,
  sürümü ve yenilikleri gösterilmez.
- "Kendiliğinden indir" açıksa (varsayılan) yeni sürüm iner ve öteki bölüme yazılır, sonra bildirim çıkar. Kapalıysa
  bildirim indirmeden önce çıkar. Hiçbir zaman kendiliğinden yeniden başlatılmaz.
- Açılamayan ya da kullanıcının "Geri dön" ile bıraktığı sürüm kendiliğinden bir daha kurulmaz.
- Dosyalar ve seçimler `/var/lib/ankaros/guncelleme` klasöründedir (yalnızca root). Kurulan imaj silinir.
- Komutları `users` grubu verebilir: `ankarosctl updates status | check | download | cancel | back | automatic yes|no`.
- `/etc/ankaros/guncelleme-adresi` dosyası denemeler için başka bir adres verir. İmza yine denetlenir.

## Nasıl çalışır

1. Bildirimin imzası, mimarisi ve sürümü, sonra imajın SHA-256'sı denetlenir.
2. İmaj, çalışmayan sistem bölümüne yazılır, diskten geri okunup bir daha denetlenir. Çalışan sistem değişmez.
3. Bilgisayar yeniden başlayınca GRUB yeni bölümü **bir kez** dener.
4. Masaüstü ya da giriş ekranı gelirse yeni sürüm kalıcı olur (`guncelleme` servisi). Şifre ve ağ ayarları veri
   bölümündeki yedekten gelir ([karar 0028](kararlar/0028-ayarlarin-yedegi.md)).
5. Gelmezse eski sürüm açılır.

| Yeni sürümde sorun | Ne olur |
|---|---|
| Çekirdek okunamıyor | GRUB hemen eski sürümü açar |
| Çekirdek çöküyor, init başlamıyor | 10 saniye sonra yeniden başlar, eskisi açılır |
| Masaüstü 5 dakikada gelmiyor | Kendini yeniden başlatır, eskisi açılır |
| Tamamen donuyor | Kullanıcı kapatıp açar, eskisi açılır |
| Yazılırken elektrik kesiliyor | Eskisi açılır, güncelleme baştan yapılır |

## Komutlar

```bash
sudo ankaros-guncelle durum                                   # sürümler ve bekleyen güncelleme
sudo ankaros-guncelle kur ankaros-aarch64.guncelleme          # imzası ve imajı aynı klasörde olmalı
sudo ankaros-guncelle geri-don                                # sonraki açılışta önceki sürüm
```

`durum`, `ad=değer` satırları yazar: `destek` (diske kurulu değilse `hayir`), `surum`, `yuva` (çalışan bölüm),
`oteki` (öteki bölümdeki sürüm), `bekleyen` (yeniden başlatmayı bekleyen var mı), `acilamadi` (denenip açılamayan sürüm).

## Güncelleme paketi

```bash
./scripts/guncelleme-paketi.sh --anahtar-olustur ~/ankaros-guncelleme-anahtari     # bir kez
YENILIKLER=yenilikler.txt ./scripts/guncelleme-paketi.sh paket/ --anahtar ~/ankaros-guncelleme-anahtari
```

| Dosya | İçerik |
|---|---|
| `ankaros-MİMARİ.guncelleme` | Bildirim: sürüm, mimari, boyutlar, SHA-256'lar, yenilikler |
| `ankaros-MİMARİ.guncelleme.imza` | Bildirimin Ed25519 imzası |
| `ankaros-X.Y.Z-MİMARİ.img.zst` | Kök dosya sistemi, çekirdek dahil |

İmaj, `/usr/share/ankaros/guncelleme-anahtarlari/` klasöründeki `.pem` anahtarlarından biriyle imzalanmış
güncellemeleri kabul eder. **Klasör şu an boş, hiçbir güncelleme kabul edilmez:** projenin anahtarı oluşturulunca
açık yarısı `external/board/qemu/rootfs-overlay` altına konacak. Gizli anahtar depoya konmaz. Kaybolursa kurulu
sistemlere güncelleme gönderilemez, yedeklenmelidir.

### Yayınlamak

Release çıktıktan sonra, gizli anahtarın durduğu bilgisayarda. Betik iki mimarinin yayındaki imajlarını indirir,
paketler, imzalar ve aynı Release'e ekler. Bundan önce kurulu sistemler yeni sürümü görmez.

```bash
YENILIKLER=yenilikler.txt ./scripts/guncelleme-yayinla.sh v0.8.0 --anahtar ~/ankaros-guncelleme-anahtari
```

## Açılış ayarları

`kurulu.cfg` (GRUB menüsü), EFI bölümündeki `EFI/BOOT/grubenv` dosyasını okur:

| Ad | Anlamı |
|---|---|
| `yuva` | Kalıcı sistem bölümü, `a` ya da `b` |
| `deneme` | Sonraki açılışta bir kez denenecek bölüm. GRUB açmadan önce siler. |
| `aday` | Denenen bölüm, sonucu belli olunca silinir |
| `yarim` | Yazılmakta olan bölüm |

## Deneme

```bash
ctest --test-dir build/system -R guncelleme                         # betiğin mantığı, sahte disklerle
./scripts/kurulum-test.py --out /tmp/kurulum --guncelleme            # QEMU, 8 dakika: kurulum, güncelleme, bozuk sürümler, indirme
```
