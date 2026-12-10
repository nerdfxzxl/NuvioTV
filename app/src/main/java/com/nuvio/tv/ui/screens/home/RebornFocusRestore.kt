package com.nuvio.tv.ui.screens.home

/** Row identity is authoritative; positional fallback is only for older snapshots. */
internal fun matchesRebornSavedRow(savedKey: String?, savedIndex: Int, rowKey: String, rowIndex: Int): Boolean =
    if (savedKey != null) savedKey == rowKey else savedIndex == rowIndex

/** Prefer the actual focused card/scroll anchor after async catalog inserts and removals. */
internal fun restoreRebornItemIndex(keys: List<String>, savedKey: String?, fallbackIndex: Int): Int {
    if (keys.isEmpty()) return -1
    val found = savedKey?.let(keys::indexOf) ?: -1
    return if (found >= 0) found else fallbackIndex.coerceIn(0, keys.lastIndex)
}
