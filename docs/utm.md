# ankaros'u UTM'de çalıştırmak

`run-qemu.sh --gui` ve CI testi yazılımsal çizim (softpipe) kullanır: masaüstü açılır ama
animasyonlar yavaştır. UTM'de sanal GPU'nun 3B hızlandırması açılabilir: ankaros'taki Mesa'nın virgl
sürücüsü çizim komutlarını UTM'ye gönderir, UTM de bunları Mac'in GPU'sunda Metal ile çizer (ANGLE).
Masaüstünün gerçek hızını görmek için UTM kullanılır.

UTM ücretsizdir: <https://mac.getutm.app>. UTM 4.7.5 ile denendi.

## Kurulum (betikle)

İmaj derlendikten sonra:

```bash
./scripts/utm-olustur.sh
```

Betik UTM'de `ankaros` adında bir sanal makine oluşturur. UTM'de onu başlatınca birkaç saniye içinde
masaüstü gelir. Başka bir ad için: `./scripts/utm-olustur.sh deneme`.

- İlk çalıştırmada macOS, terminalin UTM'yi denetlemesi için izin ister. İzin verilmezse betik takılır.
- UTM'nin betik arayüzü kernel ile açılışı ayarlayamadığı için betik UTM'yi bir kez kapatıp açar.
  Çalışan bir sanal makine varken betik durur, hiçbir şeyi kapatmaz.
- Kök dosya sistemi sanal makinenin klasörüne kopyalanır. Sonradan yeni bir imaj derlemek sanal
  makineyi değiştirmez. Yeni imajı denemek için sanal makineyi UTM'den kapatıp diskini ve kernel'ini
  güncelle:

  ```bash
  ./scripts/utm-olustur.sh --guncelle            # "ankaros" sanal makinesi
  ./scripts/utm-olustur.sh --guncelle deneme     # başka bir ad
  ```

  Şifre, ağ ayarları ve otomatik giriş korunur ([karar 0028](kararlar/0028-ayarlarin-yedegi.md)). `/etc`'de elle yapılan diğer
  değişiklikler silinir. Yedek bu özellikle gelen imajın ilk açılışında başlar, ona geçilen güncellemede ayarlar
  bir kez daha silinir.
- Sanal makinenin ikinci bir diski var: 16 GB'lık **veri diski** (`veri.qcow2`, yer kapladıkça büyür,
  [karar 0017](kararlar/0017-veri-diski.md)). ankaros onu ilk açılışta biçimlendirip `/var/lib/ankaros`'a
  bağlar. Kurulan uygulamalar ve katmanlar burada durur, `--guncelle` ona dokunmaz. Eski bir sanal makinede
  yoksa `--guncelle` UTM kapalıyken ekler.
- Pano Mac ile paylaşılır (UTM'de Sharing › Clipboard Sharing açıkken, varsayılan): Mac'te kopyalanan metin
  ankaros'ta yapıştırılır, tersi de çalışır ([pano.md](pano.md)).

## Sanal makinenin ayarları

Betiğin kurduğu ayarlar. Elle kurulum yapılırsa ya da bir şey ters giderse bunlarla karşılaştır:

| Ayar | Değer | Neden |
|---|---|---|
| Arka uç | QEMU (Apple Virtualization değil) | GPU hızlandırması yalnızca QEMU arka ucunda var |
| Mimari, makine | aarch64, `virt`, hipervizör açık, UEFI kapalı | Kernel doğrudan açılır, önyükleyici yok |
| Bellek, işlemci | 2048 MB, 4 çekirdek | |
| Display | `virtio-gpu-gl-pci`, Retina modu açık, dinamik çözünürlük kapalı | 3B hızlandırmalı sanal GPU. Retina modunda ekran Mac'in gerçek çözünürlüğünde gösterilir, ankaros arayüzü 2 kat ölçekle çizer. Kapalıyken yarı çözünürlükteki görüntü büyütülür, yazılar ve simgeler bulanık görünür. Dinamik çözünürlük açıkken sanal makine açıldığı andaki pencere boyutunu alıyor; compositor sonradan değişen çözünürlüğe uymadığı için kapalı. |
| Drives | Linux Kernel: `Image`. Disk: kök dosya sistemi, arayüz VirtIO | Disk ankaros'ta `/dev/vda` olur |
| QEMU › Arguments | `-append "rootwait root=/dev/vda console=ttyAMA0"`, `-device virtio-keyboard-pci`, `-device virtio-tablet-pci`, `-global virtio-gpu-gl-pci.xres=2880`, `-global virtio-gpu-gl-pci.yres=1800` | Çekirdekte USB girdi sürücüsü yok, klavye ve fare virtio aygıtlarıdır. Ekran sabit 2880×1800 (Retina'da 1440×900 noktalık pencere). |

UTM, Arguments'taki her satırı boşluklardan böler. Birden çok kelimelik değerler tırnak içinde
yazılmalıdır, yoksa QEMU `root=/dev/vda`'yı dosya adı sanıp açılmaz.

## GPU hızlandırması çalışıyor mu?

Seri konsolda (UTM'de sanal makinenin Serial penceresi) ya da Terminal'de:

```bash
dmesg | grep virgl                            # "[drm] features: +virgl ..." görünmeli
echo 'export QSG_INFO=1' > /etc/profile.d/qsg-info.sh
ankarosctl restart ankaros-session
grep RENDERER /var/log/ankaros-compositor.log
```

Hızlandırma açıksa son komut şunu gösterir:

```text
OpenGL VENDOR: Mesa RENDERER: virgl (ANGLE (Apple, ANGLE Metal Renderer: Apple M2 Pro, ...) VERSION: OpenGL ES 3.0 Mesa 26.0.1
```

`softpipe` ya da `llvmpipe` görünüyorsa sanal makine 2B GPU ile açılmıştır, Display ayarını kontrol et.

## Sorunlar

| Belirti | Neden ve çözüm |
|---|---|
| `Could not open 'root=/dev/vda'` | `-append` değeri tırnak içinde değil |
| `VFS: Unable to mount root fs` | Kök dosya sistemi diski VirtIO arayüzünde değil |
| Masaüstü geliyor, fare ve klavye çalışmıyor | QEMU argümanlarındaki virtio girdi aygıtları eksik |
| `Failed to initialize EGL display ... EGL_WL_bind_wayland_display` | Zararsız. Uygulamalar ekran belleğini GPU üzerinden değil, paylaşılan bellekle gönderir. Mesa bu uzantıyla derlendikten sonraki imajlarda görünmemeli, ama UTM'de denenmedi. |
| Betik "Sanal makine oluşturuluyor"da takılıyor | macOS'un otomasyon izni penceresi cevap bekliyor |

## UTM'de denenmeyenler

Aşağıdakiler gerçek bir Mac'te çalıştırılmadı, Windows'taki QEMU (WHPX) denemelerine ve kaynak koduna dayanır:

- KMS ekran modu (`ankaros.mode` çekirdek argümanı, yoksa 1440x900; yedek `/etc/ankaros/kms.json`) yalnızca
  x86_64'te kullanılır, aarch64'te
  [`ankaros-grafik.sh`](../external/board/qemu/rootfs-overlay/etc/profile.d/ankaros-grafik.sh) dosyayı hiç
  vermez. Retina'da ekranın 2880x1800'de kalması UTM'nin `xres` ve `yres` ayarlarına bağlı, Mac'te
  doğrulanmadı.
- Penceredeki uygulamaların GPU ile çizmesi (Mesa `EGL_WL_bind_wayland_display`, `linux-dmabuf`) yalnızca
  QEMU'da (x86_64, virgl) ölçüldü. UTM'nin ANGLE/Metal arka ucunda ve aarch64'te denenmedi.
