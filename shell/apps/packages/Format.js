.pragma library

// KiB -> "412 MB", "1,3 GB". Bilinmiyorsa boş.
function size(kib) {
    if (!(kib > 0))
        return "";
    const mib = kib / 1024;
    if (mib >= 1024)
        return (mib / 1024).toFixed(1).replace(".", ",") + " GB";
    return mib >= 1 ? Math.round(mib) + " MB" : "1 MB'den az";
}

// Boş olmayan parçalar "·" ile
function join(parts) {
    return parts.filter(part => part && part.length > 0).join(" · ");
}

// Servisin hata mesajının sonundaki "(ayrıntı: dosya)" bölümü satırda gösterilmez
function shortError(message) {
    return (message ?? "").replace(/ \(ayrıntı: .*\)$/, "");
}

// Debian ve Fedora sürümünün okunur kısmı: "2:1.151.1-1797642995" -> "1.151.1"
function version(text) {
    return (text ?? "").replace(/^\d+:/, "").replace(/-[^-]*$/, "");
}

// Kaçıncı aşamada: "2/4". Aşamalar henüz belli değilse boş.
function step(job) {
    return job.total > 0 ? job.step + "/" + job.total : "";
}

// Katmanın kurulunca kapladığı yer (MB), onay penceresinde gösterilir
const layerSizes = { debian: 450, fedora: 750, windows: 3100 };

function layerSize(id) {
    return size((layerSizes[id] ?? 0) * 1024);
}

// Katmanın kurduğu dosya türü
function layerFiles(id) {
    const files = { fedora: ".rpm paketleri", windows: ".exe ve .msi" };
    return files[id] ?? ".deb ve AppImage";
}
