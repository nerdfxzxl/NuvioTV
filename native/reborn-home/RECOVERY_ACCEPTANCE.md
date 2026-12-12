# Reborn physical acceptance recovery
Baseline: #27 failed physical acceptance. Pinned Legacy source: 955764652ad71b3ffb4ffe5d6aed4b340ec6070e. Use the complete original subsystems first; document every Android adaptation. Keep existing verified playback source and hashes intact. No APK on intermediate push; signed candidate by explicit workflow dispatch after P3. Each item stays open until actual acceptance, not just compilation.

## P1 — foundation, artwork and performance
- [ ] Responsive canvas (no fixed-ratio letterboxing), TV visual scale, portrait layout
- [ ] Original 210 ms expand/collapse; independent instant-focus, trailer delay and autoplay
- [ ] Original artwork scheduler/cache behavior, bounded concurrency and retry
- [ ] TV/phone visible poster loading, placeholder title, transparent title art and numbered ranking
- [ ] Correct original OTT/genre/theme tile artwork; collection banner only on collection page
- [ ] Row margins, dimensions, spacing, clipping, typography, card dimming
- [ ] Exactly 18 styles; preserve medium/large 4:3 migrations and distinct big poster variants
- [ ] Measure initial 12 items + horizontal pagination vs 24; no loss of available titles
- [ ] CI targeted early checks, exact input cache, compiler/task caching; no premature APK

## P2 — original visual and interaction subsystems
- [ ] Actual Legacy glass material/blur/refraction; collapsed Home pill and floating vertical sidebar with profile/name/time/icons, selected pill, animation and focus
- [ ] Hero full screen, original gradients, logo, metadata and IMDb, synopsis, View title, bottom-right indicators/arrows, manual immediate scroll, autoplay/catalog selection/loop, exit fade
- [ ] Dynamic Clock full states, including hold-for-options progress, cancellation and completion
- [ ] Original ctxmenu.c poster options, row style/size panel, per-row/per-style sizes, glass
- [ ] Continue Watching card appearance, progress, ratings, remaining time, Go to Details and recency ordering
- [ ] Global toggle, D-pad swipes, hold repeat, double tap OK, double-tap hold, direct touch inertia, focus restoration
- [ ] No second Home; preserve working player, navigation and profile behavior

## P3 — regression and acceptance
- [ ] Stream selection title art restored without changing working movie player
- [ ] All 18 styles; animation modes and poster expansion independent of trailer autoplay
- [ ] Hero/poster trailer rendering, navigation, profile switching and focus recovery
- [ ] Artwork throughput/memory and TV/phone smoothness
- [ ] Full integration tests and signed ARM32 TV/ARM64 phone APKs; validate all shipped ABIs, fonts, login, player hashes
- [ ] Compare physical output and interactions against actual Legacy on TV and phone
