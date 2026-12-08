package com.nuvio.tv.nativeui

import java.io.ByteArrayOutputStream
import java.io.DataOutputStream
import java.security.MessageDigest

/** Renderer-only data. Raw provider URLs, account tokens, and playback identity
 * stay in the Kotlin target table. Artwork keys name local cache files only.
 */
internal data class NativeHomeCard<T>(
    val nativeId: String,
    val type: String,
    val title: String,
    val genres: String = "",
    val meta: String = "",
    val synopsis: String = "",
    val posterKey: String = "",
    val backdropKey: String = "",
    val logoKey: String = "",
    val episodeTitle: String = "",
    val rating: Int = 0,
    val progress: Int = 0,
    val season: Int = 0,
    val episode: Int = 0,
    val remainingMinutes: Int = 0,
    val target: T
)

internal data class NativeHomeRow<T>(
    val key: String,
    val title: String,
    val type: String,
    val explicitlyEmpty: Boolean = false,
    val cards: List<NativeHomeCard<T>>
)

internal class NativeHomeSnapshot<T>(
    val generation: Long,
    val sequence: Long,
    rows: List<NativeHomeRow<T>>
) {
    val rows = rows.map { it.copy(cards = it.cards.toList()) }
    private val targets = this.rows.flatMap { row -> row.cards.map { it.target } }
    init {
        require(generation > 0 && sequence > 0)
        require(this.rows.size <= 224 && targets.size <= 8000)
        require(this.rows.map { it.key }.distinct().size == this.rows.size)
        require(this.rows.none { it.explicitlyEmpty && it.cards.isNotEmpty() })
    }
    /** Exact native flat index, accepted only for the currently published revision. */
    fun resolve(generation: Long, sequence: Long, index: Int): T? =
        if (this.generation == generation && this.sequence == sequence) targets.getOrNull(index) else null

    /** Legacy can compact or reorder Continue Watching. Never trust a flat
     * index in the live renderer. Ambiguous duplicates fail closed. */
    fun resolveIdentity(generation: Long, sequence: Long, row: String, id: String,
                        type: String, season: Int, episode: Int): T? {
        if (this.generation != generation || this.sequence != sequence) return null
        return rows.singleOrNull { it.key == row }?.cards?.singleOrNull {
            it.nativeId == id && it.type == type &&
                it.season.coerceIn(0,100000) == season && it.episode.coerceIn(0,100000) == episode
        }?.target
    }

    fun encode(): ByteArray {
        val bytes = ByteArrayOutputStream()
        DataOutputStream(bytes).use { out ->
            out.writeInt(0x524e4831)
            out.writeLong(generation)
            out.writeLong(sequence)
            out.writeInt(rows.size)
            out.writeInt(targets.size)
            rows.forEach { row ->
                require(validKey(row.key) && row.key.length <= 191)
                out.field(row.key, 191)
                out.field(row.title, 95)
                out.field(row.type, 15)
                out.writeInt(if (row.explicitlyEmpty) 1 else 0)
                out.writeInt(row.cards.size)
                row.cards.forEach { c ->
                    require(c.nativeId.isNotBlank() && c.type.isNotBlank())
                    require(c.nativeId.toByteArray(Charsets.UTF_8).size <= 63)
                    require(c.type.toByteArray(Charsets.UTF_8).size <= 7)
                    out.field(c.nativeId, 63)
                    out.field(c.type, 7)
                    out.field(c.title, 159)
                    out.field(c.genres, 159)
                    out.field(c.meta, 95)
                    out.field(c.synopsis, 899)
                    for (key in listOf(c.posterKey,c.backdropKey,c.logoKey)) {
                        require(key.isEmpty() || (validKey(key) && key.length <= 95))
                        out.field(key, 95)
                    }
                    out.field(c.episodeTitle, 119)
                    out.writeInt(c.rating.coerceIn(0,100))
                    out.writeInt(c.progress.coerceIn(0,100))
                    out.writeInt(c.season.coerceIn(0,100000))
                    out.writeInt(c.episode.coerceIn(0,100000))
                    out.writeInt(c.remainingMinutes.coerceIn(0,100000))
                }
            }
        }
        return bytes.toByteArray().also { require(it.size <= 16 * 1024 * 1024) }
    }

    companion object {
        private val keyPattern = Regex("[A-Za-z0-9_.-]+")
        internal fun validKey(key: String) = key != "." && key != ".." && keyPattern.matches(key)
        fun opaqueKey(value: String): String =
            MessageDigest.getInstance("SHA-256").digest(value.toByteArray(Charsets.UTF_8))
                .joinToString("") { "%02x".format(it.toInt() and 255) }
        fun nativeId(id: String): String =
            if (id.length <= 63 && id.matches(Regex("[A-Za-z0-9_:.-]+"))) id
            else "rb:" + opaqueKey(id).take(60)
    }
}

/** Never cut a UTF-8 codepoint, or pass embedded NUL to fixed C buffers. */
private fun DataOutputStream.field(value: String, maxBytes: Int) {
    val encoded = value.replace('\u0000', '\uFFFD').toByteArray(Charsets.UTF_8)
    var n = minOf(encoded.size, maxBytes)
    if (n < encoded.size) while (n > 0 && (encoded[n].toInt() and 0xc0) == 0x80) n--
    writeInt(n)
    write(encoded, 0, n)
}

/** Stale actions/snapshots cannot cross profile changes. The host must call
 * publish only after native commit succeeds, and clear before profile switch. */
internal class NativeSnapshotOwner<T> {
    private var active: NativeHomeSnapshot<T>? = null
    private var generation: Long = 0
    @Synchronized fun begin(generation: Long) {
        require(generation > this.generation)
        this.generation = generation
        active = null
    }
    @Synchronized fun publish(snapshot: NativeHomeSnapshot<T>): Boolean {
        if (snapshot.generation != generation || snapshot.sequence <= (active?.sequence ?: 0)) return false
        active = snapshot
        return true
    }
    @Synchronized fun resolve(generation: Long, sequence: Long, index: Int): T? =
        active?.resolve(generation,sequence,index)
}
