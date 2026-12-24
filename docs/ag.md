# Ağ

Kablolu ağı ve Wi-Fi'yi `ankaros-network` servisi yönetir. Neden kendi servisimiz:
[karar 0011](kararlar/0011-ag-servisi.md), Wi-Fi: [karar 0024](kararlar/0024-wifi.md).
Kod `system/network/` klasöründedir, C++20 ile yazılmıştır ve Qt kullanmaz.

- Kartları kendisi bulur (`eth0`, `enp3s0`, `wlan0`...), sonradan takılan USB kartları da görür. Her türden ilk
  kart kullanılır.
- Kablo takılınca kablolu kartı `/etc/ankaros/network.conf`'taki ayara göre açar, çıkarılınca adresi ve rotayı siler:
  - DHCP: BusyBox'ın `udhcpc`'si çalışır. Adresi, rotayı ve `resolv.conf`'u BusyBox'ın varsayılan betiği
    ayarlar.
  - Statik: adres ve varsayılan rota `ip` ile, DNS `/etc/resolv.conf`'a yazılarak ayarlanır.
    Her satırın sonunda hangi karta ait olduğu yazar (`# eth0`), kartlar birbirinin satırına dokunmaz.
- İkisi de bağlıyken kablo kullanılır: Wi-Fi'nin varsayılan rotası 600 önceliklidir
  ve kablolu ağın DNS'leri öndedir (`system/scripts/ag-onceligi`). Kablo çıkarılınca trafik Wi-Fi'ye geçer.
- Yerel arayüzü (`lo`) de açar.
- Durumu doğrudan çekirdekten okur:
  - kablo: `/sys/class/net/<kart>/carrier`
  - adres: `getifaddrs`
  - ağ geçidi: `/proc/net/route`
  - DNS: `resolv.conf`
- Değişiklikleri netlink ile anında fark eder ve abonelere gönderir.

## network.conf

```ini
# mode: dhcp (adres ağdan otomatik alınır) ya da static (aşağıdaki değerler)
mode = static
address = 192.168.1.50/24
gateway = 192.168.1.1
dns = 1.1.1.1 9.9.9.9
```

- Dosya yoksa DHCP kullanılır. Geçersiz bir ayar günlüğe yazılır, yine DHCP kullanılır.
- `gateway` ve `dns` isteğe bağlıdır.
- Ayarlar › Ağ'dan değiştirilince dosya yeniden yazılır.

## Wi-Fi

- Servis `wpa_supplicant`'ı kendisi başlatır ve denetim soketiyle (`/run/wpa_supplicant`) yönetir: tarama, bağlanma,
  kayıtlı ağa kendiliğinden bağlanma. D-Bus kullanılmaz.
- Ağa girilince o ağın IP ayarı uygulanır (varsayılan DHCP), çıkılınca silinir.
- WPA2, WPA3, ikisini birlikte sunan ağlar, şifresiz ağlar ve gizli ağlar desteklenir. Kurumsal ağlar (kullanıcı adıyla
  girilen, ör. eduroam) ve WEP desteklenmez, listede soluk görünür.
- Bağlanma en çok 30 sn sürer. Olmazsa yeni ağ kaydedilmez, önceki ağa dönülür.
- Sürücüler çekirdek modülüdür, udev kartı görünce yükler. Firmware'ler `/lib/firmware`'dedir ve sıkıştırılmıştır.
  Desteklenen aileler: Intel (iwlwifi), Realtek (rtlwifi, rtw88, rtw89, rtl8xxxu), MediaTek ve Ralink (mt76, rt2800),
  Qualcomm ve Atheros (ath9k, ath10k, ath11k, ath12k), Broadcom (brcmsmac, brcmfmac).
- 5 GHz kanalları Türkiye kurallarına göre açılır (`country=TR`).

Kayıtlı ağlar `/etc/ankaros/wifi.conf`'tadır, dosyayı yalnızca root okur:

```ini
enabled = yes

# Ev-5G
network = 45762d3547
security = psk
password = 6f726e656b31323334
autoconnect = yes
```

- Ağ adı ve şifre onaltılık yazılır, çünkü ikisinde de her karakter bulunabilir. **Bu şifreleme değildir.**
- Statik adres için `network.conf`'taki `mode`, `address`, `gateway`, `dns` satırları eklenir.
- Dosya kök dosya sistemindedir. `network.conf` gibi veri diskinde yedeklenir, sistem güncellenince geri yüklenir
  ([karar 0028](kararlar/0028-ayarlarin-yedegi.md)).

## Denetim soketi

`/run/ankaros/network.sock`. Protokol `system/common/protocol.h`'de.

| Komut | Kim gönderebilir | Ne yapar |
|---|---|---|
| `status` | herkes | Durumu döner (aşağıda) |
| `watch` | herkes | Durumu döner ve bağlantıyı açık tutar, durum her değiştiğinde yenisini gönderir |
| `set`, `dhcp` | root, `netdev` grubu | DHCP'ye geçer |
| `set`, `static`, adres, ağ geçidi, DNS | root, `netdev` grubu | Statik adrese geçer. DNS boşlukla ayrılmış adreslerdir, boş alan `-` yazılır. |
| `wifi`, `on` \| `off` \| `scan` | root, `netdev` grubu | Wi-Fi'yi açar, kapatır, çevreyi tarar |
| `wifi`, `connect`, ağ, [şifre] | root, `netdev` grubu | Bağlanır, cevap sonuç belli olunca gelir ("Şifre yanlış") |
| `wifi`, `forget`, ağ | root, `netdev` grubu | Kayıtlı ağı siler |
| `wifi`, `autoconnect`, ağ, `yes` \| `no` | root, `netdev` grubu | Kendiliğinden bağlanmayı açar, kapatır |
| `wifi`, `set`, ağ, `dhcp` \| `static`... | root, `netdev` grubu | Ağın IP ayarı, `set` gibi |

`wifi` komutlarında ağ, adının onaltılık hâlidir. `ankarosctl` adı kendisi çevirir.

Durum satırları:

| Alan | Örnek |
|---|---|
| `interface` | `eth0` |
| `carrier` | `1` kablo takılı, `0` değil |
| `mac` | `52:54:00:12:34:56` |
| `mode` | `dhcp` ya da `static` |
| `address`, `gateway`, `dns` | o anki değerler, ör. `10.0.2.15/24` |
| `config.address`, `config.gateway`, `config.dns` | `network.conf`'taki statik değerler |

| `wifi.interface` | `wlan0`, kart yoksa boş (öteki `wifi.` satırları da gelmez) |
| `wifi.enabled`, `wifi.blocked` | `1` ya da `0`. `blocked`: bilgisayarın donanım anahtarı kapalı |
| `wifi.state` | `off`, `disconnected`, `connecting`, `connected` |
| `wifi.ssid`, `wifi.name` | ağın onaltılık ve okunur adı |
| `wifi.signal`, `wifi.band`, `wifi.security` | `3` (1-3), `5 GHz`, `WPA3` |
| `wifi.mac`, `wifi.address`, `wifi.gateway`, `wifi.dns` | kablolu ağdaki gibi |
| `wifi.network` | Her ağ için bir satır: ağ, ad, sinyal (0-3, 0 kapsama dışında), güvenlik, kayıtlı mı, kendiliğinden bağlansın mı, IP ayarı |

Şifreler hiçbir cevapta yer almaz.

**Yetki:** Ayarı değiştirme yetkisi `netdev` grubundadır, `ankaros` kullanıcısı bu gruptadır
(`external/board/qemu/users.txt`). Karar 0011'de "etkin oturumun kullanıcısı" yazıyor. Tek
kullanıcılı geliştirme imajında ikisi aynı sonucu verir. Grup ile denetlemek, ağ servisinin oturum
yöneticisine sormasını gerektirmez.

Seri konsolda denemek için:

```bash
ankarosctl network status
ankarosctl network set static 10.0.2.50/24 10.0.2.2 1.1.1.1
ankarosctl network set dhcp
ankarosctl network wifi                  # çevredeki ağlar
ankarosctl network wifi connect "Ev-5G"  # şifreyi sorar
ankarosctl network wifi forget "Ev-5G"
```

## Arayüz

- **Alt çubuktaki ağ simgesi:**
  - Kablo takılı ve adres varsa tam renkli, değilse soluk.
  - Kablo bağlı değilse ve Wi-Fi kartı varsa Wi-Fi simgesi görünür, eksik dalgaları sinyal gücünü gösterir.
  - Üzerine gelince durum balonda görünür ("Kablolu · 10.0.2.15", "Kablo takılı değil").
- **Hızlı ayarlar:** Wi-Fi kartı varsa ağ kutucuğu panelin içinde ağ listesini açar, şifre de orada sorulur. Kart yoksa
  Ayarlar › Ağ açılır.
- **Ayarlar › Ağ** (`NetworkSettings.qml`):
  - Wi-Fi kartı varsa Wi-Fi anahtarı, ağ listesi ve kablolu bağlantı görünür. Listenin kendisi `Ankaros.UI`'daki
    `WifiList`'tir, hızlı ayarlar da onu kullanır. Liste açıkken 10 saniyede bir taranır.
  - Ağın ya da kablolu bağlantının okuna tıklanınca ayrıntıları açılır (`ConnectionDetails.qml`). Wi-Fi ağında ayrıca
    "Ağı unut" ve "Kendiliğinden bağlan" vardır.
  - Kart yoksa sayfa doğrudan kablolu bağlantının ayrıntılarıdır:
  - Bağlantı kartında durum, IP, ağ geçidi, DNS ve MAC görünür.
  - Yöntem Otomatik (DHCP) ya da Elle seçilir.
  - Elle'ye geçince alanlar o anki değerlerle dolar.
  - Uygula ve Vazgeç yalnızca bir şey değiştiğinde görünür. Hata ekranda gösterilir ("Adres 192.168.1.50/24 biçiminde olmalı").

![Ayarlar › Ağ, sanal Wi-Fi kartıyla (QEMU)](gorseller/vm-ayarlar-wifi.png)

Kart yokken, statik adres uygulandıktan sonra:

![Ayarlar › Ağ, Wi-Fi kartı yokken statik adres uygulandıktan sonra (QEMU)](gorseller/vm-ayarlar-ag.png)

Kabuk ağa `Desktop.network` nesnesi üzerinden ulaşır. ankaros'ta bu nesne compositor'daki C++ `Network`
sınıfıdır (Ankaros.System, `shell/qml/Ankaros/System/network.cpp`) ve `watch` ile abone olur. Bağlantı koparsa
eski değerleri siler (arayüz "bağlı" göstermez) ve yeniden bağlanır. Mac önizlemesinde aynı modülün sahte
`Network.qml`'i kullanılır (`ankaros-settings --page network`).

## Geliştirme

Ayar dosyaları, adres doğrulama, `/proc/net/route`, `resolv.conf` ve `wpa_supplicant` cevapları birim testleriyle denenir
(`system/tests/network_test.cpp`). QEMU'da sanal ağ kablosu `qemu-test.py`'nin `link off` / `link on`
eylemiyle çıkarılıp takılabilir.

**Wi-Fi'yi kartsız denemek:** Çekirdeğin sanal Wi-Fi kartı imajdadır ama kendiliğinden yüklenmez. İki sanal karttan biri
`hostapd` ile erişim noktası olur, servis ötekini kullanır. `hostapd` imajda yoktur, Buildroot'la ayrıca derlenir
(`./scripts/build.sh hostapd-build`) ve denenecek imaja kopyalanır.

```bash
modprobe mac80211_hwsim radios=2
hostapd -B hostapd.conf   # interface=wlan1
```

Gerçek kartlar ve firmware'leri henüz hiçbir bilgisayarda denenmedi.
