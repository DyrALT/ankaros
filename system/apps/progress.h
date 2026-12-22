#pragma once

// Kurulum sırasında çalışan programların çıktısından yüzde okunması (docs/katmanlar.md). Dosya ve
// süreç işlemi içermez.
#include <optional>
#include <string>
#include <string_view>

namespace ankaros {

// curl'ün --progress-bar satırı: "######      45.2%"
std::optional<int> curlPercent(std::string_view line);

// apt'nin APT::Status-Fd satırları: "dlstatus:1:12.5:..." ve "pmstatus:paket:45.0:..."
std::optional<int> aptPercent(std::string_view line);

// Paket dosyasının kısa adı: "/ev/code_1.2_arm64.deb" -> "code"
std::string shortPackageName(std::string_view path);

} // namespace ankaros
