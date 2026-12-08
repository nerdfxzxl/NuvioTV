import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location("select_tests", Path(__file__).with_name("select-tests.py"))
router = importlib.util.module_from_spec(spec)
spec.loader.exec_module(router)


class TestRouting(unittest.TestCase):
    def test_home(self):
        self.assertEqual(router.select(["app/src/main/java/com/nuvio/tv/ui/screens/home/ClassicHomeContent.kt"]), sorted(router.HOME))

    def test_navigation(self):
        self.assertEqual(router.select(["app/src/main/java/com/nuvio/tv/ui/util/PhoneDpadGestureController.kt"]), sorted(router.NAV))

    def test_combined(self):
        self.assertEqual(router.select(["app/src/main/java/com/nuvio/tv/ui/screens/home/HomeScreen.kt",
                                        "app/src/main/java/com/nuvio/tv/core/player/Player.kt"]), sorted(set(router.HOME + router.PLAYER)))

    def test_shared_and_unknown_use_full(self):
        for path in ("app/src/main/java/com/nuvio/tv/ui/components/ContentCard.kt",
                     "app/src/main/java/com/nuvio/tv/MainActivity.kt",
                     "app/build.gradle.kts", "app/src/main/res/values/strings.xml"):
            self.assertIsNone(router.select([path]))

    def test_ci_only(self):
        self.assertEqual(router.select(["tools/reborn/select-tests.py"]), sorted(router.CORE))


if __name__ == "__main__":
    unittest.main()
