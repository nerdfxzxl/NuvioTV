# P1 implementation checkpoint — homescreen and navigation

Base: 86c3679f463bd4f9db49ace3cf28c7f1ef2dcbef (successful signed P0.1 build #2, run 47899142817). Branch: feature/p1-home-navigation. Do not replace the official playback/networking engine.

## Initial source findings
- NuvioTV uses Compose LazyColumn/LazyRow, debounced bounded prefetch, and shared placeholder shimmer. Its LightweightCard handles key events and semantics but previously had no pointer gesture handler.
- Legacy uses native C home rendering (src/home.c), visible-card culling, solid placeholders and texture cache/budget mechanisms. The legacy reference is 955764652ad71b3ffb4ffe5d6aed4b340ec6070e. Native rendering alone is not proof of the cause of TV jank; measure frame timings.
- ModernHomeRows also had a per-card fallback infinite shimmer when shared state was absent. The first patch removes these animation loops for modern catalog placeholders and adds direct touch tap and long press to LightweightCard.

## Pending (not accepted)
- Compile and add automated touch/key parity tests; ensure scroll cancels tap and long press and selection occurs once. Verify all LightweightCard callers.
- Global selectable Touch / D-pad gesture modes have initial source implementation: default touch, Settings > Layout toggle, swipes, double tap OK, second-tap hold long OK, touchscreen-only interception with IME/accessibility bypass, pause/cancel cleanup. Not compiled or physically tested. Verify event delivery/focus and overlay behavior, and extend normal touch support beyond modern cards. Add gesture tests.
- Profile startup and cold/warm poster scrolling, image decoding, prefetch, layout and frame scheduling. Optimize from measured results.
- Recreate Legacy hero, multi-catalog selection, loop six titles, poster expansion, per-row style and sizes, dynamic clock, Back/focus behavior and AMOLED background. Do not mark design complete before comparison.
- Extend regression tests, run signed ARM32/ARM64 workflow once implementation is ready, then physical phone/TV acceptance. No APK requested for this partial checkpoint.
- Previous Copilot smoke test issue #1 reported insufficient GitHub AI credits; do not spend on additional credits without user authorization.

Gesture recognizer extracted for deterministic JVM tests (seven test cases: directions, tap, hold, cancel, movement, and timeout). Source-only CI requested; compilation and tests are not yet verified.

## CI caching and fail-fast checkpoint
Source check #1 (47988515150) passed: Gradle 5m36s; logs confirm cache-read-only=true and no cache saved. Enable writable basic GitHub Gradle cache on the trusted P1 branch for secret-free source checks only. No permanent signing or authorized client values are loaded there. Cache only pinned public Usenet binaries separately with manifest hash key; verify SHA-256 on every run. Run diff/changed XML/Python and native manifest regression preflight before Gradle. Source pushes trigger no-APK checks; final release keeps Gradle cache read-only with config cache disabled, verifies real signing/client configuration separately, tests before APK assembly. Keep current signing and ABI validation. Compare cache save/restore and wall times in subsequent runs; actual speedup unverified. This does not change runtime application source.
