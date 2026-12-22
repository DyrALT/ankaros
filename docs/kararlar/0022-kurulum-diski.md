# 0022: Kurulum diski: UEFI, GRUB ve metin ekranında kurulum aracı

- **Durum:** Kabul edildi
- **Tarih:** 2026-12-23

## Bağlam

İmaj bugüne kadar çekirdeği dışarıdan verilen bir sanal makinede açılıyordu. Gerçek bilgisayarda denemek ve
diske kurmak için önyükleyici, donanım sürücüleri ve bir kurulum aracı gerekiyor. Kurulum diski siler: yanlış
diske dokunmamak görünüşten önemlidir.

## Değerlendirilen seçenekler

- **Dosya biçimi, ISO ya da `.img`:** ISO, CD için tasarlanmıştır, USB'den de açılması için `xorriso` ile melez
  hazırlanır. `.img` doğrudan bölümlenmiş bir disktir: USB'ye olduğu gibi yazılır, sanal makineye disk olarak
  takılır.
- **Önyükleyici, GRUB ya da systemd-boot:** İkisi de olur. GRUB Buildroot'ta iki mimari için de hazır.
- **Kurulum arayüzü, grafik ya da metin:** Grafik kurulum, GPU sürücüsü olmayan bilgisayarda masaüstünün
  açılmasına bağlıdır. Metin ekranı en az parçayla çalışır.
- **Kopyalama, canlı sistemden ya da ayrı arşivden:** Ayrı arşiv imajı iki katına çıkarır.

## Karar

- `ankaros-kurulum.img`: GPT, bir EFI bölümü (GRUB ve çekirdek) ve kök bölüm. Yalnızca UEFI.
- Menüde iki seçenek vardır: denemek ve kurmak. Denerken bilgisayarın disklerine dokunulmaz.
- Kurulum metin ekranındadır (`ankaros-kur`). Masaüstü ve servisler başlamaz, kök salt okunurdur.
- Diskin adı elle yazılır ve ayrıca "SİL" onayı istenir. Hiçbir disk önceden seçili değildir.
- Kök bölüm PARTUUID ile, veri bölümü yalnızca aynı diskte aranır.
- Initramfs yoktur, gereken sürücüler çekirdeğin içindedir.
- GPU sürücüsü yoksa UEFI'nin ekranı kullanılır (`simpledrm`), masaüstü yazılımla çizilir.

## Sonuçlar

- Intel ve AMD ekran kartları şimdilik hızlandırmasızdır: Mesa sürücüleri ve firmware ayrı bir iştir.
- Secure Boot kapatılmalıdır, BIOS (UEFI'siz) bilgisayarlar desteklenmez.
- Diskin tamamı kullanılır, başka bir işletim sisteminin yanına kurulamaz.
- Grafik kurulum aracı sonra aynı `ankaros-kur`'un üstüne yazılabilir.
