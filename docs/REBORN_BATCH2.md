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

- 48600014179 completed cancelled by branch concurrency after the integrated push. 58724acd1df26f1dba38b79c3979c8b9238a33d3 triggered source run 48600902763. See Actions for completion. Superseding verification repeats all tests before assembly.
- Candidate checkpoint adds editor placement next to the focused card, defers OK actions until release, reserves a 37 dp caption block, buckets CW requests, removes redundant hero sorting when selected rows have art, hides the updater page, checks every packaged bridge against #5 and compares each signer to the authorized alias. Local Java generation produced 43 image overlays. The static preflight and ADB parser test passed. See REBORN_TV_CHECK.md for Windows and acceptance. Only CI creates release assets automatically. For manual Gradle builds run java tools/reborn/RebornBrand.java first.
- Remaining: collect source test outcome, check candidate artifacts, test on both devices. Do not use the #5 package as a fallback upgrade. QR and account state need a new sign-in. No custom Activity, no playback library or player source changes.

## Build recovery

Run 48600902763 and candidate 50a55854061065cdd5dd83dd442afe6741c0f4e2 run 48601464534 both stopped before tests at CatalogRowSection.kt line 437. The displacement branch referred to a landscape variable scoped to another item. Commit 2cec57ef070f05038393c0a6220c0df58bd69d5b reads LocalLandscapePosterMode.current in the card composition. Local check-batch2.py passed again. Verify run 48703562284 for this correction. No previous run from Batch 2 produced an installable candidate.

## Verified candidate #10 — 11 December 2026

Run 48703562284 hit Maven HTTP 429. Its retry passed compilation, tests and assembly, then failed the text-based certificate comparison. No APK was uploaded. 4485d53131f1d98182b8baa5e78b7d883255fd50 switched to comparing DER certificates from apksigner verification and the authorized key alias. Run [48705805433](https://github.com/nerdfxzxl/NuvioTV/actions/runs/48705805433) passed all gates including tests, generated QR configuration, identity, signature, ARM and all other bridge SHA-256 comparisons. The signer SHA-256 was 89916ccd8f05eb9fa07677a53cb7345724e58f70f6464bd02986a1acd2e0745c. Artifact digests matched the signed files.

- [Reborn-home-armeabi-v7a.apk](https://github.com/nerdfxzxl/NuvioTV/actions/runs/48705805433/artifacts/16485057977) sha256:f489ef573d706229ee657b6cc103561d2bffcff98f2d421fbcd3a8620734d1a3
- [Reborn-home-arm64-v8a.apk](https://github.com/nerdfxzxl/NuvioTV/actions/runs/48705805433/artifacts/16484577699) sha256:90821f4a7dbcd2571542ebfe93af4213d53130ee939baf48120d557f9b77ceec

Artifacts expire December 25. Install independently from #5. Next step is [hardware acceptance](REBORN_TV_CHECK.md). Check proportional alignment, typography, clock states, focus restoration, navigation, startup and scrolling on the Xiaomi TV, gestures on the phone, live login and playback. No device traces or visual acceptance yet. The drawer uses Android icons and the clock includes a local activity summary, not the full native notification system. The Compose image loader has no custom GL upload scheduler. Use evidence from the same-device comparison before further renderer changes.
