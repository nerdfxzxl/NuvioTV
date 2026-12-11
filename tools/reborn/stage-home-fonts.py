#!/usr/bin/env python3
"""Copy original licensed Legacy fonts from the exact accepted source revision.
No runtime font downloads or alternative font families."""
import hashlib
import pathlib
import urllib.request
import time

PIN = "955764652ad71b3ffb4ffe5d6aed4b340ec6070e"
BASE = f"https://raw.githubusercontent.com/nerdfxzxl/nuvio-native-legacy/{PIN}/deploy/app/fonts/"
FILES = {
    "InterDisplay-Regular.ttf": "956be38fd5faaad06400ed1dd6ea27906b2941b8",
    "InterDisplay-Medium.ttf": "394f88d265d41cfab22dc19b0b7f6764510dbca8",
    "InterDisplay-Bold.ttf": "b8f0d823a657f195ef3ef46578ead7a10ae2350e",
    "JetBrainsMonoNL-Regular.ttf": "70d2ec9e28d6e06e923629b78b8a12c12e841589",
    "JetBrainsMonoNL-SemiBold.ttf": "ce60a88c205c3c06ee530f2e21153d3be1fa137b",
    "Montserrat-ExtraLight-Relogio.ttf": "87097e7e81eab222d364211bb52fb35d02909f6b",
    "LICENSE.txt": "9b2ca37b3ffc77391d8b2ebef4a974ef32bf46ea",
    "JetBrainsMono-OFL.txt": "8bee4148c1d54dbf5dae6d6c117fc80414266abb",
    "Montserrat-OFL.txt": "fe576a2ee1f96353b05d030c0b7620d525cc53a8",
}
def blob(data):
    return hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()

root = pathlib.Path(__file__).resolve().parents[2]
out = root / "app/build/generated/reborn-home/assets/reborn-home/fonts"
out.mkdir(parents=True, exist_ok=True)
for name, digest in FILES.items():
    dst = out / name
    if dst.is_file() and blob(dst.read_bytes()) == digest:
        continue
    for attempt in range(3):
        try:
            with urllib.request.urlopen(BASE + name, timeout=30) as response:
                data = response.read(2_000_000)
            if blob(data) != digest:
                raise ValueError(f"Legacy font provenance mismatch: {name}")
            dst.write_bytes(data)
            break
        except Exception:
            if attempt == 2:
                raise
            time.sleep(2)
    print(f"verified {name} {digest}")
