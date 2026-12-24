# 0029: Güncelleme: iki sistem bölümü, imzalı imaj ve kendiliğinden geri dönüş

- **Durum:** Kabul edildi
- **Tarih:** 2026-12-24

## Bağlam

Diske kurulan ankaros'un ([karar 0022](0022-kurulum-diski.md)) güncellenme yolu yoktu. Güncelleme sırasında elektrik
kesilebilir, yeni sürüm bir bilgisayarda açılmayabilir. İkisinde de bilgisayar kullanılabilir kalmalı. Dosyalar,
uygulamalar ve ayarlar veri bölümünde ([0017](0017-veri-diski.md), [0023](0023-ev-klasoru.md),
[0028](0028-ayarlarin-yedegi.md)), sistem bölümü bütünüyle değiştirilebilir.

## Değerlendirilen seçenekler

- **Dosyaları çalışan sistemin üstüne yazmak (paketlerle):** Az indirir. Yarıda kalırsa sistem karışır, geri dönmek
  için eski dosyaların saklanması gerekir.
- **Tek sistem bölümü ve kurtarma sistemi:** Az yer kaplar. Yeni sürüm açılmazsa kullanıcı kurtarmayla uğraşır.
- **İki sistem bölümü (A/B):** Android ve ChromeOS'un yolu. 3 GB fazladan yer ister, yanlış giden her şeyde eski
  sürüm yerinde durur.

Hazır araçlar (RAUC, SWUpdate) aynı işi yapar. İkisi de Buildroot'ta var, ama önyükleyici ve "açıldı" denetimi yine
bizim yazmamız gereken parçalar. Geriye kalan iş küçük bir betiktir.

## Karar

- Diskte iki sistem bölümü vardır: `ankaros-kok-a` ve `ankaros-kok-b`, 3'er GB. Güncelleme her zaman çalışmayana
  yazılır. Çekirdek her sürümün kendi bölümündedir (`/boot`), çekirdekle sistem ayrı düşemez.
- Yeni yazılan bölüm **bir kez denenir**. GRUB denemeyi açmadan önce `grubenv`'den siler. Sürüm kendini kalıcı
  yapamadan bilgisayar yeniden başlarsa (çöküş, donunca kapatma, elektrik) eski sürüm açılır.
- Masaüstü ya da giriş ekranı çizilir ve compositor 15 saniye ayakta kalırsa sürüm kalıcı olur. 5 dakikada
  olmazsa sistem kendini yeniden başlatır.
- Güncelleme tam bir ext4 imajıdır (zstd). Bildirimi Ed25519 ile imzalanır, bildirimde imajın SHA-256'sı vardır.
  İmaj yazıldıktan sonra diskten okunup bir daha denetlenir. Açık anahtar imajdadır, gizlisi depoda ve CI'da yoktur.
- Çalışandan yeni olmayan sürüm kurulmaz: imzalı ama eski, açığı olan bir sürüm yeni diye verilemez. Eski sürüme
  yalnızca kullanıcı döner, öteki bölümde duruyorsa.

## Sonuçlar

- Elektrik ne zaman kesilirse kesilsin açılabilen bir sistem kalır.
- Her güncelleme imajın tamamını indirir.
- Yeni sürümün ilk 15-20 saniyesinde kapatılan bilgisayar eski sürüme döner, güncelleme yeniden denenmelidir.
- Eski sürüme dönülünce dosyalar yeni sürümdeki halleriyle kalır. Yeni sürümün biçimini değiştirdiği bir ayarı eskisi
  okuyamayabilir.
- GRUB ve menüsü kurulumda yazılır, güncellemeyle değişmez. Değişmesi gerekirse ayrıca düşünülmeli.
- İmza yalnızca güncellemeyi korur, açılış zinciri (Secure Boot) imzasızdır.
- Bu karardan önce kurulmuş, tek sistem bölümlü bir disk güncellenemez, yeniden kurulur.
