# Native renderer integration: P1 recovery

## Baselines
- Reborn #16: ed4180f0f23c73467d70b0172aec4be12c852336 (successful full JVM regression). Preserve its branch.
- Legacy renderer: 955764652ad71b3ffb4ffe5d6aed4b340ec6070e. Public source, GPL-3.0; preserve license and provenance if redistributed.
- Experimental branch: feature/p1-native-renderer-integration. No change to the accepted build's release branch.

## Evidence from actual code
- Legacy `home.c` owns geometry, focus, all row styles, expansion, hero, scrolling and contextual interaction. `gfx.c`, `text.c`, `tex_cache.c`, `ctxmenu.c`, `menu.c`, `ilha.c` own actual graphics, text, artwork and overlays.
- `home.h` exports initialization, SDL event, frame update/draw, focus identity and action latches. `catalogo.h` exports atomic `cat_definir_tudo`. The original screenshot harness `tests/homelayouts_shot.c` proves a home-specific draw loop is possible without the full app router, but it initializes resources and uses a local fixture.
- Original Android SDLActivity loads SDL2 and main; the CMake build compiles the full native core, including its older playback/network implementations. Merely shipping that library would not integrate NuvioTV. No old native player should be entered from the new shell.
- `home_iniciar` loads bundled artwork and local catalog/preferences/cache; runtime startup must isolate those files from official profile storage and suppress autonomous discovery/sync/player startup. A successful compile does not establish that isolation.

## Implemented now (probe, NOT a production screen)
- Original pinned sources are compiled directly with Legacy's own CMake and SDL/NDK versions for both ARM ABIs. No copied approximate renderer.
- A C link contract references real Home lifecycle, input/draw, catalog publication and action APIs. Linker must resolve them; no dummy substitute.
- Kotlin JNI contract, host JVM executable checking original C viewport and focus logic, including boundaries and remembered columns. Host uses real Legacy layout.c/focus.c; Android linkage gate builds the full renderer separately.
- Existing app does not load or package this probe, does not run any Legacy service, and does not modify NuvioTV playback/streaming. No APK requested until a real surface integration exists.

## Next acceptance gates
1. Resolve compile/link on both ABIs. Verify original source and export symbols.
2. Build a single-owner SDL/GLES host that draws the actual home, using fixture data and original resources. Surface create/destroy, pause/resume, context loss, input ownership and shutdown must be tested before enabling it. Use native screenshot harness as oracle. No duplicated app router.
3. Implement bounded immutable Kotlin catalog/CW/collection snapshots mapped to native CatItem/CatFileira. Keep full Kotlin identity and addon routing side table; no account credentials crossing JNI or being written to native catalog cache. Publish atomically on render thread. Preserve profile generations and focus restoration; test duplicate/long IDs, UTF-8, missing art, empty/partial rows. Use NuvioTV services for catalog, account and actions; connect artwork through explicit cache/request adapter.
4. Dispatch native open/resume/save/navigation/clock events into official Kotlin navigation/viewmodels; preserve existing native visual state and avoid background dual home render loops. Native trailer playback must be explicitly bridged to official player, not Legacy video code. Clock Home functions deferred by owner.
5. Compare real screenshots and input traces on TV and landscape phone. Test native row styles, exact menu/slider, scroll/held gestures, system bars, expansion independence/direction, cache and frame times. Source validation cannot replace physical acceptance.
6. Only after the native Home host and service adapters are safe, produce signed test APKs with the unchanged official playback engine. Expand native UI integration to later screens only after P1 acceptance.

## Verification checkpoint
Probe #1 (48083732842): host JNI contract passed against the pinned actual C sources. Android build stopped before CMake because sdkmanager was not on PATH; add original Legacy JDK/Android SDK setup before requesting NDK and CMake. No renderer compile failure observed yet. ARM link gates still pending.

## Native surface fixture checkpoint
Probe #2 (48083991137) succeeded on host JNI and both Android ABIs. Added a separate, offline SDLActivity fixture (com.nuvio.tv.nativefixture, no Internet permission, no signing secrets, distinct app ID) that invokes the original Home update/draw/event functions, original menu/context/clock drawing and native artwork/text caches, with bounded local sample rows. No app router, account sync, stream selector or player startup. Native actions are logged rather than dispatched to playback. CI builds a standalone debug fixture for each ABI after linkage and verifies permissions/signature. This is a runtime experiment, not the Reborn APK; device startup, context-loss handling, fidelity and touch/remote behavior remain unverified. Production integration still needs lifecycle ownership and official data/action adapters. Fixture settings choose Dynamic layout and English, local artwork and synthetic names intentionally; Home clock expansion functions unassigned. No production player code changes.

Fixture workflow #3 (48085650772) was rejected before jobs ran due to a broken YAML line in the symbol-check command. Corrected that line, made APK output discovery independent of Gradle project name, restored Legacy's SDL main-thread stack sizing in a private Java source copy, and removed unused gaps in the fixture catalog. No runtime acceptance claim.

## Data-boundary checkpoint
#4 reached the actual native fixture compilation on both ABIs; generated SDL_image.h lives under CMAKE_BINARY_DIR/inc (the original Legacy build uses the parent binary directory), not legacy/inc. Fixed that path. Added a bounded versioned RNH1 catalog snapshot format, Kotlin encoder and exact C CatItem/CatFileira decoder with UTF-8/length/range/path/duplicate/truncation checks. JNI inspection validates without publishing or touching renderer state. Kotlin retains complete official item/episode/addon identity in the target table; only display identifiers and local artwork tokens cross the boundary. Generation/sequence owner rejects stale actions. Added host Kotlin-to-C tests. The official HomeUiState projection maps catalog, placeholder, Continue Watching and Upcoming rows, retaining hero and collection data for their separate native APIs. Projection not yet connected or compiled against the complete Android app; no actual official data publication, action dispatch or image-cache bridge yet. All playback remains unchanged. Fixture packaging/runtime and new data contract CI pending.
