"""Verify release BuildConfig contains authorized client settings without printing them."""
import pathlib
import re
from urllib.parse import urlsplit

files = list(pathlib.Path("app/build/generated/source/buildConfig").glob("**/BuildConfig.java"))
release = [p for p in files if "release" in p.parts and "full" in p.parts]
if len(release) != 1:
    raise SystemExit("Expected exactly one fullRelease BuildConfig.java")
data = release[0].read_text(encoding="utf-8")
def field(name):
    match = re.search(r'\bString\s+' + name + r'\s*=\s*"([^"\r\n]*)"\s*;', data)
    if not match or not match.group(1).strip():
        raise SystemExit("Missing release BuildConfig field: " + name)
    return match.group(1)
for name in ("SUPABASE_URL", "TV_LOGIN_WEB_BASE_URL"):
    parsed = urlsplit(field(name))
    if parsed.scheme != "https" or not parsed.hostname:
        raise SystemExit("Expected HTTPS URL in " + name)
key = field("SUPABASE_ANON_KEY")
if key.startswith("sb_secret_"):
    raise SystemExit("Server-only key is not allowed in an APK")
if key.count(".") == 2:
    import base64, json
    payload = key.split(".")[1]
    try:
        claims = json.loads(base64.urlsafe_b64decode(payload + "=" * (-len(payload) % 4)))
    except Exception:
        raise SystemExit("Invalid client JWT format") from None
    if claims.get("role") != "anon":
        raise SystemExit("Only an anon client JWT is allowed")
elif not key.startswith("sb_publishable_"):
    raise SystemExit("Unrecognized client key type; use an authorized publishable key")
print("Release login URL, backend URL and public client key present; no values printed. Live login not tested.")
