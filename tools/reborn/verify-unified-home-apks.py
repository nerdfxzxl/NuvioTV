"""Gate Home candidate packaging against the physically accepted beta.5 bridge sizes."""
import os
import pathlib
import shutil
import subprocess
import zipfile
import hashlib

expected = {"armeabi-v7a": 1256264, "arm64-v8a": 1753528,
            "x86": 1801912, "x86_64": 1802160}
sdk = pathlib.Path(os.environ["ANDROID_HOME"])
tools = sorted((sdk / "build-tools").iterdir(), reverse=True)
build_tools = next(p for p in tools if (p / "apksigner").is_file() and (p / "aapt").is_file())
out = pathlib.Path("dist")
out.mkdir(exist_ok=True)
seen = set()
certs = set()
for apk in pathlib.Path("app/build/outputs/apk/full/release").glob("*.apk"):
    with zipfile.ZipFile(apk) as z:
        abis = {n.split("/")[1] for n in z.namelist() if n.startswith("lib/") and n.endswith(".so")}
        if abis == set(expected):
            variant = "universal"
        elif len(abis) == 1 and abis <= set(expected):
            variant = next(iter(abis))
        else:
            raise SystemExit("Unexpected native ABI combination: " + str(abis))
        for abi in sorted(abis):
            n = "lib/" + abi + "/libdovi_bridge.so"
            if z.getinfo(n).file_size != expected[abi]:
                raise SystemExit("Native bridge size differs from accepted baseline: " + n)
            print(variant, n, z.getinfo(n).file_size, hashlib.sha256(z.read(n)).hexdigest())
    badging = subprocess.check_output([str(build_tools / "aapt"), "dump", "badging", str(apk)], text=True)
    if "package: name='com.nuvio.tv'" not in badging:
        raise SystemExit("Unexpected package identity")
    verify = subprocess.check_output([str(build_tools / "apksigner"), "verify", "--print-certs", str(apk)], text=True)
    digest = next((l.split(": ", 1)[1] for l in verify.splitlines() if "certificate SHA-256 digest:" in l), None)
    if not digest:
        raise SystemExit("Missing signer certificate digest")
    certs.add(digest)
    if variant in seen:
        raise SystemExit("Duplicate APK variant")
    seen.add(variant)
    if variant in {"universal", "armeabi-v7a", "arm64-v8a"}:
        target = out / ("Reborn-home-" + variant + ".apk")
        shutil.copyfile(apk, target)
        print(target.name, target.stat().st_size)
if not {"universal", "armeabi-v7a", "arm64-v8a"} <= seen or len(certs) != 1:
    raise SystemExit("Missing candidate variant or inconsistent signing certificates")
print("Candidate APK signatures and native bridge sizes verified; physical playback not tested.")
