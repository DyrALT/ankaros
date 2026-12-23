# 0027: USB bellekler için kendi disk servisi

- **Durum:** Kabul edildi
- **Tarih:** 2026-12-24

## Bağlam

Takılan USB bellek ankaros'ta görünmüyordu, açmak için Terminal'de `mount` yazmak gerekiyordu. Bağlamak root yetkisi
ister, masaüstü ise kullanıcının yetkisiyle çalışır.

## Değerlendirilen seçenekler

- **udisks2 (GNOME, KDE):** Olgun, ama polkit, GLib ve D-Bus servisleri getirir. ankaros'ta bunların hiçbiri kullanılmıyor.
- **udev kuralıyla kendiliğinden bağlama:** Kod gerekmez, ama kilitliyken takılan belleği de açar, güvenle çıkarma ve
  arayüze bilgi verme yolu yoktur.
- **Kendi servisimiz (`ankaros-disks`):** Ağ ve oturum servisleriyle aynı kalıp (Unix soketi, satır tabanlı protokol).

## Karar

`ankaros-disks` root olarak çalışır, udev'in bulduğu USB ve SD diskleri listeler. Bağlamayı kendisi başlatmaz: oturumu
açık ve kilitsiz masaüstü ister. Yalnızca `users` grubundakiler bağlayabilir ve çıkarabilir, sistemin çalıştığı disk
hiç gösterilmez. Bellekler `/run/media/<ad>`'a `nosuid,nodev` ile bağlanır.

## Sonuçlar

- Biçimler çekirdeğin desteklediğiyle sınırlıdır: FAT, exFAT, NTFS, ext4. Şifreli (LUKS, BitLocker) bellekler açılamaz.
- Bozuk ya da kötü niyetli bir dosya sistemi çekirdekte işlenir. Öteki dağıtımlarda da böyledir.
- Katmanların bağlama alanı `MS_PRIVATE` yerine `MS_SLAVE`: ankaros'ta sonradan bağlananlar çalışan uygulamada da
  görünür, tersi olmaz.
