"""Gate Home candidate packaging against the physically accepted beta.5 bridge sizes."""
import os
import pathlib
import shutil
import subprocess
import zipfile
import hashlib
import re
import ssl

# Physically tested build #5, Actions job 149242556354.
bridge = {
    "armeabi-v7a": "331b702ae1fa97ed88c0d65de5e45e17e6100dc654b1cfd4ae8e8a752e72bc28",
    "arm64-v8a": "48ec7684517268999609965618ff332bb45588de45a1129aa4d51164d82f3363",
    "x86": "af410889fb4f244d3bad7604e90210d53e78616a2673d1a9f2793a492cf147a1",
    "x86_64": "dc307208448e5ec4b57da690fdaad152a22f51c2e4f20b2a5fac1e79e7e226e2"
}
expected = {"armeabi-v7a": 1256264, "arm64-v8a": 1753528,
            "x86": 1801912, "x86_64": 1802160}
sdk = pathlib.Path(os.environ["ANDROID_HOME"])
tools = sorted((sdk / "build-tools").iterdir(), reverse=True)
build_tools = next(p for p in tools if (p / "apksigner").is_file() and (p / "aapt").is_file())
out = pathlib.Path("dist")
out.mkdir(exist_ok=True)
seen = set()
certs = set()
key_cert = subprocess.check_output([
    "keytool", "-exportcert", "-keystore", os.environ["NUVIO_RELEASE_STORE_FILE"],
    "-alias", os.environ["NUVIO_RELEASE_KEY_ALIAS"], "-storepass:env", "NUVIO_RELEASE_STORE_PASSWORD"
])
expected_signer = hashlib.sha256(key_cert).hexdigest()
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
            if hashlib.sha256(z.read(n)).hexdigest() != bridge[abi]:
                raise SystemExit("Bridge hash mismatch: " + n)
            print(variant, n, z.getinfo(n).file_size, hashlib.sha256(z.read(n)).hexdigest())
    badging = subprocess.check_output([str(build_tools / "aapt"), "dump", "badging", str(apk)], text=True)
    if "package: name='com.nuvio.reborn'" not in badging:
        raise SystemExit("Unexpected package identity")
    if "application-label:'Nuvio Reborn'" not in badging:
        raise SystemExit("Missing Reborn label")
    # New apksigner versions may prefix digests with SDK ranges and colons.
    # Require a successful signature verification and the actual certificate.
    verify = subprocess.check_output([
        str(build_tools / "apksigner"), "verify", "--print-certs-pem", str(apk)
    ], text=True)
    pem = re.findall(r"-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----", verify, re.S)
    signers = {hashlib.sha256(ssl.PEM_cert_to_DER_cert(c)).hexdigest() for c in pem}
    if not signers:
        raise SystemExit("Missing verified signer certificate")
    if signers != {expected_signer}:
        raise SystemExit("APK signing certificate mismatch: " + variant)
    certs.update(signers)
    print(variant, "verified permanent signer", expected_signer, "APK SHA256", hashlib.sha256(apk.read_bytes()).hexdigest())
    if variant in seen:
        raise SystemExit("Duplicate APK variant")
    seen.add(variant)
    if variant in {"universal", "armeabi-v7a", "arm64-v8a"}:
        target = out / ("Reborn-home-" + variant + ".apk")
        shutil.copyfile(apk, target)
        print(target.name, target.stat().st_size)
if not {"universal", "armeabi-v7a", "arm64-v8a"} <= seen or len(certs) != 1:
    raise SystemExit("Missing candidate variant or inconsistent signing certificates")
print("Candidate APK signatures and native bridge hashes verified; physical playback not tested.")
