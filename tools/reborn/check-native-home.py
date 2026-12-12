#!/usr/bin/env python3
"""Source-only ownership and narrowly scoped Gradle change checks."""
from pathlib import Path
import re
import subprocess
root = Path(__file__).resolve().parents[2]
app = root / "app/src/main/java/com/nuvio/tv"
home = (app / "ui/screens/home/HomeScreen.kt").read_text()
assert home.count("NativeHomeRoute(") == 1
assert "ClassicHomeRoute(" not in home and "ClassicHomeContent(" not in home
route = (app / "nativeui/NativeHomeRoute.kt").read_text()
assert route.count("AndroidView(") == 1
assert not re.search(r"ClassicHomeContent\(|ModernHomeContent\(|GridHomeContent\(|startActivity\(", route)
surface = (app / "nativeui/NativeHomeSurface.kt").read_text()
assert "HandlerThread(" in surface and "eglCreateWindowSurface(" in surface
assert "surfaceDestroyed(" in surface and "renderer.release()" in surface
baseline = subprocess.check_output(["git","show","8450cbef86c882748dfa052fffb9227aa02a0800:app/build.gradle.kts"], cwd=root,text=True)
baseline = baseline.replace('applicationId = "com.nuvio.tv"', 'applicationId = "com.nuvio.reborn"')
actual = (root / "app/build.gradle.kts").read_text()
actual = actual.replace('            jniLibs.srcDir(layout.buildDirectory.dir("generated/reborn-home/jniLibs"))\n',"")
actual = actual.replace('            assets.srcDir(layout.buildDirectory.dir("generated/reborn-home/assets"))\n',"")
assert actual == baseline, "Unapproved Gradle change"
labels = re.search(r'private val nativeStyles=listOf\((.*?)\)\s*@OptIn',route,re.S)
assert labels
styles = re.findall(r'"([^"]+)"',labels.group(1))
c = (root / "native/reborn-home/row_style.c").read_text()
expected = re.search(r'EN\[FIL_TIPO_N\] = \{(.*?)\};',c,re.S)
assert expected and styles == re.findall(r'"([^"]+)"',expected.group(1)) and len(styles)==20
assert "nativeStyles.indices.filter { it!=9 && it!=10 }" in route
assert len([label for i,label in enumerate(styles) if i not in (9,10)])==18
print("PASS single native Home route, stable 20 wire IDs, 18 selectable styles and scoped Gradle additions")

assert "RebornHomeGeometry.fit(" not in (app / "MainActivity.kt").read_text()
assert "instant=instantFocus" in route and "instant=uiState.focusedPosterBackdropExpandDelaySeconds" not in route
assert "1080f*width/shortEdge" in surface and "1080f*height/shortEdge" in surface
print("PASS responsive native viewport and independent focus animation preference")
