#pragma once

namespace ankaros {

// Değişen ayarların (şifre, otomatik giriş, ağlar) veri diskindeki yedeğini yeniler, güncellemede
// silinmesinler (karar 0028). Bitene kadar bekler. Başarısız olursa günlüğe yazılır, sonraki
// açılışta yeniden denenir.
void backupSettings();

} // namespace ankaros
