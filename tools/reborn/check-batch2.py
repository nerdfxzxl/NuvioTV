"""Check full-release identity, source isolation and generated resource coverage before packaging."""
from pathlib import Path
import xml.etree.ElementTree as ET
import subprocess
import runpy

src = Path("app/src")
main = src / "main"
java = main / "java/com/nuvio/tv"
res = main / "res"
overlays = src / "fullRelease/res"
android = "{http://schemas.android.com/apk/res/android}"
manifest = ET.parse(main / "AndroidManifest.xml")
app = manifest.find("application")
assert app.get(android+"label") == "@string/reborn_name"
assert "${applicationId}.fileprovider" in {p.get(android+"authorities") for p in app.findall("provider")}
assert not ET.parse(src/"full/AndroidManifest.xml").findall(".//service")
assert 'inAppUpdatesEnabled: Boolean = false' in (src/"full/java/com/nuvio/tv/core/build/AppFeaturePolicy.kt").read_text()
assert 'applicationId = "com.nuvio.reborn"' in Path("app/build.gradle.kts").read_text()
for alias in app.findall("activity-alias"):
    for attr in ("icon","banner"):
        name = alias.get(android+attr).split("/")[-1]
        assert list(overlays.glob("mipmap*/"+name+".png")), name
for path in res.glob("drawable-nodpi/app_logo_wordmark*.png"):
    assert (overlays/path.relative_to(res)).is_file()
assert ET.parse(overlays/"values/brand.xml").find("string").text == "Nuvio Reborn"
home = (java/"ui/screens/home/HomeScreen.kt").read_text()
assert "ClassicHomeRoute(" in home and "ModernHomeContent(" not in home and "GridHomeContent(" not in home
assert "SDLActivity" not in (main/"AndroidManifest.xml").read_text()
subprocess.run(["git","diff","--exit-code","--quiet","f70ebc2e7ea331d85c4e81985372d5c310026221","--",
    "tools/reborn/configure-client.py","tools/reborn/configure-signing.py","tools/reborn/verify-login-config.py",
    str(java/"core/network"),str(java/"ui/util/PhoneNavigationWindow.kt")],check=True)
measure = runpy.run_path("tools/reborn/measure-home.py")
assert measure["frames"]("1 45 6\n1 45 6\n1 9223372036854775807 3\n1 0 3")=={45}
assert measure["distribution"]({1,16666668,50000001})["over_25ms"] == 1
assert measure["distribution"](set()) is None
print("Home route, full-release overlays, updater policy, identity, protected inputs and measurement parser verified")
