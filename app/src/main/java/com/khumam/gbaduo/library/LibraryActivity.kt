package com.khumam.gbaduo.library

import android.app.Activity
import android.content.Intent
import android.graphics.drawable.ColorDrawable
import android.os.Bundle
import com.khumam.gbaduo.companion.ScreenSetup
import android.os.Handler
import android.os.Looper
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.text.style.ForegroundColorSpan
import android.view.KeyEvent
import android.view.View
import android.widget.LinearLayout
import android.widget.TextView
import android.widget.Toast
import androidx.recyclerview.widget.RecyclerView
import com.khumam.gbaduo.R
import com.khumam.gbaduo.achievements.RetroAchievements
import com.khumam.gbaduo.library.artwork.ArtworkLoader
import com.khumam.gbaduo.library.ui.CartridgeCarousel
import com.khumam.gbaduo.library.ui.CartridgeView
import com.khumam.gbaduo.library.ui.GameList
import com.khumam.gbaduo.library.ui.DialogBoxDrawable
import com.khumam.gbaduo.screens.Screens
import com.khumam.gbaduo.library.ui.Fonts
import com.khumam.gbaduo.library.ui.GraphPaperDrawable
import com.khumam.gbaduo.library.ui.OutlineText
import com.khumam.gbaduo.library.ui.Pixel
import com.khumam.gbaduo.library.ui.PixelBoxDrawable
import com.khumam.gbaduo.library.ui.PixelButton
import com.khumam.gbaduo.player.PlayerActivity
import com.khumam.gbaduo.settings.RomFoldersActivity
import com.khumam.gbaduo.settings.SettingsActivity
import com.khumam.gbaduo.settings.GameSettingsActivity
import com.khumam.gbaduo.storage.GameStorage
import com.khumam.gbaduo.storage.LegacyMigration
import java.util.concurrent.ExecutorService
import java.util.concurrent.Executors

/**
 * The library: your games as cartridges on a shelf, one centred and selected. Built for the
 * controller first (D-pad browses, A plays, X opens the game's settings, Start opens
 * Settings) and for touch (tap a cartridge to centre it, tap it again to play).
 * Look: gbaduo-web/DESIGN.md (cream graph paper, ink outlines, hard shadows, Silkscreen).
 */
class LibraryActivity : Activity() {

    private lateinit var library: RomLibrary
    private lateinit var carousel: CartridgeCarousel

    private lateinit var recycler: RecyclerView
    private lateinit var gameList: GameList
    private lateinit var shelfFrame: View
    private lateinit var split: View
    private lateinit var splitCart: CartridgeView
    private lateinit var splitTitle: OutlineText
    private val splitArtwork by lazy { ArtworkLoader(this) }
    private lateinit var pointer: TextView
    private lateinit var hud: TextView
    private lateinit var filterButton: PixelButton
    private lateinit var viewButton: PixelButton
    private lateinit var empty: LinearLayout
    private lateinit var emptyTitle: TextView
    private lateinit var emptyText: TextView
    private lateinit var emptyAction: PixelButton
    private lateinit var info: View
    private lateinit var actions: View
    private lateinit var gameTitle: OutlineText
    private lateinit var tagPlatform: TextView
    private lateinit var tagCode: TextView
    private lateinit var fileName: TextView
    private lateinit var hints: TextView
    private lateinit var position: TextView

    private val prefs by lazy { getSharedPreferences("library", MODE_PRIVATE) }
    /** Every game found; the carousel shows [filter] of them. */
    private var allEntries: List<RomEntry> = emptyList()
    private var filter: LibraryFilter = LibraryFilter.All
    private var marks = GameMarks()
    private var splitMode = false

    /** Folder scans and ROM hashing are blocking SAF I/O; one background thread keeps them ordered. */
    private val io: ExecutorService = Executors.newSingleThreadExecutor()
    /** A game's settings have their own thread, so its button answers while [io] is still scanning. */
    private val menuIo: ExecutorService = Executors.newSingleThreadExecutor()
    private var refreshGeneration = 0

    /** The Thor's bottom screen (~538dp wide) and other narrow windows get a tighter layout. */
    private val compact by lazy { resources.configuration.screenWidthDp < COMPACT_WIDTH_DP }

    private val blink = Handler(Looper.getMainLooper())
    private val motion by lazy { Pixel.motionEnabled(this) }
    private val blinkStep = object : Runnable {
        override fun run() {
            // steps(2): the pointer is either there or not, no fade.
            pointer.alpha = if (pointer.alpha > 0f) 0f else 1f
            blink.postDelayed(this, BLINK_MS)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_library)
        library = RomLibrary(this)
        LibrarySecondScreen.register(this)
        ScreenSetup.detect(this)    // one screen or two: decides where the companion goes and what offers to show it
        RetroAchievements.init(this) // logs back in with a stored token, if you've logged in before
        bindViews()
        styleViews()

        carousel = CartridgeCarousel(recycler, onSelected = ::showSelected, onPlay = { play() })
        filter = LibraryFilter.byId(prefs.getString(KEY_FILTER, null))
        splitMode = prefs.getBoolean(KEY_SPLIT, false)
        gameList = GameList(findViewById(R.id.game_list), onTap = { position ->
            if (position == carousel.selected) play() else carousel.step(position - carousel.selected)
        })
        renderFilter()
        renderViewMode()
        findViewById<PixelButton>(R.id.split_play).setOnClickListener { play() }
        findViewById<PixelButton>(R.id.split_settings).setOnClickListener { selectedEntry()?.let(::openGameSettings) }
        findViewById<PixelButton>(R.id.split_favorite).setOnClickListener { toggleFavorite() }
        findViewById<PixelButton>(R.id.favorite_button).setOnClickListener { toggleFavorite() }
        filterButton.setOnClickListener { cycleFilter(1) }
        viewButton.setOnClickListener { toggleView() }

        findViewById<PixelButton>(R.id.open_settings).setOnClickListener { openSettings() }
        findViewById<PixelButton>(R.id.play).setOnClickListener { play() }
        findViewById<PixelButton>(R.id.game_settings_button).setOnClickListener { selectedEntry()?.let(::openGameSettings) }
        emptyAction.setOnClickListener { startActivity(Intent(this, RomFoldersActivity::class.java)) }
    }

    private fun bindViews() {
        recycler = findViewById(R.id.carousel)
        shelfFrame = findViewById(R.id.shelf_frame)
        split = findViewById(R.id.split)
        splitCart = findViewById(R.id.split_cart)
        splitTitle = findViewById(R.id.split_title)
        pointer = findViewById(R.id.pointer)
        hud = findViewById(R.id.hud)
        filterButton = findViewById(R.id.filter_button)
        viewButton = findViewById(R.id.view_button)
        empty = findViewById(R.id.empty)
        emptyTitle = findViewById(R.id.empty_title)
        emptyText = findViewById(R.id.empty_text)
        emptyAction = findViewById(R.id.empty_action)
        info = findViewById(R.id.info)
        actions = findViewById(R.id.actions)
        gameTitle = findViewById(R.id.game_title)
        tagPlatform = findViewById(R.id.tag_platform)
        tagCode = findViewById(R.id.tag_code)
        fileName = findViewById(R.id.file_name)
        hints = findViewById(R.id.hints)
        position = findViewById(R.id.position)
    }

    private fun styleViews() {
        window.setBackgroundDrawable(GraphPaperDrawable(this))
        window.statusBarColor = Pixel.CREAM
        window.navigationBarColor = Pixel.INK
        @Suppress("DEPRECATION")
        window.decorView.systemUiVisibility = View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR

        val display = Fonts.display(this)
        val displayBold = Fonts.display(this, bold = true)
        val body = Fonts.body(this)

        findViewById<OutlineText>(R.id.wordmark).apply {
            text = getString(R.string.app_name).uppercase()
            accentFrom = text.length - "DUO".length // GBA in purple, DUO in yellow
            setTextSizeSp(if (compact) 22f else 30f)
        }
        gameTitle.apply {
            centered = true
            // The title is something you read, not a label: the body face, no outline and no hard shadow.
            paint.typeface = Fonts.body(this@LibraryActivity, 600)
            strokeWidthPx = 0f
            shadowPx = 0f
            setTextSizeSp(if (compact) 18f else 22f)
            // Long names shrink to fit before they're cut off.
            minTextSizePx = 13f * resources.displayMetrics.scaledDensity
        }
        if (compact) {
            val gutter = Pixel.dp(this, 16f).toInt()
            (hud.parent as View).setPadding(gutter, (hud.parent as View).paddingTop, gutter, 0)
            (hud.layoutParams as LinearLayout.LayoutParams).marginEnd = Pixel.dp(this, 10f).toInt()
            info.setPadding(gutter, 0, gutter, 0)
            findViewById<View>(R.id.hints_bar).setPadding(gutter, 0, gutter, 0)
            // Three buttons side by side: smaller text and gaps so none wraps or runs off the edge.
            actions.setPadding(gutter, 0, gutter, 0)
            val gap = Pixel.dp(this, 10f).toInt()
            findViewById<PixelButton>(R.id.play).apply {
                val narrow = Pixel.dp(this@LibraryActivity, 96f).toInt()
                setMinWidth(narrow)
                minimumWidth = narrow
                textSize = 14f
            }
            findViewById<PixelButton>(R.id.game_settings_button).apply {
                textSize = 14f
                (layoutParams as LinearLayout.LayoutParams).marginStart = gap
            }
            findViewById<PixelButton>(R.id.favorite_button).apply {
                textSize = 14f
                (layoutParams as LinearLayout.LayoutParams).marginStart = gap
            }
        }
        // The empty / scanning box: 560dp, or the screen width minus a margin when narrower.
        empty.layoutParams = empty.layoutParams.apply {
            width = minOf(Pixel.dp(this@LibraryActivity, 560f), resources.displayMetrics.widthPixels - Pixel.dp(this@LibraryActivity, 48f)).toInt()
        }

        hud.apply {
            background = ColorDrawable(Pixel.INK); typeface = display; textSize = 12f; letterSpacing = 0.06f
            // As tall as the buttons beside it (Filter, List/Shelf, Settings), text centred.
            minHeight = Pixel.dp(this@LibraryActivity, 44f).toInt()
            gravity = android.view.Gravity.CENTER
            setPadding(Pixel.dp(this@LibraryActivity, 14f).toInt(), 0, Pixel.dp(this@LibraryActivity, 14f).toInt(), 0)
        }
        findViewById<PixelButton>(R.id.open_settings).apply {
            style(Pixel.CREAM)
            textSize = 13f
            minHeight = Pixel.dp(this@LibraryActivity, 44f).toInt()
        }
        listOf(filterButton, viewButton).forEach {
            it.style(Pixel.CREAM)
            it.textSize = if (compact) 12f else 13f
            it.minHeight = Pixel.dp(this, 44f).toInt()
            if (compact) {
                it.setPadding(Pixel.dp(this, 8f).toInt(), it.paddingTop, Pixel.dp(this, 8f).toInt(), it.paddingBottom)
                (it.layoutParams as LinearLayout.LayoutParams).marginEnd = Pixel.dp(this, 8f).toInt()
            }
        }
        splitTitle.apply {
            centered = true
            paint.typeface = Fonts.body(this@LibraryActivity, 600)   // the same readable face, no outline and no shadow
            strokeWidthPx = 0f
            shadowPx = 0f
            setTextSizeSp(if (compact) 14f else 17f)
            minTextSizePx = 11f * resources.displayMetrics.scaledDensity
        }
        val listBox = PixelBoxDrawable(this, Pixel.CREAM, shadowDp = 4f, borderDp = 3f)
        findViewById<View>(R.id.game_list_box).background = listBox
        // Inside the box's border (3dp) and its hard shadow, if the style has one (right and bottom).
        Pixel.dp(this, 3f).toInt().let { edge -> findViewById<View>(R.id.game_list_box).setPadding(edge, edge, edge + listBox.shadow.toInt(), edge + listBox.shadow.toInt()) }
        // The three actions are pictures, not words; the words stay for screen readers.
        listOf(
            Triple(R.id.split_play, Pixel.YELLOW, R.drawable.ic_play),
            Triple(R.id.split_settings, Pixel.CREAM, R.drawable.ic_cog),
            Triple(R.id.split_favorite, Pixel.CREAM, R.drawable.ic_heart),
        ).forEach { (id, fill, picture) ->
            findViewById<PixelButton>(id).apply {
                style(fill)
                iconify(this, picture)
                minHeight = Pixel.dp(this@LibraryActivity, 40f).toInt()
                if (compact) {
                    // Narrow column: three equal squares that fit, instead of thin slivers sharing what is left.
                    val size = Pixel.dp(this@LibraryActivity, SPLIT_ACTION_SIZE_DP).toInt()
                    minHeight = size
                    setMinWidth(0)
                    minimumWidth = 0
                    (layoutParams as LinearLayout.LayoutParams).apply {
                        width = size
                        height = size
                        weight = 0f
                        marginStart = if (id == R.id.split_play) 0 else Pixel.dp(this@LibraryActivity, 8f).toInt()
                    }
                }
            }
        }
        if (compact) {
            findViewById<LinearLayout>(R.id.split_actions).gravity = android.view.Gravity.CENTER_HORIZONTAL
            // The narrow screen gives the cartridge column more of the width, so the cartridge can grow into the space.
            (findViewById<View>(R.id.split_left).layoutParams as LinearLayout.LayoutParams).weight = 1.4f
        }
        findViewById<PixelButton>(R.id.play).style(Pixel.YELLOW)
        findViewById<PixelButton>(R.id.game_settings_button).style(Pixel.CREAM)
        findViewById<PixelButton>(R.id.favorite_button).style(Pixel.CREAM)
        listOf(R.id.play to R.drawable.ic_play, R.id.game_settings_button to R.drawable.ic_cog, R.id.favorite_button to R.drawable.ic_heart)
            .forEach { (id, picture) ->
                findViewById<PixelButton>(id).apply {
                    iconify(this, picture)
                    // All three are the same size: the play button is not wider than the rest.
                    minHeight = Pixel.dp(this@LibraryActivity, ACTION_SIZE_DP).toInt()
                    (layoutParams as LinearLayout.LayoutParams).apply {
                        width = Pixel.dp(this@LibraryActivity, ACTION_SIZE_DP + 20f).toInt()
                        height = Pixel.dp(this@LibraryActivity, ACTION_SIZE_DP).toInt()
                        marginStart = if (id == R.id.play) 0 else Pixel.dp(this@LibraryActivity, 12f).toInt()
                    }
                    setMinWidth(0)
                    minimumWidth = 0
                }
            }
        if (!compact) {
            // Wide windows: one bar on the page's own edges (the logo's left, Settings' right): the title and tags
            // on the left, the three buttons on the right, centred against them. No row of its own for the buttons.
            val bar = findViewById<LinearLayout>(R.id.info)
            val tagRow = findViewById<LinearLayout>(R.id.tag_row)
            val column = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
            bar.removeView(gameTitle)
            bar.removeView(tagRow)
            (actions.parent as android.view.ViewGroup).removeView(actions)
            column.addView(gameTitle, LinearLayout.LayoutParams(android.view.ViewGroup.LayoutParams.MATCH_PARENT, android.view.ViewGroup.LayoutParams.WRAP_CONTENT))
            column.addView(tagRow, LinearLayout.LayoutParams(android.view.ViewGroup.LayoutParams.WRAP_CONTENT, android.view.ViewGroup.LayoutParams.WRAP_CONTENT)
                .apply { topMargin = Pixel.dp(this@LibraryActivity, 8f).toInt() })
            bar.orientation = LinearLayout.HORIZONTAL
            bar.gravity = android.view.Gravity.CENTER_VERTICAL
            // The logo's left edge and Settings' right edge, with room above the hints bar.
            bar.setPadding(Pixel.dp(this, 32f).toInt(), 0, Pixel.dp(this, 28f).toInt(), Pixel.dp(this, 12f).toInt())
            bar.addView(column, LinearLayout.LayoutParams(0, android.view.ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
            bar.addView(actions, LinearLayout.LayoutParams(android.view.ViewGroup.LayoutParams.WRAP_CONTENT, android.view.ViewGroup.LayoutParams.WRAP_CONTENT)
                .apply { marginStart = Pixel.dp(this@LibraryActivity, 24f).toInt() })
            gameTitle.centered = false
            fileName.maxWidth = Pixel.dp(this, 300f).toInt()
        }

        pointer.apply { typeface = displayBold; textSize = 18f; setTextColor(Pixel.PINK); setShadowLayer(0.01f, 2f, 2f, Pixel.INK) }

        tagPlatform.apply {
            background = PixelBoxDrawable(this@LibraryActivity, Pixel.INK, shadowDp = 0f, borderDp = 2f)
            typeface = display; textSize = 12f; setTextColor(Pixel.YELLOW); letterSpacing = 0.1f
        }
        tagCode.apply {
            background = PixelBoxDrawable(this@LibraryActivity, Pixel.YELLOW_SOFT, shadowDp = 0f, borderDp = 2f)
            typeface = Fonts.body(this@LibraryActivity, 600); textSize = 12f; setTextColor(Pixel.INK)
        }
        // The pills are one size: the same height and width (longer text grows it), the same side padding, the text
        // centred in each.
        listOf(tagPlatform, tagCode).forEach {
            it.minHeight = Pixel.dp(this, TAG_HEIGHT_DP).toInt()
            it.minWidth = Pixel.dp(this, TAG_MIN_WIDTH_DP).toInt()
            it.gravity = android.view.Gravity.CENTER
            it.includeFontPadding = false
            it.setPadding(Pixel.dp(this, 10f).toInt(), 0, Pixel.dp(this, 10f).toInt(), 0)
        }
        fileName.apply { typeface = body; textSize = 12f; setTextColor(Pixel.INK_SOFT) }

        findViewById<View>(R.id.hints_bar).background = ColorDrawable(Pixel.INK)
        hints.apply { typeface = display; textSize = 11f; letterSpacing = 0.06f }
        position.apply { typeface = displayBold; textSize = 12f; setTextColor(Pixel.YELLOW); letterSpacing = 0.08f }

        empty.background = DialogBoxDrawable(this)
        emptyTitle.apply {
            background = PixelBoxDrawable(this@LibraryActivity, Pixel.YELLOW, shadowDp = 3f, borderDp = 3f)
            typeface = displayBold; textSize = 14f; setTextColor(Pixel.INK); letterSpacing = 0.08f
        }
        emptyText.apply { typeface = Fonts.body(this@LibraryActivity, 500); textSize = 14f; setTextColor(Pixel.INK); setLineSpacing(0f, 1.4f) }
        emptyAction.style(Pixel.YELLOW)
        // The label tab overlaps the box's top edge, like the banner's dialog box, so the
        // box must not clip it.
        empty.clipChildren = false
        empty.clipToPadding = false
        (empty.parent as android.view.ViewGroup).clipChildren = false
        emptyTitle.addOnLayoutChangeListener { v, _, top, _, bottom, _, _, _, _ ->
            v.translationY = -(bottom - top) / 2f
        }
        renderHints(hasGames = false, canAddFolder = true)
    }

    override fun onResume() {
        super.onResume()
        carousel.reloadArtwork()
        splitArtwork.refresh()
        refresh()
        if (motion) blink.postDelayed(blinkStep, BLINK_MS)
    }

    override fun onPause() {
        blink.removeCallbacks(blinkStep)
        pointer.alpha = 1f
        super.onPause()
    }

    override fun onDestroy() {
        carousel.release()
        splitArtwork.shutdown()
        io.shutdownNow()
        menuIo.shutdownNow()
        super.onDestroy()
    }

    // ---- controller ---------------------------------------------------------------

    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        when (keyCode) {
            KeyEvent.KEYCODE_DPAD_UP -> if (splitMode) carousel.step(-1) else return super.onKeyDown(keyCode, event)
            KeyEvent.KEYCODE_DPAD_DOWN -> if (splitMode) carousel.step(1) else return super.onKeyDown(keyCode, event)
            KeyEvent.KEYCODE_BUTTON_L2 -> if (event.repeatCount == 0) cycleFilter(-1)
            KeyEvent.KEYCODE_BUTTON_R2 -> if (event.repeatCount == 0) cycleFilter(1)
            KeyEvent.KEYCODE_BUTTON_THUMBR -> if (event.repeatCount == 0) toggleFavorite()
            KeyEvent.KEYCODE_BUTTON_SELECT -> if (event.repeatCount == 0) toggleView()
            KeyEvent.KEYCODE_DPAD_LEFT -> carousel.step(-1)
            KeyEvent.KEYCODE_DPAD_RIGHT -> carousel.step(1)
            KeyEvent.KEYCODE_BUTTON_L1, KeyEvent.KEYCODE_PAGE_UP -> carousel.step(-JUMP)
            KeyEvent.KEYCODE_BUTTON_R1, KeyEvent.KEYCODE_PAGE_DOWN -> carousel.step(JUMP)
            KeyEvent.KEYCODE_MOVE_HOME -> carousel.step(-carousel.items.size)
            KeyEvent.KEYCODE_MOVE_END -> carousel.step(carousel.items.size)
            KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER -> {
                if (event.repeatCount == 0) {
                    if (carousel.items.isNotEmpty()) play()
                    else if (emptyAction.visibility == View.VISIBLE) emptyAction.performClick()
                }
            }
            KeyEvent.KEYCODE_BUTTON_X -> if (event.repeatCount == 0) selectedEntry()?.let(::openGameSettings)
            KeyEvent.KEYCODE_BUTTON_START, KeyEvent.KEYCODE_MENU -> if (event.repeatCount == 0) openSettings()
            else -> return super.onKeyDown(keyCode, event)
        }
        return true
    }

    // ---- selection ------------------------------------------------------------------

    private fun selectedEntry(): RomEntry? = carousel.items.getOrNull(carousel.selected)

    private fun showSelected(index: Int) {
        val entry = carousel.items.getOrNull(index) ?: return
        prefs.edit().putString(KEY_LAST_SELECTED, entry.fileName).apply()
        gameTitle.text = GameTitle.display(entry.fileName, entry.title)
        tagPlatform.text = entry.platform.label
        tagCode.text = entry.gameCode
        tagCode.visibility = if (entry.gameCode.isBlank()) View.GONE else View.VISIBLE
        fileName.text = entry.fileName
        renderFavorite(entry)
        gameList.select(index)
        splitCart.apply {
            title = gameTitle.text.toString()
            gameCode = entry.gameCode
            platform = entry.platform
            selectedCart = true
        }
        splitArtwork.bind(splitCart, entry)
        splitTitle.text = gameTitle.text
        position.text = getString(R.string.position_of, pad(index + 1), pad(carousel.items.size))
    }

    // ---- filter and view --------------------------------------------------------------

    private fun cycleFilter(direction: Int) {
        if (allEntries.isEmpty()) return
        val next = ShelfFilter.cycle(filter, allEntries, direction, marks)
        if (next == filter) return
        filter = next
        prefs.edit().putString(KEY_FILTER, next.id).apply()
        renderFilter()
        showFiltered(keep = selectedEntry()?.fileName)
    }

    /** Puts [filter]'s games on the shelf, keeping [keep] selected if it's among them, else the first game. */
    private fun showFiltered(keep: String?) {
        val shown = ShelfFilter.apply(allEntries, filter, marks)
        val target = shown.firstOrNull { it.fileName == keep } ?: shown.firstOrNull()
        gameList.submit(shown)
        carousel.submit(shown, keepFileName = target?.fileName)
    }

    private fun toggleView() {
        splitMode = !splitMode
        prefs.edit().putBoolean(KEY_SPLIT, splitMode).apply()
        renderViewMode()
        if (carousel.items.isNotEmpty()) showShelf()
    }

    private fun renderFilter() {
        filterButton.text = when (val f = filter) {
            LibraryFilter.All -> getString(R.string.filter_all)
            LibraryFilter.Recent -> getString(R.string.filter_recent)
            LibraryFilter.Favorites -> getString(R.string.filter_favorites)
            is LibraryFilter.OfPlatform -> f.platform.label
        }
    }

    /** Adds or removes the selected game from Favorites; on the Favorites shelf, the last one removed sends you back to All. */
    private fun toggleFavorite() {
        val entry = selectedEntry() ?: return
        marks = GameMarksStore.setFavorite(this, entry.fileName, !marks.isFavorite(entry.fileName))
        renderFavorite(entry)
        if (filter == LibraryFilter.Favorites) {
            val valid = ShelfFilter.valid(filter, allEntries, marks)
            if (valid != filter) { filter = valid; prefs.edit().putString(KEY_FILTER, valid.id).apply(); renderFilter() }
            showFiltered(keep = entry.fileName)
        }
    }

    /** Swaps [button]'s label for [picture]; the label stays as its description for screen readers. */
    private fun iconify(button: PixelButton, picture: Int) {
        button.contentDescription = button.text
        button.text = ""
        button.icon = getDrawable(picture)
    }

    private fun renderFavorite(entry: RomEntry) {
        val favorite = marks.isFavorite(entry.fileName)
        val text = getString(if (favorite) R.string.favorite_remove else R.string.favorite_add)
        // The icon is only ever a line heart; a favorite shows as a pink button face.
        listOf(R.id.favorite_button, R.id.split_favorite).forEach { id ->
            findViewById<PixelButton>(id).apply {
                contentDescription = text
                style(if (favorite) Pixel.PINK else Pixel.CREAM)
            }
        }
    }

    private fun renderViewMode() {
        // The button names what a press switches to.
        viewButton.text = getString(if (splitMode) R.string.view_shelf else R.string.view_list)
    }

    private fun play() {
        val entry = selectedEntry() ?: return
        val uri = entry.uri ?: return
        val intent = Intent(this, PlayerActivity::class.java)
        intent.putExtra(PlayerActivity.EXTRA_ROM_URI, uri.toString())
        intent.putExtra(PlayerActivity.EXTRA_ROM_FILE_NAME, entry.fileName)
        startActivity(intent, Screens.onTop())
    }

    private fun openSettings() = startActivity(Intent(this, SettingsActivity::class.java))

    // ---- library --------------------------------------------------------------------

    private fun refresh() {
        val generation = ++refreshGeneration
        val hasFolders = library.folders.isNotEmpty()
        if (carousel.items.isEmpty()) {
            if (hasFolders) showEmpty(R.string.empty_scanning_title, getString(R.string.scanning), action = false)
            else showEmpty(R.string.empty_no_folder_title, getString(R.string.empty_no_folder_text), action = true)
        }
        background(work = { library.list() }) { result ->
            if (generation != refreshGeneration) return@background // a newer refresh superseded this one
            val entries = result.getOrDefault(emptyList())
            allEntries = entries
            marks = GameMarksStore.load(this)   // played games move up Recent between visits
            val valid = ShelfFilter.valid(filter, entries, marks)
            if (valid != filter) { filter = valid; renderFilter() }
            showFiltered(keep = selectedEntry()?.fileName ?: prefs.getString(KEY_LAST_SELECTED, null))
            updateHud(entries)
            when {
                entries.isNotEmpty() -> showShelf()
                !hasFolders -> showEmpty(R.string.empty_no_folder_title, getString(R.string.empty_no_folder_text), action = true)
                else -> showEmpty(
                    R.string.empty_no_games_title,
                    resources.getQuantityString(R.plurals.no_roms, library.folders.size, library.folders.size),
                    action = true,
                )
            }
        }
    }

    private fun showShelf() {
        empty.visibility = View.GONE
        recycler.visibility = View.VISIBLE
        pointer.visibility = View.VISIBLE
        // The split view replaces the shelf, the selected game's info and its buttons.
        split.visibility = if (splitMode) View.VISIBLE else View.GONE
        shelfFrame.visibility = if (splitMode) View.GONE else View.VISIBLE
        info.visibility = if (splitMode) View.GONE else View.VISIBLE
        actions.visibility = if (splitMode) View.GONE else View.VISIBLE
        renderHints(hasGames = true)
    }

    private fun showEmpty(titleRes: Int, text: String, action: Boolean) {
        emptyTitle.setText(titleRes)
        emptyText.text = text
        emptyAction.visibility = if (action) View.VISIBLE else View.GONE
        empty.visibility = View.VISIBLE
        split.visibility = View.GONE
        shelfFrame.visibility = View.VISIBLE
        recycler.visibility = View.INVISIBLE
        pointer.visibility = View.INVISIBLE
        // Gone, not invisible: the box gets the whole middle of the screen.
        info.visibility = View.GONE
        actions.visibility = View.GONE
        position.text = ""
        renderHints(hasGames = false, canAddFolder = action)
    }

    /** The top-right readout: how many games, per platform. Facts only, zero-padded. */
    private fun updateHud(entries: List<RomEntry>) {
        val sb = SpannableStringBuilder()
        fun cell(label: String, value: Int) {
            if (sb.isNotEmpty()) sb.append("   ")
            sb.color(label, Pixel.ON_INK_SOFT).append(' ').color(pad(value), Pixel.ON_INK)
        }
        cell(getString(R.string.hud_games), entries.size)
        // The filter and view buttons share the top bar, so per-platform counts need a wide screen.
        if (resources.configuration.screenWidthDp < WIDE_HUD_DP) { hud.text = sb; return }
        for (p in Platform.entries) {
            val n = entries.count { it.platform == p }
            if (n > 0) cell(p.label, n)
        }
        hud.text = sb
    }

    /** Bottom strip: the buttons that do something right now; keys in yellow. */
    private fun renderHints(hasGames: Boolean, canAddFolder: Boolean = false) {
        val sb = SpannableStringBuilder()
        fun hint(key: String, label: String) {
            if (sb.isNotEmpty()) sb.append("   ")
            sb.color(key, Pixel.YELLOW).append(' ').color(label, Pixel.ON_INK_SOFT)
        }
        if (hasGames) {
            hint("◀ ▶", getString(R.string.hint_browse))
            hint("A", getString(R.string.play))
            if (!compact) hint("X", getString(R.string.hint_game_settings))
            hint("L2 R2", getString(R.string.hint_filter))
            if (!compact) hint("R3", getString(R.string.hint_favorite))
            if (!compact) hint("SELECT", getString(R.string.hint_view))
            if (!compact) hint("L R", getString(R.string.hint_jump))
        } else if (canAddFolder) {
            hint("A", getString(R.string.add_rom_folder))
        }
        if (!compact || !hasGames) hint("START", getString(R.string.settings_title))
        hints.text = sb
    }

    private fun SpannableStringBuilder.color(text: String, color: Int): SpannableStringBuilder {
        val start = length
        append(text.uppercase())
        setSpan(ForegroundColorSpan(color), start, length, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        return this
    }

    private fun pad(n: Int) = n.toString().padStart(3, '0')

    // ---- game settings ------------------------------------------------------------

    /** Runs [work] on [executor], then [onResult] on the main thread unless the activity has gone away. */
    private fun <T> background(executor: ExecutorService = io, work: () -> T, onResult: (Result<T>) -> Unit) {
        if (executor.isShutdown) return
        executor.execute {
            val result = runCatching(work)
            runOnUiThread { if (!isDestroyed) onResult(result) }
        }
    }

    /** Opens the game's settings page once its folder (keyed by ROM checksum) is known. */
    private fun openGameSettings(entry: RomEntry) {
        background(
            menuIo,
            work = {
                val crc = library.crc32(entry) ?: error("Could not read ${entry.fileName}")
                val storage = GameStorage.forGame(filesDir, entry.platform, entry.title, entry.gameCode, crc)
                LegacyMigration.migrate(filesDir, entry.fileName, crc, storage)
                crc to storage.ensureDirs()
            },
            onResult = { result ->
                result.onSuccess { (crc, storage) ->
                    startActivity(
                        Intent(this, GameSettingsActivity::class.java)
                            .putExtra(GameSettingsActivity.EXTRA_GAME_DIR, storage.dir.absolutePath)
                            .putExtra(GameSettingsActivity.EXTRA_TITLE, GameTitle.display(entry.fileName, entry.title))
                            .putExtra(GameSettingsActivity.EXTRA_PLATFORM, entry.platform.label)
                            .putExtra(GameSettingsActivity.EXTRA_PLATFORM_ID, entry.platform.id)
                            .putExtra(GameSettingsActivity.EXTRA_FILE_NAME, entry.fileName)
                            .putExtra(GameSettingsActivity.EXTRA_ROM_URI, entry.uri?.toString())
                            .putExtra(GameSettingsActivity.EXTRA_CODE, entry.gameCode)
                            .putExtra(GameSettingsActivity.EXTRA_CRC, crc),
                    )
                }.onFailure { Toast.makeText(this, getString(R.string.load_failed, entry.fileName), Toast.LENGTH_SHORT).show() }
            },
        )
    }

    companion object {
        private const val KEY_LAST_SELECTED = "last_selected"
        private const val KEY_FILTER = "filter"
        private const val KEY_SPLIT = "view_split"
        private const val JUMP = 5
        private const val BLINK_MS = 530L
        private const val ACTION_SIZE_DP = 44f
        private const val TAG_HEIGHT_DP = 26f
        private const val TAG_MIN_WIDTH_DP = 58f
        private const val SPLIT_ACTION_SIZE_DP = 42f
        private const val COMPACT_WIDTH_DP = 700
        private const val WIDE_HUD_DP = 1000
    }
}
