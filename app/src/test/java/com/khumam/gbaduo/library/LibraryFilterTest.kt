package com.khumam.gbaduo.library

import org.junit.Assert.assertEquals
import org.junit.Test

class LibraryFilterTest {
    private fun rom(name: String, code: String, p: Platform) = RomEntry(null, name, name, code, p)

    private val gba = rom("a", "BPRE", Platform.GBA)
    private val gbc = rom("b", "AAAA", Platform.GBC)
    private val gb = rom("c", "CCCC", Platform.GB)
    private val entries = listOf(gba, gbc, gb)
    private val of = LibraryFilter::OfPlatform

    @Test fun forwardCyclesAllGbaGbcGb() {
        var f: LibraryFilter = LibraryFilter.All
        val seen = mutableListOf<LibraryFilter>()
        repeat(5) { f = ShelfFilter.cycle(f, entries, 1); seen += f }
        assertEquals(
            listOf(of(Platform.GBA), of(Platform.GBC), of(Platform.GB), LibraryFilter.All, of(Platform.GBA)),
            seen,
        )
    }

    @Test fun backwardWrapsFromAllToGb() {
        assertEquals(of(Platform.GB), ShelfFilter.cycle(LibraryFilter.All, entries, -1))
    }

    @Test fun skipsPlatformsWithoutGames() {
        val gbaGb = listOf(gba, gb)
        assertEquals(of(Platform.GB), ShelfFilter.cycle(of(Platform.GBA), gbaGb, 1))
    }

    @Test fun staleFilterFallsBackToAll() {
        assertEquals(LibraryFilter.All, ShelfFilter.valid(of(Platform.GBC), listOf(gba)))
        assertEquals(of(Platform.GBC), ShelfFilter.valid(of(Platform.GBC), entries))
    }

    @Test fun idsRoundTrip() {
        for (f in listOf(LibraryFilter.All, of(Platform.GBC))) assertEquals(f, LibraryFilter.byId(f.id))
        assertEquals(LibraryFilter.All, LibraryFilter.byId("junk"))
    }

    /** The Packs filter is gone; a shelf saved on it opens on all games. */
    @Test fun oldPacksFilterOpensAll() {
        assertEquals(LibraryFilter.All, LibraryFilter.byId("packs"))
    }

    @Test fun recentListsPlayedGamesNewestFirstAndFavoritesTheMarkedOnes() {
        val marks = GameMarks(favorites = setOf("c"), played = mapOf("a" to 100L, "b" to 200L))
        assertEquals(listOf(gbc, gba), ShelfFilter.apply(entries, LibraryFilter.Recent, marks))
        assertEquals(listOf(gb), ShelfFilter.apply(entries, LibraryFilter.Favorites, marks))
    }

    @Test fun cycleSkipsEmptyRecentAndFavoritesButVisitsThemWhenSet() {
        assertEquals(of(Platform.GBA), ShelfFilter.cycle(LibraryFilter.All, entries, 1))
        val marks = GameMarks(favorites = setOf("a"), played = mapOf("a" to 1L))
        assertEquals(LibraryFilter.Recent, ShelfFilter.cycle(LibraryFilter.All, entries, 1, marks))
        assertEquals(LibraryFilter.Favorites, ShelfFilter.cycle(LibraryFilter.Recent, entries, 1, marks))
        assertEquals(LibraryFilter.All, ShelfFilter.valid(LibraryFilter.Favorites, entries))
    }

    @Test fun marksKeepOnlyTheNewestPlays() {
        var marks = GameMarks()
        repeat(GameMarks.MAX_RECENT + 5) { marks = marks.withPlayed("g$it", it.toLong()) }
        assertEquals(GameMarks.MAX_RECENT, marks.played.size)
        assertEquals(false, "g0" in marks.played)
        assertEquals(true, "g${GameMarks.MAX_RECENT + 4}" in marks.played)
        assertEquals(false, marks.withFavorite("x", true).withFavorite("x", false).isFavorite("x"))
    }

    @Test fun idsRoundTripForNewFilters() {
        assertEquals(LibraryFilter.Recent, LibraryFilter.byId("recent"))
        assertEquals(LibraryFilter.Favorites, LibraryFilter.byId("favorites"))
    }
}
