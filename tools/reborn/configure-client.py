"""Prepare only owner-authorized client configuration; never print values."""
import base64
import os
import pathlib
import re

path = pathlib.Path("local.properties")
encoded = os.environ.get("LOCAL_PROPERTIES_BASE64", "")
data = base64.b64decode(encoded, validate=True).decode("utf-8") if encoded else ""
# Runner and fork signing always override machine-specific upstream paths.
data = re.sub(r"(?m)^\s*(?:sdk\.dir|NUVIO_RELEASE_STORE_FILE|NUVIO_RELEASE_KEY_ALIAS|NUVIO_RELEASE_KEY_PASSWORD|NUVIO_RELEASE_STORE_PASSWORD)\s*=.*$", "", data)
names = (
    "NUVIO_SUPABASE_URL", "NUVIO_SUPABASE_ANON_KEY", "NUVIO_SUPABASE_FALLBACK_URL",
    "TV_LOGIN_WEB_BASE_URL", "DEVICE_LOGIN_WEB_BASE_URL",
)
for name in names:
    value = os.environ.get(name, "").strip()
    if not value:
        continue
    if "\n" in value or "\r" in value or "\\" in value or '"' in value:
        raise SystemExit("Invalid characters in client configuration: " + name)
    data = re.sub(r"(?m)^\s*" + name + r"\s*=.*$", "", data)
    data += "\n" + name + "=" + value + "\n"
path.write_text(data, encoding="utf-8")
path.chmod(0o600)
required = names[:2]
missing = [name for name in required if not re.search(r"(?m)^[ \t]*" + name + r"[ \t]*=[ \t]*\S+", data)]
if missing:
    raise SystemExit("QR login configuration incomplete (missing setting names only): " + ", ".join(missing))
else:
    print("QR login client settings present (not a live authentication test).")
