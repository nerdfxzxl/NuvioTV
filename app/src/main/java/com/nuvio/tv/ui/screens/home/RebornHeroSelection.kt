package com.nuvio.tv.ui.screens.home

/** Fairly fill six unique hero slots from any number of catalogs. */
internal fun <T> selectRebornHeroItems(
    catalogs: List<List<T>>,
    identity: (T) -> String,
    previousOrder: List<String> = emptyList(),
    limit: Int = 6
): List<T> {
    if (limit <= 0 || catalogs.isEmpty()) return emptyList()
    val iterators = catalogs.map { it.iterator() }
    val seen = hashSetOf<String>()
    val selected = mutableListOf<T>()
    while (selected.size < limit) {
        var added = false
        for (iterator in iterators) {
            while (iterator.hasNext()) {
                val item = iterator.next()
                if (!seen.add(identity(item))) continue
                selected += item
                added = true
                break
            }
            if (selected.size == limit) break
        }
        if (!added) break
    }
    val byIdentity = selected.associateBy(identity)
    val retained = previousOrder.distinct().mapNotNull { byIdentity[it] }
    val retainedIds = retained.mapTo(hashSetOf(), identity)
    return retained + selected.filter { identity(it) !in retainedIds }
}
