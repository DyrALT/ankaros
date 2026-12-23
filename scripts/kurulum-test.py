#!/usr/bin/env python3
"""Kurulum diskini QEMU'da baştan sona dener (docs/kurulum.md):

    ./scripts/kurulum-test.py --out sonuc/

1. ankaros-kurulum.img USB bellek olarak, UEFI ile açılır. Bilgisayarda boş bir NVMe disk ve hiç GPU sürücüsü
   olmayan bir ekran (UEFI'nin ekranı) vardır. Menüden "dene" seçilir, masaüstü beklenir ve NVMe diske
   hiçbir şey yazılmadığı denetlenir.
2. Yeniden açılır, menüden "kur" seçilir, sorular klavyeden cevaplanır.
3. USB bellek çıkarılır, sistem NVMe diskten açılır, masaüstü beklenir.

Ekran görüntüleri ve seri konsol günlükleri --out klasörüne yazılır. Yalnızca bilgisayarın kendi
mimarisindeki imajla hızlıdır (HVF, KVM).
"""
import argparse
import importlib.util
import os
import platform
import shutil
import socket
import subprocess
import sys
import tempfile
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

    def __init__(self, args, name, disk, usb=None):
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
        self.process = subprocess.Popen([
            f"qemu-system-{args.arch}", *machine, "-accel", accel, "-cpu", "max" if accel == "tcg" else "host",
            "-smp", "4", "-m", "2G", "-display", "none",
            "-drive", f"if=pflash,format=raw,readonly=on,file={firmware(args.arch)}",
            "-device", "qemu-xhci", "-device", "usb-kbd", "-device", "usb-tablet", *drives,
            "-nic", "none",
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

    def command(self, text):
        """Seri konsolda root olarak çalıştırır, çıktısını döner."""
        self.console.sendall(f"{text}; echo BIT''TI\n".encode())
        return qt.capture(self.console, b"BITTI", 20, self.log).decode(errors="replace")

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


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--images", default=os.environ.get("IMAGES", qt.default_images()))
    parser.add_argument("--out", required=True, help="ekran görüntüleri ve günlükler")
    parser.add_argument("--timeout", type=float, default=120, help="her açılış için en çok bekleme (saniye)")
    args = parser.parse_args()
    args.arch = qt.machine_settings(args.images)["arch"]
    os.makedirs(args.out, exist_ok=True)
    usb = os.path.join(args.images, "ankaros-kurulum.img")
    disk = os.path.join(args.out, "nvme.qcow2")
    if os.path.exists(disk):
        os.remove(disk)
    subprocess.run(["qemu-img", "create", "-q", "-f", "qcow2", disk, "16G"], check=True)
    machine = None
    try:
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
        check("veri bölümü bağlı", "nvme0n1p3 on /var/lib/ankaros" in mounts)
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
