"""Check optimized APK packaging without modifying playback libraries."""
import hashlib
import os
import pathlib
import shutil
import subprocess
import zipfile

out = pathlib.Path("dist")
out.mkdir(exist_ok=True)
sdk = pathlib.Path(os.environ.get("ANDROID_HOME") or os.environ["ANDROID_SDK_ROOT"])
tools = sorted((sdk / "build-tools").glob("*"), key=lambda p: tuple(int(n) for n in p.name.split(".") if n.isdigit()))
build_tools = next(p for p in reversed(tools) if (p / "apksigner").is_file() and (p / "aapt").is_file())
expected = {"arm64-v8a", "armeabi-v7a"}
seen = set()
for apk in pathlib.Path("app/build/outputs/apk/full/release").glob("*.apk"):
    with zipfile.ZipFile(apk) as z:
        assert z.testzip() is None, "Invalid APK zip"
        libs = [i for i in z.infolist() if i.filename.startswith("lib/") and i.filename.endswith(".so")]
        abis = {i.filename.split("/")[1] for i in libs}
        assert len(abis) == 1 and abis <= expected, f"Unexpected APK ABIs: {abis}"
        abi = next(iter(abis))
        assert abi not in seen, f"Duplicate ABI {abi}"
        seen.add(abi)
        badging = subprocess.check_output([str(build_tools / "aapt"), "dump", "badging", str(apk)], text=True)
        assert "package: name='com.nuvio.reborn'" in badging, "Incorrect independent package identity"
        subprocess.run([str(build_tools / "apksigner"), "verify", str(apk)], check=True)
        target = out / f"Reborn-{abi}.apk"
        shutil.copyfile(apk, target)
        print(f"{target.name}: {target.stat().st_size:,} bytes SHA256={hashlib.file_digest(target.open('rb'), 'sha256').hexdigest()}")
        print("Largest compressed native libraries (bytes):")
        for item in sorted(libs, key=lambda i: i.compress_size, reverse=True)[:12]:
            print(f"  {item.filename}: {item.compress_size:,}")
assert seen == expected, f"Missing ABI: {expected-seen}"
