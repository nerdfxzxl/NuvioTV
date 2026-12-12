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
c = (root / "native/reborn-home/row_style.c").read_text()
expected = re.search(r'EN\[FIL_TIPO_N\] = \{(.*?)\};',c,re.S)
assert expected
styles = re.findall(r'"([^"]+)"',expected.group(1))
assert len(styles) == 20
native_context = (root / "native/reborn-home/runtime/context_legacy.h").read_text()
ids = re.search(r'rh_styles\[18\]\s*=\s*\{([^}]+)\}', native_context)
assert ids and [int(x) for x in ids.group(1).split(",")] == [i for i in range(20) if i not in (9,10)]
runtime = (root / "native/reborn-home/runtime/runtime.c").read_text()
assert "context_styles_draw(" in runtime and "context_size_draw(" in runtime
assert "reborn_style_english(id)" in runtime
assert "NativeRowStyleDialog(" not in route
assert "NativeActionKind.STYLE_APPLY" in route
print("PASS single native Home route, stable 20 wire IDs, 18 selectable styles and scoped Gradle additions")

assert "RebornHomeGeometry.fit(" not in (app / "MainActivity.kt").read_text()
assert "instant=instantFocus" in route and "instant=uiState.focusedPosterBackdropExpandDelaySeconds" not in route
assert "1080f*width/shortEdge" in surface and "1080f*height/shortEdge" in surface
print("PASS responsive native viewport and independent focus animation preference")
