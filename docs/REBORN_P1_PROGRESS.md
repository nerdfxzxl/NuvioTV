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
