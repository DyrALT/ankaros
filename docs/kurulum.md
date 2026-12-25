# Bilgisayara kurulum

`ankaros-kurulum.img`, USB bellekten açılan bir disk imajıdır ([karar 0022](kararlar/0022-kurulum-diski.md)).
ankaros'u kurmadan denemek ve diske kurmak için kullanılır.

> **Gerçek bir bilgisayarda henüz denenmedi.** Yalnızca QEMU'da, UEFI ve NVMe diskle denendi. İçinde önemli
> dosya olan bir bilgisayara kurmayın.

## Gerekenler

- UEFI ile açılan bir bilgisayar, Secure Boot kapalı
- En az 2 GB USB bellek, kurmak için en az 12 GB disk

## USB belleğe yazma

İmaj derlemeyle birlikte oluşur: `~/ankaros-output/images/ankaros-kurulum.img`. Bellekteki her şey silinir.
[balenaEtcher](https://etcher.balena.io) ya da Rufus ("DD" kipi) ile yazılabilir. Linux'ta (`sdX` yerine belleğin adı):

```bash
sudo dd if=ankaros-kurulum.img of=/dev/sdX bs=4M conv=fsync status=progress
```

## Menü

| Seçenek | Ne yapar |
|---|---|
| ankaros'u dene | Masaüstünü USB'den açar. Bilgisayarın disklerine dokunmaz. Değişiklikler USB'de kalır. |
| ankaros'u bu bilgisayara kur | Metin ekranında diski sorar, onay alır ve kurar. |

## Kurulum

1. Kurulabilecek diskler listelenir. Açılışın yapıldığı USB, kullanımda olan ve 12 GB'tan küçük diskler görünmez.
2. Diskin adı yazılır (ör. `nvme0n1`). Boş bırakmak vazgeçmektir.
3. Bilgisayarın şifresi iki kez sorulur.
4. `SİL` yazılınca **diskteki her şey silinir**. Buraya kadar hiçbir şey yazılmaz.

| Bölüm | Biçim | Boyut | İçerik |
|---|---|---|---|
| `ankaros-efi` | FAT32 | 256 MB | GRUB |
| `ankaros-kok-a` | ext4 | 3 GB | Sistem ve çekirdek |
| `ankaros-kok-b` | ext4 | 3 GB | Boş, güncellemenin yazılacağı ikinci sistem bölümü ([guncelleme.md](guncelleme.md)) |
| `ankaros-veri` | ext4 | kalanı | Ev klasörleri, uygulamalar ve katmanlar ([karar 0017](kararlar/0017-veri-diski.md)) |

Kurulan sistemde kullanıcı `ankaros`'tur, şifresi kurulumda seçilendir ve açılışta sorulur. İkisi de Ayarlar ›
Kullanıcı'dan değiştirilir. "ankaros'u dene" ile açılan sistemde şifre `ankaros`'tur.

## Yapı

| Dosya | Görevi |
|---|---|
| `external/board/qemu/post-image.sh` | Kurulum diskini hazırlar |
| `external/board/qemu/kurulum/` | GRUB menüleri, disk düzeni |
| `system/scripts/kurulum` | Kurulum seçilince çekirdeğin açtığı ilk süreç |
| `system/scripts/ankaros-kur` | Diski seçtirir, böler, kopyalar |
| `system/scripts/veri-diski` | Kurulu sistemde aynı diskin veri bölümünü bağlar |

Baştan sona deneme (dene, kur, kurulu diskten aç):

```bash
./scripts/kurulum-test.py --out /tmp/kurulum
```

## Sınırlar

- Wi-Fi sürücüleri ve firmware'leri var ama gerçek kartta denenmedi ([docs/ag.md](ag.md)). Kablolu ağda Intel, Realtek ve USB bağdaştırıcı sürücüleri var, firmware isteyenler çalışmayabilir.
- Ekran kartı hızlandırması yok, masaüstü yazılımla çizilir ve yavaştır.
- Diskin tamamı kullanılır, başka bir sistemin yanına kurulmaz.
- Güncellemeler henüz kendiliğinden inmiyor ([guncelleme.md](guncelleme.md)).
