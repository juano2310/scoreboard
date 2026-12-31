"""Turns the Arduino build of the firmware into the files a release holds.

    python3 tools/pack_firmware.py <version> <build folder> <output folder>

Writes
  scoreboard-app.bin    the firmware alone, which the app installs over Bluetooth
  scoreboard-full.bin   everything, to flash over USB at address 0
  manifest.json         what the web site's installer (ESP Web Tools) and the app read, with sizes and checksums
  SHA256SUMS.txt
and stops if the build is not the version it is asked to pack.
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


def pack(version, build, out):
    app = (build / "scoreboard.ino.bin").read_bytes()
    full = (build / "scoreboard.ino.merged.bin").read_bytes()
    if f"SCOREBOARD-FW={version};".encode() not in app:
        sys.exit(f"this build does not say it is version {version}")
    if f"SCOREBOARD-BOARD={BOARD};".encode() not in app:
        sys.exit(f"this build is not for the {BOARD} board")
    if full[APP_AT:APP_AT + len(app)] != app:
        sys.exit("the full image does not hold this firmware")
    out.mkdir(parents=True, exist_ok=True)
    (out / "scoreboard-app.bin").write_bytes(app)
    (out / "scoreboard-full.bin").write_bytes(full[:APP_AT + len(app)])      # without the empty rest of the flash
    manifest = {
        "name": "Scoreboard",
        "version": version,
        "board": BOARD,
        "new_install_prompt_erase": True,
        "builds": [{"chipFamily": "ESP32-S3", "parts": [{"path": "scoreboard-full.bin", "offset": 0}]}],
        "files": {"app": entry(out / "scoreboard-app.bin"), "full": entry(out / "scoreboard-full.bin")},
    }
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    names = sorted(p for p in out.iterdir() if p.name != "SHA256SUMS.txt")
    (out / "SHA256SUMS.txt").write_text("".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in names))
    print("Scoreboard", version, len(app), "bytes")


if len(sys.argv) == 4:
    pack(sys.argv[1], pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3]))
else:
    sys.exit(__doc__)
