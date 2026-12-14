package com.nuvio.tv.nativeui

import com.nuvio.tv.domain.model.*
import com.nuvio.tv.ui.screens.home.*
import org.junit.Assert.*
import org.junit.Test

class NativeHomeProjectionTest {
    @Test fun projectsActualHomeModelsWithoutProviderUrls() {
        val url="https://example.invalid/image?token=secret-value"
        val item=MetaPreview(id="tt123",type=ContentType.MOVIE,name="Example",poster=url,
            posterShape=PosterShape.POSTER,background=url,logo=null,description="Synopsis",
            releaseInfo="2026",imdbRating=8f,genres=listOf("Drama"))
        val catalog=CatalogRow("addon","Addon","https://example.invalid/private-token","trending","Trending",
            ContentType.MOVIE,items=listOf(item,item))
        val folder=CollectionFolder("folder","Folder",coverImageUrl=url)
        val collection=Collection("collection","Collections",folders=listOf(folder))
        val loading=HomeRow.PlaceholderCatalog("lazy","stable-lazy","addon","Addon",
            "https://example.invalid/private-token","later","Later","movie","Later")
        val state=HomeUiState(homeRows=listOf(HomeRow.Catalog(catalog),HomeRow.CollectionRow(collection),loading),
            heroItems=listOf(item),heroSectionEnabled=true)
        val snapshot=projectNativeHome(state,4,9)
        assertEquals(3,snapshot.rows.size)
        assertNotEquals(snapshot.rows[0].cards[0].id,snapshot.rows[0].cards[1].id)
        assertEquals(NativeRowKind.FOLDER,snapshot.rows[1].kind)
        assertEquals(NativeRowKind.LOADING,snapshot.rows[2].kind)
        assertEquals(1,snapshot.heroes.size)
        val wire=snapshot.encode().toString(Charsets.UTF_8)
        assertFalse(wire.contains("secret-value"));assertFalse(wire.contains("private-token"))
        val action=NativeAction(4,9,NativeActionKind.OPEN,0,1)
        assertEquals(NativeResolved.Card(NativeTarget.Title(item,catalog.addonBaseUrl)),snapshot.resolve(action))
        assertNull(snapshot.resolve(action.copy(revision=8)))
        assertEquals(url,snapshot.artwork.resolve(snapshot.rows[0].cards[0].poster))
    }
    @Test fun fakeCatalogEntriesBecomeNonInteractiveLoadingRows(){
        val item=MetaPreview(id="__placeholder_addon_movie_later_0",type=ContentType.MOVIE,name=" ",
            poster=null,posterShape=PosterShape.POSTER,background=null,logo=null,description=null,
            releaseInfo=null,imdbRating=null,genres=emptyList())
        val catalog=CatalogRow("addon","Addon","https://example.invalid","later","Later",ContentType.MOVIE,items=listOf(item),isLoading=true,hasMore=false)
        val snapshot=projectNativeHome(HomeUiState(homeRows=listOf(HomeRow.Catalog(catalog)),heroItems=listOf(item),heroSectionEnabled=true),1,1)
        assertEquals(NativeRowKind.LOADING,snapshot.rows.single().kind)
        assertTrue(snapshot.rows.single().cards.isEmpty());assertTrue(snapshot.heroes.isEmpty())
        assertEquals(NativeResolved.Row(NativeRowTarget.Loading("addon_movie_later")),snapshot.resolve(NativeAction(1,1,NativeActionKind.LOAD,0,-1)))
        assertNull(snapshot.resolve(NativeAction(1,1,NativeActionKind.OPEN,0,0)))
    }
    @Test fun landscapeArtworkUsesActualBackgroundBeforePortrait(){
        val poster="https://example.invalid/poster.jpg"
        val wide="https://example.invalid/wide.jpg"
        val item=MetaPreview(id="tt123",type=ContentType.MOVIE,name="Example",poster=poster,
            posterShape=PosterShape.POSTER,background=poster,logo=null,description=null,
            releaseInfo=null,imdbRating=null,genres=emptyList())
        val state=HomeUiState(heroSectionEnabled=true,heroItems=listOf(item,item.copy(id="tt456",landscapePoster=wide),item.copy(id="custom")))
        val snap=projectNativeHome(state,1,1)
        assertEquals("https://images.metahub.space/background/medium/tt123/img",snap.artwork.resolve(snap.heroes[0].backdrop))
        assertEquals(wide,snap.artwork.resolve(snap.heroes[1].backdrop))
        assertEquals(poster,snap.artwork.resolve(snap.heroes[2].backdrop))
    }
    @Test fun collectionCoverAndBannerUseLegacyGroupFallback(){
        val cover="https://example.invalid/group.jpg"
        val group=Collection("g","Genres",backdropImageUrl=cover,folders=listOf(CollectionFolder("f","Drama")))
        val streaming=Collection("s","Streaming",backdropImageUrl=cover,folders=listOf(CollectionFolder("n","Netflix")))
        val snapshot=projectNativeHome(HomeUiState(homeRows=listOf(HomeRow.CollectionRow(group),HomeRow.CollectionRow(streaming))),1,1)
        assertEquals(1,snapshot.rows.size)
        assertEquals(1,snapshot.streaming.size)
        assertEquals(cover,snapshot.artwork.resolve(snapshot.rows[0].cards[0].poster))
        assertEquals(cover,snapshot.artwork.resolve(snapshot.streaming[0].backdrop))
        assertEquals(NativeResolved.Card(NativeTarget.Folder("s","n")),snapshot.resolve(NativeAction(1,1,NativeActionKind.FOLDER,-2,0)))
    }
    @Test fun monthlyStatsUseOnlyRecordedHistory(){
        val month=java.util.Calendar.getInstance().apply {set(2026,11,12,12,0,0);set(java.util.Calendar.MILLISECOND,0)}
        val now=month.timeInMillis
        val movie=WatchedItem("m","movie","Movie",watchedAt=now)
        val episode=WatchedItem("s","series","Show",1,1,now)
        val old=movie.copy(contentId="old",watchedAt=now-45L*86400000)
        val stats=nativeMonthlyStats(listOf(movie,movie,episode,episode.copy(episode=2),old),now)
        assertEquals(1,stats.movies);assertEquals(2,stats.episodes);assertEquals(1,stats.shows);assertEquals(1,stats.activeDays)
        assertEquals(31,stats.days.size);assertEquals(3,stats.days[11])
    }
    @Test fun artworkCandidatesRejectPortraitAndRetainOriginal(){
        val poster="https://example.invalid/rating.jpg"
        val raw="https://example.invalid/original.jpg"
        val wide="https://example.invalid/wide.jpg"
        val item=MetaPreview(id="tt123",type=ContentType.MOVIE,name="Example",poster=poster,
            posterShape=PosterShape.POSTER,background=wide,logo=null,description=null,
            releaseInfo=null,imdbRating=null,genres=emptyList(),rawPosterUrl=raw)
        val snap=projectNativeHome(HomeUiState(heroSectionEnabled=true,heroItems=listOf(item)),1,1)
        val choices=snap.artwork.choices(snap.heroes[0].backdrop)!!
        assertEquals(wide,choices[0].url);assertFalse(choices[0].accepts(300,450))
        assertEquals("https://images.metahub.space/background/medium/tt123/img",choices[1].url)
        assertTrue(choices.last().accepts(300,450))
        assertEquals(listOf(poster,raw,wide),snap.artwork.choices(snap.heroes[0].poster)!!.map { it.url })
    }
    @Test fun latestIndianAndMalayalamOnlyPreferSeparateArtwork(){
        val poster="https://example.invalid/stamped.jpg"
        val raw="https://example.invalid/raw.jpg"
        val backdrop="https://example.invalid/background.jpg"
        val item=MetaPreview(id="tmdb:123",imdbId="tt123",type=ContentType.MOVIE,name="Example",
            poster=poster,rawPosterUrl=raw,posterShape=PosterShape.POSTER,background=backdrop,
            logo=null,description=null,releaseInfo=null,imdbRating=null,genres=emptyList())
        fun row(id:String,name:String)=HomeRow.Catalog(CatalogRow("addon","Addon","https://example.invalid",id,name,ContentType.MOVIE,items=listOf(item)))
        val snap=projectNativeHome(HomeUiState(homeRows=listOf(row("ml","Latest Malayalam - Movies"),row("in","Latest Indian"),row("other","Trending"))),1,1)
        for(r in snap.rows.take(2)){
            val c=r.cards.single()
            assertEquals("https://images.metahub.space/poster/medium/tt123/img",snap.artwork.resolve(c.poster))
            assertEquals("https://images.metahub.space/background/medium/tt123/img",snap.artwork.resolve(c.backdrop))
            assertEquals("https://images.metahub.space/logo/medium/tt123/img",snap.artwork.resolve(c.logo))
            assertTrue(snap.artwork.choices(c.poster)!!.any { it.url==raw })
        }
        val other=snap.rows.last().cards.single()
        assertEquals(poster,snap.artwork.resolve(other.poster))
        assertEquals(backdrop,snap.artwork.resolve(other.backdrop))
        assertTrue(other.logo.isEmpty())
    }
    @Test fun confirmedReturnBridgesMetadataWithoutReplacingNewerHistory(){
        fun p(watched:Long,position:Long)=WatchProgress("m","movie","Movie",null,null,null,"m",null,null,null,position,3600000,watched)
        val stale=ContinueWatchingItem.InProgress(p(100,600000),episodeDescription="Metadata")
        val fresh=p(200,1200000)
        assertEquals(fresh,(mergeNativeReturnProgress(listOf(stale),fresh).single() as ContinueWatchingItem.InProgress).progress)
        assertEquals("Metadata",(mergeNativeReturnProgress(listOf(stale),fresh).single() as ContinueWatchingItem.InProgress).episodeDescription)
        assertEquals(listOf(stale),mergeNativeReturnProgress(listOf(stale),p(50,100000)))
        assertEquals(1,mergeNativeReturnProgress(emptyList(),fresh).size)
        assertTrue(mergeNativeReturnProgress(emptyList(),p(300,3600000)).isEmpty())
    }
    @Test fun playbackReturnRequiresMatchingRecentProgress(){
        val item=ContinueWatchingItem.InProgress(WatchProgress("movie1","movie","Movie",null,null,null,"movie1",null,null,null,1200000,3600000,20000))
        val state=HomeUiState(continueWatchingEnabled=true,continueWatchingItems=listOf(item))
        val n=NativePlaybackReturn(1,"movie1","movie",10000,21000)
        val snap=projectNativeHome(state,1,1,extras=NativeHomeExtras(resume=n))
        assertEquals(0,snap.resumeRow);assertEquals(0,snap.resumeCol)
        assertEquals(-1,projectNativeHome(state,1,2,extras=NativeHomeExtras(resume=n.copy(id="other"))).resumeRow)
        assertEquals(-1,projectNativeHome(state,1,3,extras=NativeHomeExtras(resume=n.copy(started=50000,returned=60000))).resumeRow)
    }
    @Test fun latestPausedMovieIsFirstAndDuplicateKeepsNewestProgress(){
        fun progress(id:String,watched:Long,position:Long)=ContinueWatchingItem.InProgress(
            WatchProgress(id,"movie",id,null,null,null,id,null,null,null,position,3600000,watched))
        val older=progress("old",100,600000)
        val stale=progress("new",50,120000)
        val newest=progress("new",200,1080000)
        val state=HomeUiState(continueWatchingEnabled=true,continueWatchingItems=listOf(older,stale,newest))
        val cards=projectNativeHome(state,1,1).rows.first().cards
        assertEquals(listOf("new","old"),cards.map { it.title })
        assertEquals(30,cards.first().progress)
        assertEquals(42,cards.first().remainingMinutes)
    }
}
