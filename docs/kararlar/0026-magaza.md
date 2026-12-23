# 0026: Mağaza: seçilmiş uygulamalar Debian deposundan kurulur

- **Durum:** Kabul edildi
- **Tarih:** 2026-12-24

## Bağlam

ankaros'ta tarayıcı, ofis programı ya da PDF okuyucu yoktu. Katmanlar bunları çalıştırabiliyor, ama kullanıcının
paketi başka bir yerden bulup indirmesi ya da katmanda `apt` kullanması gerekiyordu.

## Değerlendirilen seçenekler

- **Uygulamaları imaja gömmek:** İnternetsiz de çalışır. İmaj 1,5 GB'tan fazla büyür, güncelleme için bütün sistem
  yeniden yayınlanır, istemeyen kullanıcı da taşır.
- **Flatpak ve Flathub:** Uygulama başına yalıtım ve geniş seçim. Kendi çalışma ortamlarını (her biri yaklaşık 1 GB)
  ve yeni bir katman türünü getirir.
- **Debian deposu:** Katman, kurma servisi, başlat paneli kaydı ve güncelleme zaten var. Paketleri Debian imzalar ve
  güvenlik güncellemelerini yayınlar.

## Karar

Paket Merkezi'nin "Keşfet" sayfası Debian deposunun önünde durur. Elle seçilmiş, Türkçe tanıtımı olan kısa bir liste
(`magaza.tsv`) ve deponun tamamında arama sunar. İlk açılışta aynı listeden seçim yapılır. Liste sistemle gelir, uygulamalar
gelmez.

Kurma root servisinde kalır ve kullanıcının şifresini ister. Servis yalnızca paket adı alır, seçenek almaz. Arama ve bilgi
okuma root istemediği için kullanıcının yetkisiyle yapılır.

Listedeki uygulamalar önerilen paketler olmadan kurulur, gerekenler listede açıkça yazar.

## Sonuçlar

- Sürümler Debian 13'ünkidir, en yenisi olmayabilir.
- Listedeki boyutlar elle ölçülür ve zamanla kayar. Katman kuruluysa gerçek boyut apt'ten okunur.
- Depodaki paketlerin açıklamaları İngilizcedir.
- Listede olmayan bir paketin gerçekten pencereli bir uygulama olup olmadığı kurulmadan bilinmez.
- Seçilmiş uygulamaların simgeleri kabukla gelir, telifleri kendi projelerinindir.
