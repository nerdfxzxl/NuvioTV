# Reborn P0.1 build foundation

Baseline: upstream `100632ba5e4240ee6336ac387fb3db362dab6a4e`, independently compiled debug workflow run 47883916463. Owner reports playback and network are working on the TV; login QR missing and browsing laggy. Original baseline branch remains unchanged. No app runtime/player/UI source changes in P0.1.

The isolated Gradle property `-PrebornBuild=true` enables the distinct full-release package `com.nuvio.reborn`, disables upstream in-app updates for this fork only, and builds two standalone ARM release APKs instead of four ABI splits plus universal. Standard upstream minification/resource shrinking, engine dependencies, player, networking, and release regression checks are retained. Release build behavior still needs physical acceptance; no promise of throughput or size before measurement.

## Client configuration

The QR code is obtained from backend login-session RPCs. The baseline workflow accepts missing local properties; backend URL and publishable client key are compiled into BuildConfig. Forks do not inherit upstream secrets. Set authorized client settings in this repository's Actions secrets (NUVIO_SUPABASE_URL and NUVIO_SUPABASE_ANON_KEY; optional NUVIO_SUPABASE_FALLBACK_URL, TV_LOGIN_WEB_BASE_URL and DEVICE_LOGIN_WEB_BASE_URL), or provide owner-authorized LOCAL_PROPERTIES_BASE64. Only client-safe, authorized values belong in these properties: APK contents are inspectable. Never include service-role/admin keys, personal tokens, official release signing material, or private credentials. Missing client configuration is an explicit warning, not a claim of fixed login. Do not copy secrets from another app without authorization.

## Signing

Use the owner-provided REBORN_SIGNING_BUNDLE_BASE64 Actions secret (base64 JSON with keystore_base64, key_alias, key_password, store_password). CI masks decoded credentials, verifies the keystore/alias and fails if configuration is missing instead of generating a disposable key. No private key or secret value is committed, logged or published. Reborn has its own package and signing identity.

## Validation

Run Reborn ARM release validation. The branch push triggers the initial workflow. Verify both ABI artifacts and choose the device-supported ABI. On TV, compare QR login, playback, throughput, buffering, HDR/DV and ARC with the original P0. Do not merge or begin P1 until the release-grade baseline is accepted. Preserve original NuvioTV architecture; compare Legacy and NuvioTV source before changing each feature. Aim for stable 60 FPS and exact intended navigation/behavior. Optional real Liquid Glass is the final phase, with no shader work when disabled.

Status: source setup only; build and hardware acceptance pending.

Owner confirmed the signing bundle secret is saved and temporary client-migration PAT revoked. The migration workflow verified all three destination login secret names. First build failed on Maven Central HTTP 429 before compilation; retry uses permanent signing. QR login and APK physical acceptance remain pending.
