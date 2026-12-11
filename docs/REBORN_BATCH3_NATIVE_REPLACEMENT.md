# Batch 3 — replace Home at source level

Status: source audit started; implementation and APK NOT complete. Batch 2 #10 failed physical TV acceptance (owner: unbearable lag, visual mismatch, incomplete row styles). Do not build or reissue #10 as a Batch 3 candidate.

## Pinned inputs
- Reborn: 4b8b12bac4e4adeb972c242ad8cf4ea68e3d796e (feature/reborn-unified-home).
- Legacy: 955764652ad71b3ffb4ffe5d6aed4b340ec6070e (feature/official-stream-selector).
- Rejected prior integration reference: 99b251c0c5d79054a3f2cecc18e3fc8f2aedc27f (feature/p1-native-renderer-integration). Its NativeHomeRoute launches a separate Activity after ready and falls back to Compose; NativeHomeSession keeps that session separate and finishes Activity on selection. Do not cherry-pick this architecture.
- Batch 2 docs explicitly retain one Compose route and describe the difference in SDL tick updates, texture uploads, and Compose measurement. No frame traces establish the relative cost of each component yet.

## Source inventory verified
Legacy src/home.c imports layout, focus, animation, tex_cache, gfx, text, fileiras, ctxmenu, ilha, catalogo, menu-related, metadata/account and trailer dependencies. This is not a self-contained file. src/home.h exports lifecycle, frame update/draw, events, focus identity and visibility hooks. src/layout.h defines the original 1920x1080 TV canvas and separate phone geometry. src/ponteiro.c/.h implements pointer/touch hit testing, input capture, release, inertia, long OK and event deduplication. Locate and extract the actual Android gesture recognizer and repeat timing separately; pointer code alone does not establish the D-pad gesture contract.

The pinned src/fileiras.h FilTipo enum has 20 choices (0–19, excluding FIL_TIPO_N):
AUTO, CARTAZ, DESTAQUE, COLECAO, SERVICO, TOP10, DESTAQUE_QUADRADO, RANKING, LARGA, DESTAQUE_QUADRADO_M, DESTAQUE_QUADRADO_G, LINHA_TEMPO, FICHA, PALCO, REDONDA, HEROI, POSTER_GRANDE, HEROI_DIVIDIDO, POSTER_GRANDE_P, POSTER_GRANDE_G.
Extract actual English labels from fil_tipo_rotulo/localization and contextual menu availability from ctxmenu.c; do not invent labels or reduce this to three styles. home.h also defines internal row types, which are not identical to the preference enum.

## Implementation constraints
- One Reborn application, existing navigation and official services/player; native C/C++ implementation replaces the Home render path at source level. No separate SDLActivity layered on top, no original Compose Home fallback or hidden render loop, no full Legacy core/application router, no duplicate account/catalog/player/network/settings subsystem.
- Extract the original Dynamic Home render algorithms, assets, text, texture/cache scheduling, animation, focus, menu, clock and style behavior; replace external Legacy service dependencies with narrow adapters to existing Reborn ownership. Do not rewrite the renderer in Compose. Keep a single native Home surface owned by the existing Activity/navigation lifecycle; explicit pause/resume/surface loss and resource cleanup. Loading/error state must not instantiate a second Home.
- Preserve the current official playback implementation, package identity com.nuvio.reborn, signing and packaged bridge hashes checked against #5; no player modifications. Verify no native Legacy player or account discovery/sync runs.
- Preserve all Dynamic features including style/size per-row persistence, hero selection/rotation, focus restoration, sidebar, clock, expansion behavior, artwork placeholders and actual text/geometry. Other two Legacy Home modes are out of scope.
- Touch mode and D-pad mode exactly match Legacy on phone, including swipe, double-tap OK, double-tap+hold, held-direction repeat/continuous scrolling, release/cancellation, no duplicates, global toggle, TV layout scale in landscape phone test. Compare traces against pinned Legacy, not guessed thresholds.
- Use one catalog state owner, bounded generation-checked snapshots and stable full identity mapping; no credentials crossing renderer boundary. Reuse only isolated safe helpers from the older experiment where appropriate. Keep renderer lifetime separate from service lifetime.

## Acceptance
1. Complete source dependency inventory and extraction; prove no duplicate Home rendering or full Legacy app is linked/started. Do not ship a fixture or placeholder as final Home.
2. Test style coverage (every FilTipo option), size variants, focus/input traces including held scrolling and cancellation, lifecycle and profile switch, stable catalog/artwork identity. Verify all existing official playback guards.
3. Verify complete signed ARMv7 and ARM64 APKs with new commit provenance, signature and existing player bridge hashes. Do not start build before the implementation actually exists.
4. Compare real TV and phone screenshots and actual frame-time traces against Legacy with equivalent rows/catalogs/artwork load. Owner's TV acceptance is required; successful compilation does not demonstrate smoothness or exact appearance.

Current checkpoint: repository and prior architecture inspected; new branch created. No runtime code replaced, no build dispatched, no new APK. This document is an audit/implementation contract, not a completion report.
