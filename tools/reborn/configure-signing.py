"""Load the owner-supplied signing bundle without exposing its contents."""
import base64
import json
import os
from pathlib import Path
import subprocess

os.umask(0o077)
try:
    bundle = json.loads(base64.b64decode(os.environ["REBORN_SIGNING_BUNDLE_BASE64"].strip(), validate=True))
    values = {name: bundle[name] for name in ("key_alias", "key_password", "store_password")}
    if any(not isinstance(v, str) or not v or any(ord(c) < 32 for c in v) for v in values.values()):
        raise ValueError("invalid field")
    raw = base64.b64decode(bundle["keystore_base64"], validate=True)
    if not raw:
        raise ValueError("empty keystore")
except (KeyError, TypeError, ValueError):
    raise SystemExit("Missing or invalid REBORN_SIGNING_BUNDLE_BASE64. No temporary signing fallback.")
for value in (*values.values(), bundle["keystore_base64"]):
    print("::add-mask::" + value.replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A"), flush=True)

keystore = Path(os.environ["RUNNER_TEMP"]) / "reborn.jks"
keystore.write_bytes(raw)
keystore.chmod(0o600)
environment = dict(os.environ, REBORN_STORE_CHECK=values["store_password"])
result = subprocess.run(
    ["keytool", "-list", "-keystore", str(keystore), "-alias", values["key_alias"], "-storepass:env", "REBORN_STORE_CHECK"],
    env=environment, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
)
if result.returncode:
    raise SystemExit("Unable to open the permanent signing keystore or locate the key alias.")
with open(os.environ["GITHUB_ENV"], "a", encoding="utf-8") as target:
    target.write(f"NUVIO_RELEASE_STORE_FILE={keystore}\n")
    for name, value in values.items():
        target.write(f"NUVIO_RELEASE_{name.upper()}={value}\n")
print("Permanent Reborn signing keystore and alias verified.")
