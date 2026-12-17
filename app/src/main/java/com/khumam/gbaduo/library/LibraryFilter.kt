package com.khumam.gbaduo.library

/** What the home screen shelf shows: all games, recently played, favorites, or one platform. */
sealed interface LibraryFilter {
    val id: String?

    data object All : LibraryFilter { override val id: String? = null }
    data object Recent : LibraryFilter { override val id: String = "recent" }
    data object Favorites : LibraryFilter { override val id: String = "favorites" }
    data class OfPlatform(val platform: Platform) : LibraryFilter { override val id: String = platform.id }

    companion object {
        fun byId(id: String?): LibraryFilter = when (id) {
            null -> All
            Recent.id -> Recent
            Favorites.id -> Favorites
            else -> Platform.byId(id)?.let(::OfPlatform) ?: All
        }
    }
}

/** The home screen's filter: all games, recent, favorites, GBA, GBC, GB, and round again. */
object ShelfFilter {
    private val ORDER = listOf(
        LibraryFilter.All,
        LibraryFilter.Recent,
        LibraryFilter.Favorites,
        LibraryFilter.OfPlatform(Platform.GBA),
        LibraryFilter.OfPlatform(Platform.GBC),
        LibraryFilter.OfPlatform(Platform.GB),
    )

    fun apply(entries: List<RomEntry>, filter: LibraryFilter, marks: GameMarks = GameMarks()): List<RomEntry> = when (filter) {
        LibraryFilter.All -> entries
        LibraryFilter.Recent -> marks.recent(entries)
        LibraryFilter.Favorites -> entries.filter { marks.isFavorite(it.fileName) }
        is LibraryFilter.OfPlatform -> entries.filter { it.platform == filter.platform }
    }

    /** The filter [direction] steps from [current], skipping filters with no games. */
    fun cycle(current: LibraryFilter, entries: List<RomEntry>, direction: Int, marks: GameMarks = GameMarks()): LibraryFilter {
        val order = ORDER.filter { it == LibraryFilter.All || apply(entries, it, marks).isNotEmpty() }
        val from = order.indexOf(current).coerceAtLeast(0)
        return order[Math.floorMod(from + direction, order.size)]
    }

    /** [current] if it still has games, otherwise all games. */
    fun valid(current: LibraryFilter, entries: List<RomEntry>, marks: GameMarks = GameMarks()): LibraryFilter =
        current.takeIf { it == LibraryFilter.All || apply(entries, it, marks).isNotEmpty() } ?: LibraryFilter.All
}
