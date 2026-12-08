"""Conservative test routing for Reborn source validation.

Only narrow checks for explicitly recognized source paths. Unknown/shared code,
missing baseline, and manual validation require the full JVM test suite.
"""
import sys
import subprocess

HOME = ("com.nuvio.tv.ui.screens.home.*", "com.nuvio.tv.core.sync.HomeCatalog*")
NAV = ("com.nuvio.tv.ui.navigation.*", "*PhoneDpadGestureRecognizerTest", "*RtlKeyUtilsTest")
PLAYER = ("com.nuvio.tv.ui.screens.player.*", "com.nuvio.tv.core.player.*")
STREAM = ("com.nuvio.tv.core.streams.*", "com.nuvio.tv.core.debrid.*", "*StreamRepositoryPluginIsolationTest", "*StreamSearchSessionCacheTest", "*StreamAutoPlaySelectorTest", "*StreamFallbackSessionTest")
CORE = ("*PhoneDpadGestureRecognizerTest", "*ModernHomePlaceholderShimmerTest", "*ModernHomeIdentityRelocationTest", "*RebornHeroSelectionTest")
UI_COMPONENTS = "com/nuvio/tv/ui/components/"
ROOTS = ("app/src/main/java/", "app/src/test/java/")


def select(paths):
    selected = set()
    for path in paths:
        if path.startswith("docs/") or path.endswith(".md"):
            continue
        if path in (".github/workflows/reborn-p1-source-check.yml",
                    "tools/reborn/kotlin-preflight.sh", "tools/reborn/select-tests.py",
                    "tools/reborn/test_select_tests.py"):
            selected.update(CORE)
            continue
        relative = next((path[len(root):] for root in ROOTS if path.startswith(root)), "")
        if relative.startswith("com/nuvio/tv/ui/screens/home/"):
            selected.update(HOME)
        elif relative.startswith("com/nuvio/tv/ui/navigation/") or relative in (
            "com/nuvio/tv/ui/util/PhoneDpadGestureController.kt",
            "com/nuvio/tv/ui/util/PhoneDpadGestureRecognizerTest.kt",
        ):
            selected.update(NAV)
        elif relative.startswith(("com/nuvio/tv/ui/screens/player/", "com/nuvio/tv/core/player/")):
            selected.update(PLAYER)
        elif relative.startswith(("com/nuvio/tv/core/streams/", "com/nuvio/tv/core/debrid/")):
            selected.update(STREAM)
        else:
            return None
    return sorted(selected or CORE)


def main():
    baseline = sys.argv[1] if len(sys.argv) > 1 else ""
    paths = []
    if baseline:
        result = subprocess.run(["git", "diff", "--name-only", "-z", baseline, "HEAD"],
                                stdout=subprocess.PIPE, check=False)
        if result.returncode == 0:
            paths = [p.decode() for p in result.stdout.split(b"\0") if p]
        else:
            baseline = ""
    selection = select(paths) if baseline else None
    if selection is None:
        print("Full JVM regression suite: manual, shared, unknown or unverified changes.", file=sys.stderr)
    else:
        print("Selected JVM test filters: " + ", ".join(selection), file=sys.stderr)
        for pattern in selection:
            print(pattern)


if __name__ == "__main__":
    main()
