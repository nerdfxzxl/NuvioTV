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
}
