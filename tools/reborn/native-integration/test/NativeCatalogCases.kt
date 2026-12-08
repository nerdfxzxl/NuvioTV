package com.nuvio.tv.nativeui

fun main(args: Array<String>) {
    System.load(args[0])
    val longId = "provider:" + "x".repeat(150)
    val title = "🎬".repeat(100)
    val card = NativeHomeCard(
        nativeId=NativeHomeSnapshot.nativeId(longId), type="series",title=title,
        posterKey="poster-1.jpg", rating=84, progress=42, season=3, episode=5,
        target=longId
    )
    val row = NativeHomeRow("continue_watching","Continue Watching","series",cards=listOf(card))
    val snapshot = NativeHomeSnapshot(3,9,listOf(row,NativeHomeRow("pending","Pending","movie",cards=emptyList())))
    val packet = snapshot.encode()
    check(LegacyNativeBridge.nativeInspectCatalog(packet).contentEquals(intArrayOf(2,1,42,84,156,63)))
    check(snapshot.resolve(3,9,0)==longId && snapshot.resolve(3,8,0)==null)
    check(LegacyNativeBridge.nativeBeginCatalog(3))
    check(LegacyNativeBridge.nativeSubmitCatalog(packet,"/fixture-cache"))
    check(!LegacyNativeBridge.nativeSubmitCatalog(packet,"/fixture-cache"))
    check(LegacyNativeBridge.nativeAppliedCatalog().contentEquals(longArrayOf(3,0)))
    check(LegacyNativeBridge.nativeBeginCatalog(4))
    check(!LegacyNativeBridge.nativeSubmitCatalog(packet,"/fixture-cache"))
    check(LegacyNativeBridge.nativeAppliedCatalog().contentEquals(longArrayOf(4,0)))
    check(snapshot.resolveIdentity(3,9,"continue_watching",card.nativeId,"series",3,5)==longId)
    check(snapshot.resolveIdentity(3,9,"wrong-row",card.nativeId,"series",3,5)==null)
    check(snapshot.resolveIdentity(3,8,"continue_watching",card.nativeId,"series",3,5)==null)
    check(snapshot.resolveIdentity(3,9,"continue_watching",card.nativeId,"series",3,6)==null)
    val duplicate = NativeHomeSnapshot(3,9,listOf(row.copy(cards=listOf(card,card))))
    check(duplicate.resolveIdentity(3,9,"continue_watching",card.nativeId,"series",3,5)==null)
    val registry = NativeHomeArtworkRegistry(3)
    val url = "https://example.org/poster?private=token"
    val key = registry.register(url)
    check(key.length==64 && !key.contains("private"))
    check(registry.resolve(NativeHomeArtworkRegistry.PREFIX+key)==url)
    check(registry.resolve(url)==null)
    check(registry.resolve(NativeHomeArtworkRegistry.PREFIX+"../secret")==null)
    check(registry.register("file:///secret").isEmpty())
    check(NativeHomeArtworkRegistry(4).register(url)!=key)
    check(LegacyNativeBridge.nativeInspectCatalog(packet).size==6)
    registry.clear()
    check(registry.resolve(NativeHomeArtworkRegistry.PREFIX+key)==null)
    val owner = NativeSnapshotOwner<String>()
    owner.begin(3); check(owner.publish(snapshot)); check(!owner.publish(snapshot))
    check(owner.resolve(3,9,0)==longId)
    owner.begin(4); check(owner.resolve(3,9,0)==null && !owner.publish(snapshot))
    fun rejects(p: ByteArray) {
        try { LegacyNativeBridge.nativeInspectCatalog(p); error("Invalid packet accepted") }
        catch (_: IllegalArgumentException) {}
    }
    rejects(packet.copyOf(packet.size-1))
    rejects(packet + byteArrayOf(0))
    rejects(packet.copyOf().also { it[0]=0 })
    rejects(packet.copyOf().also { it[24]=127 })
    val unsafe = packet.copyOf()
    val marker = "poster-1.jpg".toByteArray()
    val offset = unsafe.indices.first { at -> at+marker.size<=unsafe.size &&
        marker.indices.all { unsafe[at+it]==marker[it] } }
    unsafe[offset] = '/'.code.toByte(); rejects(unsafe)
    check(runCatching { NativeHomeSnapshot(3,9,listOf(row.copy(cards=listOf(card.copy(posterKey="../secret"))))).encode() }.isFailure)
    check(runCatching { NativeHomeSnapshot(3,9,listOf(row,row)) }.isFailure)
    check(LegacyNativeBridge.nativeInspectCatalog(NativeHomeSnapshot<String>(4,1,emptyList()).encode()).contentEquals(IntArray(6)))
    println("Native catalog wire: UTF-8, identity, ownership, limits, invalid packets passed")
}
