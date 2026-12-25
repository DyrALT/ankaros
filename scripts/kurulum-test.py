#!/usr/bin/env python3
"""Kurulum diskini QEMU'da baştan sona dener (docs/kurulum.md):

    ./scripts/kurulum-test.py --out sonuc/

1. ankaros-kurulum.img USB bellek olarak, UEFI ile açılır. Bilgisayarda boş bir NVMe disk ve hiç GPU sürücüsü
   olmayan bir ekran (UEFI'nin ekranı) vardır. Menüden "dene" seçilir, masaüstü beklenir ve NVMe diske
   hiçbir şey yazılmadığı denetlenir.
2. Yeniden açılır, menüden "kur" seçilir, sorular klavyeden cevaplanır.
3. USB bellek çıkarılır, sistem NVMe diskten açılır, masaüstü beklenir.

--guncelleme ile kurulu sistemin güncellenmesi de denenir (docs/guncelleme.md). Aynı imajdan sürümü değiştirilmiş
üç paket hazırlanır, o an oluşturulan bir anahtarla imzalanır:

4. Masaüstüne ulaşan sürüm öteki sistem bölümünden açılır ve kalıcı olur, şifre korunur.
5. "geri-don" ile önceki sürüm açılır, sonra yeniden yenisine geçilir.
6. Çekirdeği olmayan, init'i olmayan ve compositor'ı olmayan sürümlerin her birinde çalışan sürüme dönülür.
7. İmaj yazılırken elektrik kesilir: çalışan sürüm yine açılır, yarım kalan bölüm seçilemez.
8. ankaros-updates sahte bir yayından yeni sürümü bulur, indirir (durdurulup sürdürülür), kurar ve bildirir.

Ekran görüntüleri ve seri konsol günlükleri --out klasörüne yazılır. Yalnızca bilgisayarın kendi
mimarisindeki imajla hızlıdır (HVF, KVM).
"""
import argparse
import http.server
import importlib.util
import os
import platform
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("qemu_test", os.path.join(HERE, "qemu-test.py"))
qt = importlib.util.module_from_spec(spec)
spec.loader.exec_module(qt)

FIRMWARE_DIRS = ["/opt/homebrew/share/qemu", "/usr/local/share/qemu", "/usr/share/qemu"]
FIRMWARE = {"aarch64": "edk2-aarch64-code.fd", "x86_64": "edk2-x86_64-code.fd"}


def firmware(arch):
    for folder in FIRMWARE_DIRS:
        path = os.path.join(folder, FIRMWARE[arch])
        if os.path.exists(path):
            return path
    raise SystemExit(f"UEFI bulunamadı: {FIRMWARE[arch]}")


PASSWORD = "kurulum7"  # kurulumda seçilen şifre


class Machine:
    """UEFI'li bir bilgisayar: NVMe disk, USB klavye ve isteğe bağlı USB bellek. virtio aygıtı yoktur."""

    def __init__(self, args, name, disk, usb=None, packages=None, network=False):
        self.work = tempfile.mkdtemp(prefix="ankaros-kurulum-")
        self.serial = os.path.join(self.work, "serial.sock")
        self.qmp = os.path.join(self.work, "qmp.sock")
        self.name = os.path.join(args.out, name)
        host = {"arm64": "aarch64"}.get(platform.machine(), platform.machine())
        accel = "tcg"
        if args.arch == host:
            accel = "hvf" if platform.system() == "Darwin" else "kvm" if os.access("/dev/kvm", os.W_OK) else "tcg"
        machine = ["-M", "virt", "-device", "ramfb"] if args.arch == "aarch64" else ["-M", "q35", "-vga", "std"]
        drives = ["-drive", f"file={disk},if=none,id=nvme,format=qcow2", "-device", "nvme,drive=nvme,serial=1"]
        if usb:
            # -snapshot yerine: USB bellekteki değişiklikler atılır, NVMe'dekiler kalır
            drives += ["-drive", f"file={usb},if=none,id=usb,format=raw,snapshot=on,file.locking=off",
                       "-device", "usb-storage,drive=usb,bootindex=0"]
        if packages:
            drives += ["-drive", f"file={packages},if=none,id=paket,format=raw,readonly=on,file.locking=off",
                       "-device", "usb-storage,drive=paket"]
        self.process = subprocess.Popen([
            f"qemu-system-{args.arch}", *machine, "-accel", accel, "-cpu", "max" if accel == "tcg" else "host",
            "-smp", "4", "-m", "2G", "-display", "none",
            "-drive", f"if=pflash,format=raw,readonly=on,file={firmware(args.arch)}",
            "-device", "qemu-xhci", "-device", "usb-kbd", "-device", "usb-tablet", *drives,
            "-nic", "user,model=virtio-net-pci" if network else "none",
            "-serial", f"unix:{self.serial},server=on,wait=off", "-qmp", f"unix:{self.qmp},server=on,wait=off",
        ])
        for _ in range(100):
            if os.path.exists(self.serial) and os.path.exists(self.qmp):
                break
            time.sleep(0.1)
        self.console = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.console.connect(self.serial)
        self.log = open(self.name + ".log", "wb")

    def shot(self, suffix=""):
        return qt.save_screenshot(self.qmp, f"{self.name}{suffix}.png")

    def wait(self, text, seconds):
        return qt.wait_for(self.console, text.encode(), seconds, self.log)

    def pause(self, seconds):
        """Beklerken seri konsol okunur: okunmazsa tampon dolar, QEMU yazarken durur."""
        self.wait("\0", seconds)

    def desktop(self, seconds):
        deadline = time.time() + seconds
        while time.time() < deadline:
            self.pause(4)
            if qt.looks_like_desktop(*self.shot()):
                return True
        return False

    def command(self, text, seconds=20):
        """Seri konsolda root olarak çalıştırır, çıktısını döner."""
        self.console.sendall(f"{text}; echo BIT''TI\n".encode())
        return qt.capture(self.console, b"BITTI", seconds, self.log).decode(errors="replace")

    def stop(self):
        self.process.kill()
        self.process.wait()
        self.log.close()
        shutil.rmtree(self.work, ignore_errors=True)


def check(name, ok):
    print(("tamam  " if ok else "HATA   ") + name, flush=True)
    if not ok:
        raise RuntimeError(name)


def allocated(disk):
    return os.stat(disk).st_blocks


# Denenecek sürümler: adı, bozukluğu (imajdan silinen dosya) ve beklenen sonuç
BROKEN = [("9.1.0", "cekirdek", "/boot/@"), ("9.2.0", "init", "/usr/sbin/ankaros-init"),
          ("9.3.0", "masaustu", "/usr/bin/ankaros-compositor")]


def e2fs(*command):
    """e2fsprogs komutları. macOS'ta yok, derleme makinesinde (OrbStack) çalıştırılır."""
    prefix = ["orb", "-m", "ankaros-build"] if platform.system() == "Darwin" else []
    subprocess.run([*prefix, f"/usr/sbin/{command[0]}", *command[1:]], check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)


def make_packages(args):
    """İmajın sürümü ve bozukluğu değişik kopyalarından imzalı paketler, hepsi bir ext4 imajında."""
    args.out = os.path.abspath(args.out)
    folder = os.path.join(args.out, "paketler")
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    script = os.path.join(HERE, "guncelleme-paketi.sh")
    key = os.path.join(args.out, "deneme-anahtari")
    for path in (key, key + ".pub.pem"):
        if os.path.exists(path):
            os.remove(path)
    subprocess.run([script, "--anahtar-olustur", key], check=True, stdout=subprocess.DEVNULL)
    shutil.copy(key + ".pub.pem", folder)
    kernel = "bzImage" if args.arch == "x86_64" else "Image"
    for version, _, broken in [("9.0.0", "", "")] + BROKEN + [("9.4.0", "", "")]:
        with tempfile.TemporaryDirectory(dir=args.out) as work:
            image = os.path.join(work, "rootfs.ext4")
            shutil.copyfile(os.path.join(args.images, "rootfs.ext4"), image)
            release = os.path.join(work, "os-release")
            with open(release, "w") as file:
                file.write(f'NAME="ankaros"\nID=ankaros\nPRETTY_NAME="ankaros {version}"\nVERSION_ID={version}\n')
            # Masaüstünün beklenme süresi kısaltılır (gerçekte 5 dakika)
            service = os.path.join(work, "guncelleme.service")
            with open(os.path.join(HERE, "../system/services/guncelleme.service")) as source, open(service, "w") as file:
                file.write(source.read() + "environment = ANKAROS_ACILIS_SURESI=60\n")
            target = "/etc/ankaros/services/guncelleme.service"
            commands = (f"rm /usr/lib/os-release\nwrite {release} /usr/lib/os-release\n"
                        f"rm {target}\nwrite {service} {target}\n")
            if broken:
                commands += f"rm {broken.replace('@', kernel)}\n"
            script_file = os.path.join(work, "komutlar")
            with open(script_file, "w") as file:
                file.write(commands)
            e2fs("debugfs", "-w", "-f", script_file, image)
            env = dict(os.environ, IMAGES=work, SURUM=version, MIMARI=args.arch, SIKISTIRMA="1")
            subprocess.run([script, os.path.join(folder, version), "--anahtar", key], check=True, env=env,
                           stdout=subprocess.DEVNULL)
    disk = os.path.join(args.out, "paketler.img")
    if os.path.exists(disk):
        os.remove(disk)
    e2fs("mke2fs", "-q", "-t", "ext4", "-d", folder, disk, "2G")
    return disk


def update_tests(args, disk):
    packages = make_packages(args)

    def boot(name, network=False):
        machine = Machine(args, name, disk, packages=packages, network=network)
        check(f"{name}: açıldı", machine.wait("login:", args.timeout))
        login(machine)
        return machine

    def login(machine):
        check("şifre korunmuş", qt.login_as_root(machine.console, machine.log, PASSWORD))

    def status(machine):
        """durum satırları, yeni açılan sürümün denetimi bitince"""
        for _ in range(40):
            text = machine.command("ankarosctl status | grep guncelleme; ankaros-guncelle durum")
            if "destek=evet" in text and "çalışıyor" not in text and "başlatılıyor" not in text:
                return text
            machine.pause(3)
        return text

    def prepare(machine):
        # Anahtar her sistem bölümüne ayrıca konur, gerçekte imajın içindedir
        machine.command("mkdir -p /tmp/p /usr/share/ankaros/guncelleme-anahtarlari; mount -o ro /dev/sda /tmp/p; "
                        "cp /tmp/p/*.pub.pem /usr/share/ankaros/guncelleme-anahtarlari/")

    def install(machine, version):
        prepare(machine)
        text = machine.command(f"ankaros-guncelle kur /tmp/p/{version}/ankaros-{args.arch}.guncelleme", 180)
        check(f"{version} yazıldı", "yeniden başlatınca açılacak" in text)
        machine.command("umount /tmp/p")

    def restart(machine):
        """Aynı makinede yeniden başlatır: önyükleyicinin yazdıkları da gerçek olsun"""
        machine.console.sendall(b"ankarosctl reboot\n")
        check("yeniden başladı", machine.wait("login:", args.timeout))
        login(machine)

    machine = boot("4-guncelle")
    install(machine, "9.0.0")
    restart(machine)
    text = status(machine)
    check("9.0.0 ikinci bölümden açıldı", "surum=9.0.0" in text and "yuva=b" in text)
    check("9.0.0 kalıcı oldu", "yuva=b" in machine.command("mkdir -p /tmp/e; mount /dev/nvme0n1p1 /tmp/e; "
                                                           "head -n 5 /tmp/e/EFI/BOOT/grubenv; umount /tmp/e"))
    check("güncelleme sonrası giriş ekranı", machine.desktop(args.timeout) or
          "greeter" in machine.command("ankarosctl session status"))
    machine.shot("-sonra")
    machine.command("ankaros-guncelle geri-don")
    restart(machine)
    text = status(machine)
    check("önceki sürüme dönüldü", "yuva=a" in text and "surum=9.0.0" not in text and "oteki=9.0.0" in text)
    machine.command("ankaros-guncelle geri-don")
    restart(machine)
    check("yeniden 9.0.0", "surum=9.0.0" in status(machine))
    for version, what, _ in BROKEN:
        install(machine, version)
        machine.console.sendall(b"ankarosctl reboot\n")
        # Bozuk sürüm seri konsola giriş istemi getirebilir (compositor yoksa): eski sürüme dönülmesi beklenir
        deadline = time.time() + args.timeout + 90
        text = ""
        while time.time() < deadline and f"acilamadi={version}" not in text:
            if machine.wait("login:", max(1, deadline - time.time())) and \
                    qt.login_as_root(machine.console, machine.log, PASSWORD):
                text = machine.command("ankaros-guncelle durum")
        check(f"{what} bozuk: 9.0.0'a dönüldü", "surum=9.0.0" in text and f"acilamadi={version}" in text)

    prepare(machine)
    machine.console.sendall(f"ankaros-guncelle kur /tmp/p/9.1.0/ankaros-{args.arch}.guncelleme\n".encode())
    check("yazma başladı", machine.wait("bölümüne yazılıyor", 60))
    machine.pause(0.5)
    machine.stop()
    machine = boot("5-elektrik", network=True)
    text = status(machine)
    check("elektrik kesilince 9.0.0 açıldı", "surum=9.0.0" in text and "oteki=\r\n" in text)
    check("yarım bölüme dönülemez", "açılabilecek bir sürüm yok" in machine.command("ankaros-guncelle geri-don"))
    download_tests(args, machine, prepare, restart, status)
    return machine


class ReleaseHandler(http.server.BaseHTTPRequestHandler):
    """GitHub yayını yerine: 9.4.0'ın dosyaları, yarım indirme sürdürülebilir, hız sınırlı"""
    folder = ""
    ranges = []

    def do_GET(self):
        path = os.path.join(self.folder, os.path.basename(self.path))
        if not os.path.exists(path):
            self.send_error(404)
            return
        start = int((self.headers.get("Range") or "bytes=0-").split("=")[1].rstrip("-"))
        self.ranges.append(start)
        self.send_response(206 if start else 200)
        size = os.path.getsize(path)
        self.send_header("Content-Length", str(size - start))
        if start:
            self.send_header("Content-Range", f"bytes {start}-{size - 1}/{size}")
        self.end_headers()
        with open(path, "rb") as file:
            file.seek(start)
            try:
                while chunk := file.read(1 << 20):
                    self.wfile.write(chunk)
                    time.sleep(0.03)
            except OSError:
                pass  # indirme durduruldu

    def log_message(self, *_):
        pass


def download_tests(args, machine, prepare, restart, status):
    """ankaros-updates: denetleme, durdurma, sürdürme, kurma ve bildirim"""
    ReleaseHandler.folder = os.path.join(args.out, "paketler", "9.4.0")
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), ReleaseHandler)
    threading.Thread(target=server.serve_forever, daemon=True).start()

    def fields():
        match = re.search(r"^update\t.*$", machine.command("ankarosctl updates status").replace("\r", ""), re.M)
        return match.group(0).split("\t") if match else [""] * 11

    def wait_state(state, seconds):
        deadline = time.time() + seconds
        while time.time() < deadline:
            now = fields()
            if now[1] == state:
                return True
            machine.pause(1)
        print("      son durum:", now)
        return False

    prepare(machine)
    machine.command("umount /tmp/p; ankarosctl updates automatic no; "
                    f"echo http://10.0.2.2:{server.server_port} > /etc/ankaros/guncelleme-adresi")
    machine.command("ankarosctl updates check")
    check("yeni sürüm bulundu", wait_state("available", 30) and fields()[3] == "9.4.0")
    machine.command("ankarosctl updates download")
    machine.pause(2)
    check("iniyor", fields()[1] == "downloading")
    machine.command("ankarosctl updates cancel")
    check("indirme durdu", wait_state("available", 10))
    machine.command("ankarosctl updates download")
    check("indirme sürdü, kuruldu", wait_state("ready", 180) and ReleaseHandler.ranges[-1] > 0)
    check("inen dosya silindi", "img.zst" not in machine.command("ls /var/lib/ankaros/guncelleme"))
    restart(machine)
    check("9.4.0 açıldı", "surum=9.4.0" in status(machine))
    check("güncellendi bildirimi", wait_state("current", 30) and fields()[9] == "9.4.0")
    machine.command("ankarosctl updates acknowledge; ankarosctl restart ankaros-updates; sleep 3")
    check("bildirim bir kez", fields()[9] == "" and fields()[2] == "9.4.0")
    machine.command("ankarosctl updates back")
    check("önceki sürüm seçildi", wait_state("ready", 30) and fields()[3] == "9.0.0")
    server.shutdown()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--images", default=os.environ.get("IMAGES", qt.default_images()))
    parser.add_argument("--out", required=True, help="ekran görüntüleri ve günlükler")
    parser.add_argument("--guncelleme", action="store_true", help="kurulu sistemi güncellemeyi de dene")
    parser.add_argument("--kurulu", metavar="DİSK", help="1-3. adımlar yerine kurulmuş bir diskin kopyasıyla başla "
                        "(--out klasöründeki kurulu.qcow2), yalnızca güncellemeyi dene")
    parser.add_argument("--timeout", type=float, default=120, help="her açılış için en çok bekleme (saniye)")
    args = parser.parse_args()
    args.arch = qt.machine_settings(args.images)["arch"]
    os.makedirs(args.out, exist_ok=True)
    usb = os.path.join(args.images, "ankaros-kurulum.img")
    disk = os.path.join(args.out, "nvme.qcow2")
    if os.path.exists(disk):
        os.remove(disk)
    if args.kurulu:
        shutil.copyfile(args.kurulu, disk)
    else:
        subprocess.run(["qemu-img", "create", "-q", "-f", "qcow2", disk, "16G"], check=True)
    machine = None
    try:
        if args.kurulu:
            machine = update_tests(args, disk)
            print("Güncelleme testi geçti")
            return 0
        empty = allocated(disk)
        machine = Machine(args, "1-dene", disk, usb)
        check("kurulum menüsü", machine.wait("ankaros'u dene", args.timeout))
        machine.shot("-menu")
        qt.send_key(machine.qmp, "ret")
        check("denenen sistemde masaüstü", machine.desktop(args.timeout))
        machine.stop()
        check("deneme diske yazmadı", allocated(disk) == empty)

        machine = Machine(args, "2-kur", disk, usb)
        check("kurulum menüsü", machine.wait("ankaros'u dene", args.timeout))
        qt.send_key(machine.qmp, "down")
        qt.send_key(machine.qmp, "ret")
        machine.pause(15)
        machine.shot("-sorular")
        for text in ("nvme0n1", PASSWORD, PASSWORD, "shift-s shift-i shift-l"):
            # Türkçe Q'da "ı" fiziksel "i", noktalı "i" fiziksel "'" tuşudur
            for key in text.split() if " " in text else text:
                qt.send_key(machine.qmp, key)
            qt.send_key(machine.qmp, "ret")
            machine.pause(2)
        machine.shot("-onay")
        deadline = time.time() + args.timeout
        size = -1
        while time.time() < deadline and (allocated(disk) != size or size == empty):
            size = allocated(disk)
            machine.pause(8)
        machine.shot("-bitti")
        qt.send_key(machine.qmp, "ret")
        machine.pause(3)
        machine.stop()
        check("diske yazıldı", allocated(disk) > empty)

        machine = Machine(args, "3-kurulu", disk)
        check("kurulu sistem açıldı", machine.wait("login:", args.timeout))
        check("seçilen şifreyle giriş ve sudo", qt.login_as_root(machine.console, machine.log, PASSWORD))
        check("açılışta giriş ekranı", "greeter" in machine.command("sleep 8; ankarosctl session status"))
        machine.command(f"ankarosctl session login ankaros {PASSWORD}")
        check("kurulu sistemde masaüstü", machine.desktop(args.timeout))
        mounts = machine.command("mount | grep nvme")
        check("kök bölüm ikinci bölümde", "/dev/root on / " in mounts or "nvme0n1p2 on / " in machine.command("mount")
              or "259:2" in machine.command("mountpoint -d /"))
        check("veri bölümü bağlı", "nvme0n1p4 on /var/lib/ankaros" in mounts)
        if args.guncelleme:
            machine.command("ankarosctl poweroff", 5)
            machine.process.wait(60)
            machine.stop()
            shutil.copyfile(disk, os.path.join(args.out, "kurulu.qcow2"))
            machine = update_tests(args, disk)
    except RuntimeError:
        if machine and machine.process.poll() is None:
            machine.shot("-hata")
        return 1
    finally:
        if machine and machine.process.poll() is None:
            machine.stop()
    print("Kurulum testi geçti")
    return 0


if __name__ == "__main__":
    sys.exit(main())
