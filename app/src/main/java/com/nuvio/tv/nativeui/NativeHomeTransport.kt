package com.nuvio.tv.nativeui

import java.io.ByteArrayOutputStream
import java.io.DataOutputStream
import java.security.MessageDigest

// Wire version RBH9. Native receives all per-style sizes. Native receives only presentation data and opaque tokens.
internal const val MAX_NATIVE_ROWS = 248
internal const val MAX_NATIVE_ITEMS = 10000
internal const val MAX_NATIVE_WIRE = 16 * 1024 * 1024
internal fun opaque(value: String): String {
    val hash = MessageDigest.getInstance("SHA-256").digest(value.toByteArray(Charsets.UTF_8))
    val hex = "0123456789abcdef"
    return String(CharArray(64) { i ->
        val byte = hash[i / 2].toInt() and 255
        hex[if (i % 2 == 0) byte ushr 4 else byte and 15]
    })
}
internal fun validToken(value: String) = value.length == 64 && value.all { it in '0'..'9' || it in 'a'..'f' }

internal data class NativeStyle(val selected: Int = 0, val sizes: List<Int> = List(20) { 1000 }) {
    init { require(selected in 0..19 && sizes.size == 20 && sizes.all { it in 500..2700 }) }
    val size: Int get() = sizes[selected]
    fun encode() = (listOf(selected) + sizes).joinToString("|")
    // Keep the original wire IDs and per-style slots. Only migrate the selected
    // obsolete variant, preserving its effective Legacy size factor.
    fun migrateSpotlight(): NativeStyle {
        if (selected != 9 && selected != 10) return this
        val migrated = sizes.toMutableList()
        val factor = if (selected == 9) 125 else 150
        migrated[6] = ((size * factor + 50) / 100).coerceIn(500, 2500)
        return copy(selected = 6, sizes = migrated)
    }
    companion object {
        fun decode(raw: String?): NativeStyle {
            val values = raw?.split('|')?.mapNotNull { it.toIntOrNull() } ?: return NativeStyle()
            return if (values.size == 21 && values[0] in 0..19 && values.drop(1).all { it in 500..2700 })
                NativeStyle(values[0], values.drop(1)).migrateSpotlight() else NativeStyle()
        }
    }
}

/** Candidate lists remain in the host; the wire carries only opaque keys.
 * A landscape candidate may reject an image that decodes as a portrait. */
internal data class NativeArtworkChoice(val url:String,val landscape:Boolean=false) {
    fun accepts(w:Int,h:Int):Boolean = w>0&&h>0&&(!landscape||w>=h)
}
internal class NativeArtworkTokens(private val epoch: Long) {
    private val urls = LinkedHashMap<String, List<NativeArtworkChoice>>()
    fun register(url: String?): String = registerChoices(listOfNotNull(url?.let { NativeArtworkChoice(it) }))
    fun registerChoices(choices:List<NativeArtworkChoice>):String {
        val valid=choices.filter { it.url.isNotBlank()&&it.url.length<=16384&&
            (it.url.startsWith("https://",true)||it.url.startsWith("http://",true)) }.distinct().take(6)
        if(valid.isEmpty())return ""
        val key=if(valid.size==1&&!valid[0].landscape)opaque("$epoch:${valid[0].url}")
            else opaque("$epoch:choices:"+valid.joinToString("|"){ "${it.landscape}:${it.url.length}:${it.url}" })
        if(urls.size>=31200&&key !in urls)return ""
        urls[key]=valid
        return key
    }
    fun choices(key:String):List<NativeArtworkChoice>? = if(validToken(key))urls[key] else null
    fun resolve(key:String):String?=choices(key)?.firstOrNull()?.url
}
internal enum class NativeRowKind { CATALOG, CONTINUE, UPCOMING, FOLDER, LOADING }
internal enum class NativeActionKind(val wire: Int) {
    OPEN(1), LONG(2), FOCUS(3), LOAD(4), MORE(5), HERO(6), FOLDER(7), CONTINUE(8), SEE_ALL(9), STYLE(10), HOST(11), PREVIEW(12), STYLE_APPLY(13), CW_OPTION(14), TITLE_LIBRARY(15), TITLE_WATCHED(16), TITLE_REFRESH(17)
}
internal data class NativeAction(val epoch: Long, val revision: Long, val kind: NativeActionKind, val row: Int, val col: Int)
internal data class NativeCard<T>(
    val id: String, val type: String, val title: String, val target: T,
    val poster: String = "", val backdrop: String = "", val logo: String = "",
    val meta: String = "", val synopsis: String = "", val progress: Int = 0,
    val season: Int = 0, val episode: Int = 0,
    val remainingMinutes:Int=0,val ratingTenths:Int=0,val nextUp:Boolean=false,val airLabel:String="",val titleFlags:Int=0
)
internal data class NativeRow<T, R>(
    val key: String, val title: String, val catalogId: String, val kind: NativeRowKind,
    val target: R, val cards: List<NativeCard<T>>, val style: NativeStyle = NativeStyle(),
    val shape: Int = 0, val viewAll: Boolean = false
)
internal sealed interface NativeResolved<out T, out R> {
    data class Card<T>(val target: T) : NativeResolved<T, Nothing>
    data class Row<R>(val target: R) : NativeResolved<Nothing, R>
}
internal data class NativeStats(
    val state:Int=0,val month:String="",val movies:Int=0,val episodes:Int=0,val shows:Int=0,
    val activeDays:Int=0,val days:List<Int> = emptyList(),val recent:List<String> = emptyList()
)
internal class NativeSnapshot<T,R>(
    val epoch: Long, val revision: Long, rows: List<NativeRow<T,R>>,
    heroes: List<NativeCard<T>>, val artwork: NativeArtworkTokens,
    val restoreRow: Int = -1, val restoreCol: Int = -1,
    streaming: List<NativeCard<T>> = emptyList(),
    val guideState:Int=0,guide:List<NativeCard<T>> = emptyList(),val stats:NativeStats=NativeStats(),val resumeRow:Int=-1,val resumeCol:Int=-1
) {
    val rows = rows.map { it.copy(cards = it.cards.toList(), style = it.style.copy(sizes = it.style.sizes.toList())) }
    val heroes = heroes.toList()
    val streaming = streaming.toList()
    val guide=guide.toList()
    init {
        require(epoch > 0 && revision > 0 && this.rows.size <= MAX_NATIVE_ROWS && heroes.size <= 6)
        require(this.rows.sumOf { it.cards.size } + this.streaming.size <= MAX_NATIVE_ITEMS)
        require(this.rows.map { it.key }.distinct().size == this.rows.size)
        require(guideState in 0..4 && this.guide.size<=384 && stats.state in 0..3 && stats.days.size<=31 && stats.recent.size<=5)
        require((resumeRow==-1&&resumeCol==-1)||(this.rows.getOrNull(resumeRow)?.let { it.kind==NativeRowKind.CONTINUE&&(it.cards.getOrNull(resumeCol)?.progress?:0) in 1..98 }==true))
        require(stats.activeDays in 0..31)
        require((restoreRow == -1 && restoreCol == -1) || this.rows.getOrNull(restoreRow)?.cards?.getOrNull(restoreCol) != null)
    }
    fun restore(rowKey: String?, cardKey: String?, fallback: Int): NativeSnapshot<T,R> {
        if(rowKey==null)return this
        val row=rows.indexOfFirst { it.key==rowKey&&it.cards.isNotEmpty() }
        if(row<0)return this
        val col=rows[row].cards.indexOfFirst { it.id==cardKey }.takeIf { it>=0 }
            ?: fallback.coerceIn(0,rows[row].cards.lastIndex)
        return NativeSnapshot(epoch,revision,rows,heroes,artwork,row,col,streaming,guideState,guide,stats,resumeRow,resumeCol)
    }
    fun resolve(a: NativeAction): NativeResolved<T,R>? {
        if (a.epoch != epoch || a.revision != revision) return null
        if(a.row==-1)return if(a.kind in listOf(NativeActionKind.HERO,NativeActionKind.FOCUS,NativeActionKind.TITLE_LIBRARY,NativeActionKind.TITLE_WATCHED,NativeActionKind.TITLE_REFRESH))heroes.getOrNull(a.col)?.let { NativeResolved.Card(it.target) } else null
        if(a.kind==NativeActionKind.HERO)return null
        if(a.row == -2) return if(a.kind == NativeActionKind.FOLDER) streaming.getOrNull(a.col)?.let { NativeResolved.Card(it.target) } else null
        if(a.row == -3)return if(a.kind==NativeActionKind.OPEN)guide.getOrNull(a.col)?.let { NativeResolved.Card(it.target) } else null
        val row = rows.getOrNull(a.row) ?: return null
        return when (a.kind) {
            NativeActionKind.LOAD -> if (row.kind == NativeRowKind.LOADING && a.col == -1) NativeResolved.Row(row.target) else null
            NativeActionKind.MORE -> if (row.kind == NativeRowKind.CATALOG && a.col == -1) NativeResolved.Row(row.target) else null
            NativeActionKind.SEE_ALL -> if ((row.viewAll || row.kind==NativeRowKind.CATALOG) && a.col == row.cards.size) NativeResolved.Row(row.target) else null
            NativeActionKind.FOLDER -> if (row.kind == NativeRowKind.FOLDER) row.cards.getOrNull(a.col)?.let { NativeResolved.Card(it.target) } else null
            NativeActionKind.CONTINUE -> if (row.kind in listOf(NativeRowKind.CONTINUE,NativeRowKind.UPCOMING)) row.cards.getOrNull(a.col)?.let { NativeResolved.Card(it.target) } else null
            NativeActionKind.TITLE_LIBRARY,NativeActionKind.TITLE_WATCHED,NativeActionKind.TITLE_REFRESH ->
                if(row.kind==NativeRowKind.CATALOG)row.cards.getOrNull(a.col)?.let { NativeResolved.Card(it.target) } else null
            else -> row.cards.getOrNull(a.col)?.let { NativeResolved.Card(it.target) }
        }
    }
    fun encode(): ByteArray {
        val bytes = ByteArrayOutputStream()
        DataOutputStream(bytes).use { out ->
            out.writeInt(0x52424839)
            out.writeLong(epoch);out.writeLong(revision)
            out.writeInt(rows.size);out.writeInt(rows.sumOf { it.cards.size });out.writeInt(heroes.size)
            out.writeInt(restoreRow+1);out.writeInt(restoreCol+1)
            fun card(c: NativeCard<T>) {
                require(validToken(c.id) && c.type.isNotBlank())
                out.field(c.id,64);out.field(c.type,64);out.field(c.title,512)
                for (key in listOf(c.poster,c.backdrop,c.logo)) {
                    require(key.isEmpty() || validToken(key));out.field(key,64)
                }
                out.field(c.meta,512);out.field(c.synopsis,2048)
                out.writeInt(c.progress.coerceIn(0,100));out.writeInt(c.season.coerceIn(0,100000));out.writeInt(c.episode.coerceIn(0,100000))
                out.writeInt(c.remainingMinutes.coerceIn(0,100000));out.writeInt(c.ratingTenths.coerceIn(0,100))
                out.writeInt(if(c.nextUp)1 else 0);out.field(c.airLabel,128);out.writeInt(c.titleFlags.coerceIn(0,63))
                require(bytes.size() <= MAX_NATIVE_WIRE)
            }
            rows.forEach { row ->
                require(validToken(row.key) || row.key == "continue_watching" || row.key == "upcoming_section")
                out.field(row.key,64);out.field(row.title,512);out.field(row.catalogId,128)
                out.writeInt(row.kind.ordinal);out.writeInt(row.style.selected);out.writeInt(row.style.size)
                out.writeInt(row.shape);out.writeInt(if(row.viewAll) 1 else 0);out.writeInt(row.cards.size)
                row.style.sizes.forEach(out::writeInt)
                row.cards.forEach(::card)
            }
            heroes.forEach(::card)
            out.writeInt(streaming.size);streaming.forEach(::card)
            out.writeInt(guideState);out.writeInt(guide.size);guide.forEach(::card)
            out.writeInt(stats.state);out.field(stats.month,128)
            listOf(stats.movies,stats.episodes,stats.shows,stats.activeDays).forEach { out.writeInt(it.coerceIn(0,10000000)) }
            out.writeInt(stats.days.size);stats.days.forEach { out.writeInt(it.coerceIn(0,10000000)) }
            out.writeInt(stats.recent.size);stats.recent.forEach { out.field(it,512) }
            out.writeInt(resumeRow+1);out.writeInt(resumeCol+1)
        }
        return bytes.toByteArray().also { require(it.size <= MAX_NATIVE_WIRE) }
    }
}
private fun DataOutputStream.field(value: String, max: Int) {
    val b = value.replace('\u0000','\uFFFD').toByteArray(Charsets.UTF_8)
    var n = minOf(b.size,max)
    if(n<b.size) while(n>0 && (b[n].toInt() and 0xc0)==0x80) n--
    writeInt(n);write(b,0,n)
}

/** One pending plus one acknowledged snapshot. Native never resolves actions
 * against a newer unpublished revision. Switching profile immediately revokes both. */
internal class NativeSnapshotOwner<T,R> {
    private var epoch = 0L
    private var active: NativeSnapshot<T,R>? = null
    private var pending: NativeSnapshot<T,R>? = null
    @Synchronized fun begin(next: Long) {
        require(next > epoch);epoch = next;active = null;pending = null
    }
    @Synchronized fun offer(s: NativeSnapshot<T,R>): Boolean {
        if(s.epoch!=epoch || s.revision<=maxOf(active?.revision?:0L,pending?.revision?:0L)) return false
        pending=s;return true
    }
    @Synchronized fun acknowledge(e: Long,r: Long): Boolean {
        val p=pending ?: return false
        if(e!=epoch || p.revision!=r) return false
        active=p;pending=null;return true
    }
    @Synchronized fun resolve(a: NativeAction) = active?.resolve(a)
    @Synchronized fun activeRow(a: NativeAction): NativeRow<T,R>? {
        val s=active ?: return null
        return if(s.epoch==a.epoch && s.revision==a.revision) s.rows.getOrNull(a.row) else null
    }
    @Synchronized fun activeCard(a:NativeAction):NativeCard<T>? {
        val s=active?:return null
        if(s.epoch!=a.epoch||s.revision!=a.revision)return null
        return if(a.row==-1)s.heroes.getOrNull(a.col) else s.rows.getOrNull(a.row)?.cards?.getOrNull(a.col)
    }
    @Synchronized fun accepts(a: NativeAction): Boolean = active?.let { it.epoch==a.epoch && it.revision==a.revision }==true
    @Synchronized fun artwork(e: Long,r: Long,key: String): String? = artworkChoices(e,r,key)?.firstOrNull()?.url
    @Synchronized fun artworkChoices(e: Long,r: Long,key: String): List<NativeArtworkChoice>? {
        if (e != epoch) return null
        // Artwork tokens are stable inside an epoch. A worker may finish after
        // a newer catalogue revision was acknowledged, but never across profiles.
        return listOfNotNull(active,pending).firstNotNullOfOrNull { s ->
            if(s.epoch==e && s.revision>=r) s.artwork.choices(key) else null
        }
    }
}
