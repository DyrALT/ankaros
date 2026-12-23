#pragma once

#include <string>
#include <vector>

namespace ankaros {

// wpa_supplicant'ın denetim soketi (Unix datagram). İki soket açılır: biri istek ve cevap, öteki
// (ATTACH) olaylar için. Böylece olaylar cevaplarla karışmaz.
class WpaControl
{
public:
    ~WpaControl() { close(); }

    // wpa_supplicant henüz hazır değilse false döner, sonra yeniden denenir
    bool open(const std::string &interface);
    void close();
    bool isOpen() const { return m_request >= 0; }
    int eventFd() const { return m_event; }

    // Cevap, sonundaki satır sonu olmadan. Cevap gelmezse boş.
    std::string request(const std::string &command);
    bool ok(const std::string &command) { return request(command) == "OK"; }
    // Bekleyen olaylar, öncelik öneki ("<3>") olmadan
    std::vector<std::string> events();

private:
    int m_request = -1;
    int m_event = -1;
};

} // namespace ankaros
