# Batch 2 • unified Home

Base f70ebc2e7ea331d85c4e81985372d5c310026221, #5 run 48572088212 passed CI and TV playback, failed Home appearance and scrolling. 8450cbef86c882748dfa052fffb9227aa02a0800 (#3 run 48326662383) logged bridge sizes only. #5 logged SHA-256 for each architecture. Preserve the source guard against #3, allowing only a literal applicationId substitution, and pin the package check to #5 hashes.

## Rendering decision

Reference nerdfxzxl/nuvio-native-legacy@955764652ad71b3ffb4ffe5d6aed4b340ec6070e. src/home.c homeResidencia bounds resident art by visible X and row, the draw loop clips rows and reuses one texture on focus. src/tex_cache.c stages decoding and budgets GL uploads in strips. SDL updates transforms once per tick without Compose measurement. #5 has lazy lists and three catalog permits already, but ContentCard animates neighbor padding, measures children on every step, keys image requests to exact slider dimensions and ClassicHomeContent writes preferences every tick. HeroCarouselBackdrop forces a screen-sized offscreen pass plus two gradients, despite home.c explicitly bypassing them. ARM32 memory, GPU bandwidth, GC and upload contention are plausible bottlenecks. No traces yet to assign percentages or prove causality.

Keep one Compose route and its lifecycle, focus requesters, Coil caches and NavHost. Use layer transforms and stable decode tiers, coalesce writes and defer nonessential work. Compose schedules through Android frame callbacks. A GL surface would require its own text, texture eviction, accessibility and focus implementation. Revisit an embedded renderer if TV traces still show layout or upload stalls. Do not infer frame rate from compilation.

Source references for implementation are layout.h, fileiras.c (72/126 dp, maxima 300/260/340), ctxmenu.c pages 1/3, ilha.c, menu.c, home.c and tests/home_hero_layout.c. Pending implementation and device acceptance.

## Checkpoints
- 11977e1373cb0f9edb0fb15da6bdf0734660615a recorded approach.
- 9be360707919ed3363ac4447f4b49ec00880d2e3, run 48600014179, identity and source-only workflow. New full release package com.nuvio.reborn with unchanged Kotlin namespace and launcher component names. Application ID scopes FileProvider, package name scopes ComponentName, keystore aliases stay sandboxed. nuvio and stremio schemes still shared, Android may prompt. QR polling config still checked in generated BuildConfig. No account migration. Updater entry points inert and background components removed. CI generates fullRelease resource overlays via java tools/reborn/RebornBrand.java.
- Home integration: single drawer and NavHost, dynamic 960 x 540 canvas, raw hero, 480 dp copy region, 40–280 dp fade, 6 s timer, 220 ms fade, 124 dp leading edge. Catalog layout uses large 172.5 x 230, landscape 159 x 91.45 and portrait 106 x 161. Focus displacement uses layers. Fast vertical navigation defers new poster painters. Per-mode live editor stages changes until dismissal. Clock shows time, date, load state and catalog count. Pending CI and TV/phone checks. No measured FPS. Shared sidebar icons and Android text rasterization still need comparison. No claim of exact parity.
