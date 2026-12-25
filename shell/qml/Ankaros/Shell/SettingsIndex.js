// Başlat panelinde aranabilen ayarlar. page, Ayarlar uygulamasının sayfa kimliğidir
// (shell/apps/settings/SettingsPanel.qml). Yeni bir ayar eklenince buraya da eklenir.
.pragma library

const entries = [
    { title: "Açık ve koyu tema", page: "appearance", pageTitle: "Görünüm",
      keywords: "tema açık koyu karanlık gece mod renk görünüm" },
    { title: "Vurgu rengi", page: "appearance", pageTitle: "Görünüm",
      keywords: "vurgu renk renkli tema duvar kağıdı turuncu mavi yeşil mor accent" },
    { title: "Pencere düğmeleri", page: "appearance", pageTitle: "Görünüm",
      keywords: "pencere düğme kapat küçült büyüt sol sağ simge renkli daire" },
    { title: "Duvar kağıdı", page: "wallpaper", pageTitle: "Duvar kağıdı",
      keywords: "duvar kağıdı arka plan resim ankara taşı bozkır kehribar gece" },
    { title: "Kilit ekranında duvar kağıdı", page: "wallpaper", pageTitle: "Duvar kağıdı",
      keywords: "kilit giriş ekranı duvar kağıdı" },
    { title: "Sabitlenmiş uygulamalar", page: "taskbar", pageTitle: "Alt çubuk",
      keywords: "alt çubuk sabitle uygulama sıra görev" },
    { title: "Saat ve tarih", page: "taskbar", pageTitle: "Alt çubuk",
      keywords: "saat tarih 24 12 biçim" },
    { title: "Wi-Fi", page: "network", pageTitle: "Ağ",
      keywords: "wifi wi-fi kablosuz ağ internet şifre bağlan modem" },
    { title: "Kablolu ağ", page: "network", pageTitle: "Ağ",
      keywords: "ağ internet kablo ethernet ip adres dns ağ geçidi dhcp bağlantı" },
    { title: "Şifre", page: "user", pageTitle: "Kullanıcı",
      keywords: "şifre parola kullanıcı hesap değiştir" },
    { title: "Otomatik giriş", page: "user", pageTitle: "Kullanıcı",
      keywords: "otomatik giriş oturum açılış kullanıcı" },
    { title: "Klavye düzeni", page: "keyboard", pageTitle: "Klavye ve dil",
      keywords: "klavye düzen türkçe q f ingilizce us dil yazı tuş" },
    { title: "Varsayılan uygulamalar", page: "defaults", pageTitle: "Varsayılan uygulamalar",
      keywords: "varsayılan uygulama aç dosya tür tarayıcı web pdf belge resim video müzik birlikte" },
    { title: "Sistem güncellemesi", page: "update", pageTitle: "Güncelleme",
      keywords: "güncelleme güncelle yeni sürüm yenilikler denetle indir önceki sürüm geri dön" },
    { title: "Sistem bilgisi", page: "about", pageTitle: "Hakkında",
      keywords: "hakkında sürüm çekirdek işlemci bellek disk ekran kartı açılış süresi" }
];

// Sorgunun bütün kelimeleri başlıkta, sayfa adında ya da anahtar kelimelerde geçen ayarlar. Başlığında
// geçenler önce, eşitlerde listedeki sıra (sort eşitlerin yerini değiştirebilir).
// rank: SearchText.rank (Ankaros.UI)
function search(query, rank) {
    return entries
        .map((entry, index) => ({
            entry: entry,
            index: index,
            rank: rank(query, entry.title, entry.pageTitle + " " + entry.keywords)
        }))
        .filter(match => match.rank >= 0)
        .sort((a, b) => a.rank - b.rank || a.index - b.index)
        .map(match => match.entry);
}
