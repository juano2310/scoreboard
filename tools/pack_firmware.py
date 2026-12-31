"""Turns the Arduino builds of the two firmwares into the files a release holds.

    python3 tools/pack_firmware.py <version> <scoreboard build> <zigbee build> <output folder>

Writes
  scoreboard-app.bin           the scoreboard's firmware alone, which the app installs over Bluetooth
  scoreboard-full.bin          everything for the scoreboard, to flash over USB at address 0
  scoreboard-zigbee-full.bin   the same for the Zigbee board, an ESP32-C6
  manifest.json                what the web site's installer (ESP Web Tools) and the app read, with sizes
                               and checksums. The installer picks the file by the chip it finds
  SHA256SUMS.txt
and stops if a build is not the version it is asked to pack.
"""
import hashlib
import json
import pathlib
import sys

APP_AT = 0x10000
BOARD = "64x32"      # firmware/scoreboard/board_id.h


def entry(path):
    data = path.read_bytes()
    return {"file": path.name, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()}


def read(build, sketch, *marks):
    """The firmware alone, and the whole image without the empty rest of the flash."""
    app = (build / f"{sketch}.ino.bin").read_bytes()
    full = (build / f"{sketch}.ino.merged.bin").read_bytes()
    for mark in marks:
        if mark.encode() not in app:
            sys.exit(f"the {sketch} build does not say {mark}")
    if full[APP_AT:APP_AT + len(app)] != app:
        sys.exit(f"the full {sketch} image does not hold this firmware")
    return app, full[:APP_AT + len(app)]


def pack(version, build, zigbee, out):
    app, full = read(build, "scoreboard", f"SCOREBOARD-FW={version};", f"SCOREBOARD-BOARD={BOARD};")
    _, zigbee_full = read(zigbee, "zigbee", f"SCOREBOARD-ZIGBEE-FW={version};")
    out.mkdir(parents=True, exist_ok=True)
    (out / "scoreboard-app.bin").write_bytes(app)
    (out / "scoreboard-full.bin").write_bytes(full)
    (out / "scoreboard-zigbee-full.bin").write_bytes(zigbee_full)
    manifest = {
        "name": "Scoreboard",
        "version": version,
        "board": BOARD,
        "new_install_prompt_erase": True,
        "builds": [
            {"chipFamily": "ESP32-S3", "parts": [{"path": "scoreboard-full.bin", "offset": 0}]},
            {"chipFamily": "ESP32-C6", "parts": [{"path": "scoreboard-zigbee-full.bin", "offset": 0}]},
        ],
        "files": {"app": entry(out / "scoreboard-app.bin"), "full": entry(out / "scoreboard-full.bin"),
                  "zigbee": entry(out / "scoreboard-zigbee-full.bin")},
    }
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    names = sorted(p for p in out.iterdir() if p.name != "SHA256SUMS.txt")
    (out / "SHA256SUMS.txt").write_text("".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in names))
    print("Scoreboard", version, len(app), "bytes, Zigbee board", len(zigbee_full) - APP_AT, "bytes")


if len(sys.argv) == 5:
    pack(sys.argv[1], *map(pathlib.Path, sys.argv[2:]))
else:
    sys.exit(__doc__)
