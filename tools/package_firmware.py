"""Package a built PlatformIO target with an SD demo and first-install instructions."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile

BOARDS = {
    "e32r35t": "LCDWIKI E32R35T (3.5-inch ST7796)",
    "e32r28t": "LCDWIKI E32R28T (2.8-inch ILI9341V)",
    "cyd28_usbc": "ESP32-2432S028R USB-C only (2.8-inch ILI9341)",
    "cyd28_dual": "ESP32-2432S028R dual USB (2.8-inch ST7789)",
}
root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("target", choices=BOARDS)
parser.add_argument("--output", type=Path, default=root / "downloads")
args = parser.parse_args()
target = args.target
build = root / ".pio/build" / target
packages = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio")) / "packages"
esptool = [sys.executable, str(packages / "tool-esptoolpy/esptool.py"), "--chip", "esp32"]
app = build / "firmware.bin"
parts = {
    0x1000: build / "bootloader.bin",
    0x8000: build / "partitions.bin",
    0xE000: packages / "framework-arduinoespressif32/tools/partitions/boot_app0.bin",
    0x10000: app,
}
args.output.mkdir(parents=True, exist_ok=True)
bundle = args.output / f"phrack-reader-{target}.zip"
with tempfile.TemporaryDirectory(dir=args.output) as tmp:
    full = Path(tmp) / f"{target}-full.bin"
    subprocess.run(esptool + ["image_info", str(app)], check=True)
    offsets = [item for address, path in parts.items() for item in (hex(address), str(path))]
    subprocess.run(esptool + ["merge_bin", "-o", str(full)] + offsets, check=True)
    merged = full.read_bytes()
    for address, path in parts.items():
        data = path.read_bytes()
        if not data or merged[address:address + len(data)] != data:
            raise ValueError(f"Image mismatch at {address:#x} for {path.name}")
    app_name = f"{target}-app.bin"
    files = {full.name: merged, app_name: app.read_bytes()}
    checksums = [f"{hashlib.sha256(data).hexdigest()}  {name}" for name, data in files.items()]
    files["SHA256SUMS.txt"] = ("\n".join(checksums) + "\n").encode()
    files["START-HERE.txt"] = (
        f"S8N Phrack Reader | {BOARDS[target]}\n\n"
        f"First install: select ESP32 in your serial flasher and write {full.name} at 0x0.\n"
        "This replaces existing firmware and saved reader settings.\n"
        f"Update an existing install of this reader: write {app_name} at 0x10000 with Erase All off.\n"
        "Copy the enclosed phrack folder to the root of a FAT32 microSD card.\n"
        "Insert the card, reset the board, and follow the touch calibration targets.\n"
        "Add your own issue folders under /phrack, with lowercase .txt files inside each.\n"
    ).encode()
    for path in sorted((root / "sdcard").rglob("*.txt")):
        files[path.relative_to(root / "sdcard").as_posix()] = path.read_bytes()
    archive = Path(tmp) / bundle.name
    with ZipFile(archive, "w", ZIP_DEFLATED) as output:
        for name, data in files.items():
            output.writestr(name, data)
    with ZipFile(archive) as output:
        if output.testzip() is not None:
            raise ValueError("ZIP verification failed")
    archive.replace(bundle)
print(bundle)
