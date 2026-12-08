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

## Classic-based Dynamic home direction
Owner identified Classic as closer to Legacy Dynamic. Source check #2 passed (47989584901, Gradle 6m21s), with Gradle and native caches saved. This checkpoint switches new unconfigured profiles to Classic, retaining explicitly selected layouts. Classic has standalone hero and multi-catalog settings already. Add screen-height hero, horizontal wrap, pause rotation off-focus, touch tap, six deduplicated titles with session-seeded selection, static catalog placeholders, long-press touch on content cards, stable hero requester and Back from first card to hero. Fix stale lazy catalog offsets including upcoming rows. Six JVM hero-selection tests added. Pending compilation, physical focus/scroll/hero verification, Netflix same-poster expansion, per-row persisted sizing/styles, clock, AMOLED and profiling. No playback or networking changes. No APK yet.

## #3 failure and early Kotlin gate
Source check #3 restored both caches and compiled app Kotlin, but unit-test Kotlin failed at RebornHeroSelectionTest.kt:33 because emptyList() provided no generic type. Gradle failed after 4m38s. Fix explicit type and use the same six pure test cases in both standalone Kotlin CLI preflight and Android JUnit wrappers. The CLI runs before Gradle and APK work; Android-dependent compile failures still require Android Gradle compilation. Keep Gradle validation and caches. No application code changed for this recovery.

## Same-artwork poster checkpoint
Source check #4 passed (47994139255): standalone Kotlin gate 9s, Gradle 4m57s. Classic catalog cards now use a 1.12x focus scale for portrait artwork when focus expansion is enabled and trailer preview is disabled; the base layout and image request stay stable, focused card draws above neighbors, and row padding reserves scale headroom. Explicit trailer previews retain upstream backdrop expansion. Classic catalog image crossfade disabled to reduce simultaneous animation work during poster arrival. This is an initial no-push implementation, not physical design acceptance; push-neighbor and instant options, row style/size persistence, clock, AMOLED and measured TV performance remain pending. No playback changes. Compile validation pending.

## Change-aware CI checkpoint
#5 (47995104926) passed. Added conservative JVM test routing: compare HEAD against most recent successful source validation (not just preceding commit, so canceled/failed changes are included), select home/navigation/player/stream tests for known isolated paths, combine scopes for multi-area changes, and run all JVM tests for shared/unknown paths, manual dispatch or missing baseline. CI-only changes run core P1 tests. Pure Kotlin preflight remains. No APK assembly in source checks; release workflow unchanged. Added five routing self-tests. Full application and unit-test source compilation may still be needed regardless of selected execution scope; physical tests remain outstanding.

## Classic row style checkpoint
#6 passed (47996038735), all five routing self-tests and four targeted test groups. Added per-catalog Classic row style and independent bounded size settings saved by stable catalog key in device-local preferences (not per-profile sync). Long-press opens a same-window panel, with existing poster actions retained via a separate button. Portrait/Landscape/Large, thin left/right slider with repeat acceleration, reset and tap-to-adjust; styles update live. Added four shared standalone/JUnit model tests. UI focus containment, touch dragging, mobile/TV physical acceptance, collection/CW style controls, clock, AMOLED and push/instant expansion options still outstanding. No APK.
