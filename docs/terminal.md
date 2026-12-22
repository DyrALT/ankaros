# Terminal

ankaros'un kendi terminali `ankaros-terminal`. Kodu `shell/apps/terminal/` klasöründe. Neden libvterm:
[karar 0014](kararlar/0014-terminal-libvterm.md). Tasarımı Figma'daki "Faz 3 · Uygulamalar" sayfasında
(Terminal, açık ve koyu).

| Açık tema | Koyu tema |
|---|---|
| ![Terminal, açık tema](gorseller/vm-terminal-acik.png) | ![Terminal, koyu tema](gorseller/vm-terminal-koyu.png) |

## Özellikler

- xterm öykünmesi (`TERM=xterm-256color`): 16, 256 ve 24 bit renk, kalın, italik, altı çizili, ters renk,
  geniş karakterler (漢), tam ekran uygulamalar (`vi`, `less`, `top`)
- Sekmeler. Sekmenin başlığı programın verdiği başlık. ankaros'un kabuk istemi başlığı
  `kullanıcı@makine: klasör` olarak ayarlar (`/etc/profile.d/ankaros-kabuk.sh`). Başlık verilmezse
  Terminal kabuğun klasörünü `/proc` üzerinden okumayı dener. Busybox setuid kurulu olduğu için bu ankaros'un
  kendi kabuğunda (`/bin/sh`) çalışmaz, başka kabuklarda çalışır.
- Sekmeler sürüklenerek sıralanır. Sekme çubuğun dışına (40 px'ten uzağa) sürüklenip bırakılınca yeni bir
  pencereye taşınır, içinde çalışan program kesilmez. Yeni pencere farenin olduğu yerde açılır (compositor bir
  uygulamanın ikinci ve sonraki pencerelerini fareye yerleştirir). Tek sekmeli pencerede sekme taşınmaz.
- Birden çok pencere: hepsi aynı süreçtedir. Başlat panelinden ya da alt çubuktan Terminal'e tıklamak en son
  kullanılan penceresini öne getirir, yeni pencere Ctrl+Shift+N ile açılır.
- Fareyle seçme (çift tıklama kelimeyi seçer), kopyalama ve yapıştırma. Pano compositor üzerinden diğer
  uygulamalarla paylaşılır. Kabuk istediyse yapıştırılan metin işaretlenir ("bracketed paste").
- 5000 satırlık kaydırma geçmişi (fare tekerleği, Shift+PageUp/PageDown)
- Yazı tipi JetBrains Mono (SIL OFL, uygulamaya gömülü). Boyutu Ctrl+artı/eksi ile değişir, saklanır
  (`~/.config/ankaros/ankaros-terminal.conf`).
- Renkler temayla birlikte değişir. İmleç, seçim ve istemdeki kullanıcı adı vurgu renginde (karar 0020).

## Kısayollar

| Kısayol | İşlem |
|---|---|
| Ctrl+Shift+T | Yeni sekme |
| Ctrl+Shift+N | Yeni pencere |
| Ctrl+Shift+W | Sekmeyi kapat (son sekmeyle pencere de kapanır) |
| Ctrl+Tab, Ctrl+PageDown / Ctrl+Shift+Tab, Ctrl+PageUp | Sonraki / önceki sekme |
| Ctrl+Shift+C / Ctrl+Shift+V | Kopyala / yapıştır (orta tuş da yapıştırır) |
| Ctrl+artı, Ctrl+eksi, Ctrl+0 | Yazı boyutu büyüt, küçült, varsayılana döndür |
| Shift+PageUp / Shift+PageDown | Geçmişte yukarı / aşağı (alternatif ekranda, yani less, vim gibi tam ekran uygulamalarda geçmiş gösterilmez, tuş uygulamaya gider) |

Diğer bütün tuşlar (Ctrl+C, Ctrl+D, Ctrl+W...) kabuğa gider.

## Yapı

| Dosya | Görevi |
|---|---|
| `terminalscreen.cpp` (`TerminalScreen`) | libvterm'i sarar: kabuğun çıktısını yorumlar, görünen satırları ve geçmişi tutar, tuşları baytlara çevirir. Qt Quick'e bağlı değil, birim testleri bunu dener. |
| `ptyprocess.cpp` (`PtyProcess`) | Kullanıcının giriş kabuğunu sözde terminalde (`forkpty`) başlatır, çalışma klasörünü bulur |
| `terminalview.cpp` (`TerminalView`) | Bir sekme: ekranı çizer (`QQuickPaintedItem`), klavye, fare, seçim ve kaydırma |
| `Main.qml` | Uygulama: pencereler, sekmelerin terminalleri, ayarlar, temaya göre renkler. Terminaller pencereye değil buraya aittir, sekme pencereler arasında taşınırken kabuk kapanmaz. |
| `TerminalWindow.qml` | Bir pencere: sekme çubuğu (sürükleyerek sıralama ve ayırma), kısayollar |

Ekran her değiştiğinde görünen satırlar QPainter ile çizilir. Aynı biçimdeki karakterler tek seferde
çizilir. Bu, yazılımsal çizimde (QEMU, softpipe) bile akıcı. Çok büyük çıktıda (ör. `cat` ile büyük bir
dosya) bir okumada en çok 256 KB işlenir, arayüz donmaz.

Kabuk istemi ve `ls` renkleri imajdaki `/etc/profile.d/ankaros-kabuk.sh`'tan gelir. İstemin rengini
Terminal kabuğa `ANKAROS_ACCENT_RGB` (`r;g;b`) ile verir. Vurgu rengi değişince açık sekmelerin istemi eski
renkte kalır, yeni sekmeler yeni rengi alır. Masaüstünde açılan
kabukta `QT_QPA_PLATFORM` Wayland kalır, oradan başlatılan Qt uygulamaları pencere olarak açılır.

## Geliştirme

```bash
cmake --build build/shell
ctest --test-dir build/shell                       # TerminalScreen'in birim testleri
build/shell/apps/terminal/ankaros-terminal.app/Contents/MacOS/ankaros-terminal   # Mac'te, zsh ile
```

Mac'te libvterm Homebrew'dan gelir (`brew install libvterm`), ankaros imajında BR2_EXTERNAL'daki
`libvterm` paketi derler (`external/package/libvterm`).
