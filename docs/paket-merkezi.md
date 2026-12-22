# Paket Merkezi

`ankaros-packages` (`shell/apps/packages/`): `.deb` dosyalarını kurar, kurulu uygulamaları ve uyumluluk
katmanlarını yönetir. Tasarımı Figma'da "Faz 5 · Paket Merkezi" sayfasındadır.

Uygulama kullanıcının yetkisiyle çalışır. Kurma, kaldırma ve katman işlerini root servisi `ankaros-apps` yapar
([katmanlar.md](katmanlar.md)), her iş için kullanıcının şifresi istenir.

## Sayfalar

- **Uygulamalar:** `ank kur` ya da Paket Merkezi ile kurulan paketler (sürüm, katman, boyut), süren kurulum ve
  başarısız olan son iş. "Aç" yalnızca başlat panelinde uygulaması olan paketlerde görünür.
- **Katmanlar:** servisin desteklediği katmanlar, şimdilik yalnızca Debian 13. Kurulur, güncellenir
  (`apt-get upgrade`) ve silinir. Silmek içindeki uygulamaları da siler, onay penceresi bunu söyler.

## Dosyadan kurma

1. "Paket seç" ev klasöründeki ve bir alt düzeydeki klasörlerdeki `.deb` dosyalarını yeniden eskiye listeler.
2. Onay penceresi paketin adını, yayıncısını, sürümünü ve boyutunu gösterir. Bilgiler dosyanın `control`
   bölümünden okunur (`debpackage.cpp`). Dosya güvenilmez olduğu için bunu root servisi değil, uygulama
   kullanıcının yetkisiyle yapar, boyutlar sınırlıdır. Başka bir işlemci için olan paket burada reddedilir.
3. Şifre doğruysa pencere kapanır, listede aşama ve yüzde görünür. "Durdur" yalnızca indirme aşamalarında
   etkindir: paket kurulurken kesmek katmanı bozabilir.

Pencere kapatılırsa iş sürer, yeniden açılınca ilerleme görünür. Hata mesajı ise yalnızca işi başlatan pencerede
kalır, ayrıntı `/var/log/ankaros-apps.log`'dadır.

## Yapı

| Dosya | Görevi |
|---|---|
| `shell/qml/Ankaros/System/packages.cpp` | Servisin istemcisi (`Packages`): `izle` aboneliği, işler |
| `shell/qml/Ankaros/System/Packages.qml` | Mac önizlemesi için sahte liste. Şifre `ankaros`, `zoom` bilerek başarısız olur |
| `shell/apps/packages/PasswordDialog.qml` | Bütün işlerin onay ve şifre penceresi |
| `system/apps/main.cpp` | İşi alt süreçte yapan servis |

Mac'te denemek için:

```bash
build/shell/apps/packages/ankaros-packages.app/Contents/MacOS/ankaros-packages --page layers
```

`--dialog pick|install|remove` bir iletişim penceresiyle açar, `--screenshot dosya.png` görüntüsünü kaydeder.

## Bilinen eksikler

- Onay penceresinde uygulamanın adı ve simgesi değil, paketin adı (`code`) görünür: bunlar `.deb`'in büyük olan
  veri bölümündedir.
- `control` bölümü zstd ile sıkıştırılmış paketlerin bilgisi, Debian katmanı kurulu değilse gösterilemez. Paket
  yine kurulabilir.
- Dosya yöneticisi yok, `.deb` dosyasına çift tıklayarak kurulamaz. Tasarımdaki Fedora satırı, katmanı yazılınca
  görünecek.
- UTM'de (gerçek GPU) denenmedi.
