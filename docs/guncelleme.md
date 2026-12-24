# Sistem güncellemesi

Diske kurulmuş ankaros ([kurulum.md](kurulum.md)) yeni sürüme `ankaros-guncelle` ile geçer. Neden böyle yapıldığı:
[karar 0029](kararlar/0029-iki-sistem-bolumu.md). İndirme ve Ayarlar'daki sayfa henüz yok, dosyalar elle verilir.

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
sudo ankaros-guncelle kur ankaros-0.8.0-aarch64.guncelleme    # imzası ve imajı aynı klasörde olmalı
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
| `ankaros-X.Y.Z-MİMARİ.guncelleme` | Bildirim: sürüm, mimari, boyutlar, SHA-256'lar, yenilikler |
| `ankaros-X.Y.Z-MİMARİ.guncelleme.imza` | Bildirimin Ed25519 imzası |
| `ankaros-X.Y.Z-MİMARİ.img.zst` | Kök dosya sistemi, çekirdek dahil |

İmaj, `/usr/share/ankaros/guncelleme-anahtarlari/` klasöründeki `.pem` anahtarlarından biriyle imzalanmış
güncellemeleri kabul eder. **Klasör şu an boş, hiçbir güncelleme kabul edilmez:** projenin anahtarı oluşturulunca
açık yarısı `external/board/qemu/rootfs-overlay` altına konacak. Gizli anahtar depoya konmaz. Kaybolursa kurulu
sistemlere güncelleme gönderilemez, yedeklenmelidir.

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
./scripts/kurulum-test.py --out /tmp/kurulum --guncelleme            # QEMU, 6 dakika: kurulum, güncelleme, bozuk sürümler
```
