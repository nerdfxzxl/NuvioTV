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

# Original Dynamic menu icons, same provenance check as fonts.
icons = {
    "menu_home.png": "abb4ed88a18ebee201dfc2f2c37aeb47b99418ad",
    "portal.png": "6e8730551d2a431e9d9574da9dd01e3b827584d2",
    "menu_library.png": "9d8d097db1ba9f439e1a6b284b1829e865a8db82",
    "menu_agenda.png": "b3a91a3eab6d703df6238f34dbe47cbd265799e9",
    "menu_settings.png": "800779424ed30db480fb917630f6798fcdf586fa",
    "menu_search.png": "a1a324331f2dfbfd864bb682d0445a44cbf81858",
    "menu_guide.png": "2e97a2c7e277f19104ec8be2fefb4df23bf9c095",
    "menu_profile.png": "a441d6bcd00f9d777adf40c930b4a8c3ddf64bb2",
    "pl_chevron-left.png": "598fd4db21e021d3035cbe00484562896d9bea15",
    "pl_chevron-right.png": "5b41353a795a966f8e5cbd42e5ba20b1b5fca967",
    "aj_info.png": "d91648e473fde3e03ab89207d830adcf2daada47",
    "aj_rows-3.png": "4b9edf7df92529802392be48140baeff2742e910",
    "aj_eye.png": "5cb8354be8a31d5337badb6a694cccf7a7461ce0",
    "aj_eye-off.png": "b038b9a994c150f225e94a3a6433984d079f6fcb",
    "aj_ellipsis.png": "d92df7f15abd4422b66856530b533b88e2bace9e",
    "aj_play.png": "b7d6956b27001a240a39cd352059073f44327d78",
    "pl_list.png": "64c83784a91abb4a4f1f721d37965a2467f78e54",
    "pl_rotate-ccw.png": "a1849f849b5e7461b5656753cde43a5f08511799",
    "aj_minus.png": "2a94114a13959529abb19fd96350a5aa1f18a354",
    "aj_plus.png": "a99b2cbac6dc34ac724ef772407e68a5743e6e5d",
    "aj_rotate-ccw-clock.png": "3ad5817c3320e305ad2bf4cefca97e4552e34e95",
}
icon_dir = out.parent / "icons"
icon_dir.mkdir(parents=True, exist_ok=True)
for name, digest in icons.items():
    dst = icon_dir / name
    if dst.is_file() and blob(dst.read_bytes()) == digest:
        continue
    url = f"https://raw.githubusercontent.com/nerdfxzxl/nuvio-native-legacy/{PIN}/deploy/app/art/icones/{name}"
    for attempt in range(3):
        try:
            with urllib.request.urlopen(url, timeout=30) as response:
                data = response.read(2_000_000)
            if blob(data) != digest:
                raise ValueError(f"Legacy menu icon provenance mismatch: {name}")
            dst.write_bytes(data)
            break
        except Exception:
            if attempt == 2:
                raise
            time.sleep(2)
    print(f"verified {name} {digest}")
