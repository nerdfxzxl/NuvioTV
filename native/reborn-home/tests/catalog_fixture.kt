package com.nuvio.tv.nativeui
import java.io.File

fun main(args: Array<String>) {
    val epoch=7L;val art=NativeArtworkTokens(epoch)
    val token=art.register("https://example.invalid/private?token=TEST_SECRET")
    val choices=art.registerChoices(listOf(NativeArtworkChoice("https://example.invalid/wide",true),NativeArtworkChoice("https://example.invalid/portrait")))
    check(art.choices(choices)?.first()?.accepts(200,300)==false)
    check(art.choices(choices)?.last()?.accepts(200,300)==true)
    val a=NativeCard(opaque("A"),"movie","First","detail-A",poster=token,titleFlags=3)
    val b=NativeCard(opaque("B"),"series","Second","detail-B",poster=token,season=1,episode=2)
    val row=NativeRow(opaque("catalog"),"Trending","trending",NativeRowKind.CATALOG,"catalog-target",listOf(a,b,a,b,a),style=NativeStyle(0,List(20){if(it==19)1200 else 1000}),viewAll=true)
    val cw=NativeRow("continue_watching","Continue Watching","",NativeRowKind.CONTINUE,"history",listOf(b.copy(remainingMinutes=42,ratingTenths=84,progress=30)))
    val loading=NativeRow<String,String>(opaque("loading"),"Loading","",NativeRowKind.LOADING,"lazy",emptyList())
    val folder=NativeRow(opaque("folder"),"Folders","",NativeRowKind.FOLDER,"folder-row",listOf(a),shape=1)
    val stream=a.copy(type="folder",target="stream-folder")
    val channel=a.copy(type="channel",target="channel-target")
    val snapshot=NativeSnapshot(epoch,1,listOf(cw,row,loading,folder),listOf(a),art,streaming=listOf(stream),guideState=2,guide=listOf(channel),stats=NativeStats(2,"December 2026",3,4,2,1,listOf(7),listOf("Recent")),resumeRow=0,resumeCol=0)
    val wire=snapshot.encode()
    check(!wire.toString(Charsets.UTF_8).contains("TEST_SECRET"))
    val owner=NativeSnapshotOwner<String,String>();owner.begin(epoch)
    check(owner.offer(snapshot));check(owner.resolve(NativeAction(epoch,1,NativeActionKind.OPEN,1,0))==null)
    check(owner.acknowledge(epoch,1))
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.OPEN,1,1))==NativeResolved.Card("detail-B"))
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.SEE_ALL,1,5))==NativeResolved.Row("catalog-target"))
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.LOAD,2,-1))==NativeResolved.Row("lazy"))
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.HERO,-1,0))==NativeResolved.Card("detail-A"))
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.TITLE_LIBRARY,-1,0))==NativeResolved.Card("detail-A"))
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.TITLE_WATCHED,-1,1))==null)
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.STYLE_APPLY,-1,0))==null)
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.FOLDER,-2,0))==NativeResolved.Card("stream-folder"))
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.OPEN,-2,0))==null)
    check(snapshot.restore(row.key,a.id,0).streaming.size==1)
    check(snapshot.restore(row.key,a.id,0).guide.size==1)
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.OPEN,-3,0))==NativeResolved.Card("channel-target"))
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.FOLDER,-3,0))==null)
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.TITLE_LIBRARY,1,0))==NativeResolved.Card("detail-A"))
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.TITLE_WATCHED,0,0))==null)
    check(owner.artwork(epoch,1,token)?.contains("TEST_SECRET")==true)
    owner.begin(8)
    check(owner.resolve(NativeAction(epoch,1,NativeActionKind.OPEN,1,0))==null)
    check(owner.artwork(epoch,1,token)==null)
    check(NativeStyle.decode(NativeStyle(19,List(20){1000+it}).encode()).size==1019)
    File(args[0]).writeBytes(wire)
    // Real host publications: pending then confirmed title changes, followed
    // by a catalog reorder while the same poster's menu is still active.
    fun revision(rev:Long,flags:Int,reorder:Boolean) {
        val updated=a.copy(titleFlags=flags)
        val cards=(if(reorder) listOf(b,a,a,b,a) else row.cards).map { if(it.id==a.id) updated else it }
        val next=NativeSnapshot(epoch,rev,listOf(cw,row.copy(cards=cards),loading,folder),listOf(updated),art,
            streaming=snapshot.streaming,guideState=snapshot.guideState,guide=snapshot.guide,stats=snapshot.stats,resumeRow=0,resumeCol=0)
        File(args[0]+".rev"+rev).writeBytes(next.encode())
    }
    revision(2,3 or 16 or 32,false)
    revision(3,7,false)
    revision(4,3 or 16 or 32,true)
    revision(5,7,true)
    println("PASS Kotlin wire, target resolution, artwork and profile isolation")
}
