package com.khumam.gbaduo.settings

import android.content.Intent
import android.os.Bundle
import android.widget.TextView
import com.khumam.gbaduo.R
import com.khumam.gbaduo.achievements.RetroAchievements
import com.khumam.gbaduo.emu.AspectRatio
import com.khumam.gbaduo.emu.AspectSettings
import com.khumam.gbaduo.emu.ColorCorrection
import com.khumam.gbaduo.emu.ColorSettings
import com.khumam.gbaduo.emu.PerfOverlay
import com.khumam.gbaduo.emu.PerfOverlaySettings
import com.khumam.gbaduo.emu.TiltShift
import com.khumam.gbaduo.emu.TiltShiftSettings
import com.khumam.gbaduo.emu.ScaleSettings
import com.khumam.gbaduo.emu.ShaderChoice
import com.khumam.gbaduo.emu.ShaderPreset
import com.khumam.gbaduo.emu.ShaderSettings
import com.khumam.gbaduo.i18n.AppLanguage
import com.khumam.gbaduo.i18n.Language
import com.khumam.gbaduo.library.LibraryActivity
import com.khumam.gbaduo.library.RomLibrary
import com.khumam.gbaduo.player.AutoState
import com.khumam.gbaduo.player.PixelMenuDialog
import com.khumam.gbaduo.library.artwork.Artwork
import com.khumam.gbaduo.library.ui.Pixel
import com.khumam.gbaduo.screens.BottomScreenSettings
import com.khumam.gbaduo.screens.Screens
import com.khumam.gbaduo.storage.SaveFolder

/** The settings menu: ROM folders, saves, controls, picture, screens, language, RetroAchievements and About, as pixel cards. */
class SettingsActivity : PixelPage() {

    private lateinit var foldersSummary: TextView
    private lateinit var raSummary: TextView
    private lateinit var savesSummary: TextView
    private lateinit var autoSaveSummary: TextView
    private lateinit var autoLoadSummary: TextView
    private lateinit var scrapingSummary: TextView
    private lateinit var shaderSummary: TextView
    private lateinit var colorSummary: TextView
    private lateinit var aspectSummary: TextView
    private lateinit var tiltSummary: TextView
    private lateinit var scaleSummary: TextView
    private lateinit var perfSummary: TextView
    private lateinit var bottomSummary: TextView
    private lateinit var bottomScaleSummary: TextView
    private lateinit var languageSummary: TextView

    private val raListener: (RetroAchievements.State) -> Unit = { state ->
        raSummary.text = when (state) {
            is RetroAchievements.State.LoggedIn -> getString(R.string.ra_logged_in_as, state.displayName, state.score)
            RetroAchievements.State.LoggingIn -> getString(R.string.ra_logging_in)
            else -> getString(R.string.ra_logged_out)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        RetroAchievements.init(this)
        page(getString(R.string.settings_title))

        // Games: where they come from and how they look on the shelf.
        group(R.string.settings_group_games, first = true)
        val (folders, foldersText) = menuCard(R.drawable.ic_folders, Pixel.YELLOW,
            getString(R.string.manage_folders), getString(R.string.rom_folders_summary)) {
            startActivity(Intent(this, RomFoldersActivity::class.java))
        }
        foldersSummary = foldersText
        scrapingSummary = menuCard(R.drawable.ic_settings, Pixel.PINK,
            getString(R.string.scraping_title), getString(R.string.scraping_summary)) {
            startActivity(Intent(this, ScrapingActivity::class.java))
        }.second

        group(R.string.settings_group_saves)
        savesSummary = menuCard(R.drawable.ic_save, Pixel.CORAL,
            getString(R.string.save_folder_title), getString(R.string.save_folder_summary_none)) {
            startActivity(Intent(this, SaveFolderActivity::class.java))
        }.second
        autoSaveSummary = menuCard(R.drawable.ic_save, Pixel.MINT,
            getString(R.string.auto_save_title), getString(R.string.auto_save_off)) { chooseAutoSave() }.second
        autoLoadSummary = menuCard(R.drawable.ic_save, Pixel.YELLOW,
            getString(R.string.auto_load_title), getString(R.string.auto_load_off)) { chooseAutoLoad() }.second

        group(R.string.settings_group_controls)
        menuCard(R.drawable.ic_settings, Pixel.MINT,
            getString(R.string.controls_title), getString(R.string.controls_summary)) {
            startActivity(Intent(this, ControllerActivity::class.java))
        }

        group(R.string.settings_group_picture)
        shaderSummary = menuCard(R.drawable.ic_settings, Pixel.YELLOW,
            getString(R.string.shader_title), getString(R.string.shader_summary)) { chooseShader() }.second
        colorSummary = menuCard(R.drawable.ic_settings, Pixel.MINT,
            getString(R.string.color_title), getString(R.string.color_summary)) { chooseColor() }.second
        aspectSummary = menuCard(R.drawable.ic_settings, Pixel.CORAL,
            getString(R.string.aspect_title), getString(R.string.aspect_summary)) { chooseAspect() }.second
        scaleSummary = menuCard(R.drawable.ic_settings, Pixel.PURPLE_LIGHT,
            getString(R.string.scale_title), getString(R.string.scale_off)) { chooseScale() }.second
        // The Gen III frontend fits the top to the game's own pixel size (TopFit.FIT_HEIGHT), whatever these two say.
        note(getString(R.string.picture_gen3_note))
        tiltSummary = menuCard(R.drawable.ic_settings, Pixel.YELLOW,
            getString(R.string.tilt_title), getString(R.string.tilt_summary)) { chooseTilt() }.second
        perfSummary = menuCard(R.drawable.ic_settings, Pixel.MINT,
            getString(R.string.perf_title), getString(R.string.perf_summary)) { choosePerf() }.second

        group(R.string.settings_group_screens)
        bottomSummary = menuCard(R.drawable.ic_settings, Pixel.CORAL,
            getString(R.string.bottom_screen_title), getString(R.string.bottom_screen_on)) { chooseBottom() }.second
        bottomScaleSummary = menuCard(R.drawable.ic_settings, Pixel.PURPLE_LIGHT,
            getString(R.string.bottom_scale_title), getString(R.string.bottom_scale_auto_none)) { chooseBottomScale() }.second

        group(R.string.settings_group_more)
        languageSummary = menuCard(R.drawable.ic_settings, Pixel.YELLOW,
            getString(R.string.language_title), getString(R.string.language_summary)) { chooseLanguage() }.second
        raSummary = menuCard(R.drawable.ic_trophy, Pixel.MINT,
            getString(R.string.ra_title), getString(R.string.ra_logged_out)) {
            startActivity(Intent(this, RetroAchievementsActivity::class.java))
        }.second
        menuCard(R.drawable.ic_info, Pixel.PINK, getString(R.string.about_title), getString(R.string.about_tagline)) {
            startActivity(Intent(this, AboutActivity::class.java))
        }
        focusFirst(folders)
    }

    override fun onStart() {
        super.onStart()
        RetroAchievements.addStateListener(raListener)
        val count = RomLibrary(this).folders.size
        foldersSummary.text = if (count == 0) getString(R.string.no_folders_yet) else getString(R.string.rom_folders_summary)
        renderAutoState()
        shaderSummary.text = getString(R.string.shader_summary_current, ShaderSettings.default(this).displayName)
        colorSummary.text = getString(R.string.shader_summary_current, ColorSettings.default(this).displayName)
        aspectSummary.text = getString(R.string.shader_summary_current, AspectSettings.default(this).displayName)
        tiltSummary.text = getString(R.string.shader_summary_current, TiltShiftSettings.default(this).displayName)
        perfSummary.text = getString(R.string.shader_summary_current, PerfOverlaySettings.default(this).displayName)
        renderScale()
        renderBottom()
        languageSummary.text = getString(languageName(Language.get(this)))
        val artCount = Artwork.store(this).count()
        scrapingSummary.text = if (artCount == 0) getString(R.string.scraping_summary)
        else resources.getQuantityString(R.plurals.scraping_summary_count, artCount, artCount)
        val saveFolder = if (SaveFolder.uri(this) != null) SaveFolder.displayName(this) ?: getString(R.string.save_folder_unreachable) else null
        savesSummary.text = saveFolder?.let { getString(R.string.save_folder_summary_set, it) } ?: getString(R.string.save_folder_summary_none)
    }

    /** The app-wide shader (the Shader page); a game can still pick its own in Game settings. */
    private fun chooseShader() {
        startActivity(Intent(this, ShaderActivity::class.java))
    }

    /** A section heading above the cards that follow it. */
    private fun group(title: Int, first: Boolean = false) {
        content.addView(label(getString(title)), spaced(if (first) 0 else 24))
    }

    /**
     * The settings picker: the in-game menu's panel, the current choice ticked and under the cursor.
     * Picking saves it; B or Back leaves it as it was.
     */
    private fun <T> pick(title: Int, options: List<T>, current: T, name: (T) -> String, onPick: (T) -> Unit) {
        val rows = options.map { option ->
            val label = name(option)
            (if (option == current) getString(R.string.picker_selected, label) else label) to { onPick(option) }
        }
        PixelMenuDialog(this, getString(title), rows, focusIndex = options.indexOf(current).coerceAtLeast(0)).show()
    }

    /** The app-wide color correction; a game can still pick its own in Game settings. */
    private fun chooseColor() = pick(R.string.color_title, ColorCorrection.entries, ColorSettings.default(this), { it.displayName }) {
        ColorSettings.setDefault(this, it)
        colorSummary.text = getString(R.string.shader_summary_current, it.displayName)
    }

    /** Blur toward the top and bottom of the game picture; the next game started uses it. */
    private fun chooseTilt() = pick(R.string.tilt_title, TiltShift.entries, TiltShiftSettings.default(this), { it.displayName }) {
        TiltShiftSettings.setDefault(this, it)
        tiltSummary.text = getString(R.string.shader_summary_current, it.displayName)
    }

    /** FPS and CPU readout over the game; the next game started uses it. */
    private fun choosePerf() = pick(R.string.perf_title, PerfOverlay.entries, PerfOverlaySettings.default(this), { it.displayName }) {
        PerfOverlaySettings.setDefault(this, it)
        perfSummary.text = getString(R.string.shader_summary_current, it.displayName)
    }

    /** The shape of the game picture, on whichever screen the game runs. */
    private fun chooseAspect() = pick(R.string.aspect_title, AspectRatio.entries, AspectSettings.default(this), { it.displayName }) {
        AspectSettings.setDefault(this, it)
        aspectSummary.text = getString(R.string.shader_summary_current, it.displayName)
    }

    private fun renderScale() {
        scaleSummary.text = getString(if (ScaleSettings.integer(this)) R.string.scale_on else R.string.scale_off)
    }

    /** On or off; the next game started uses it. */
    private fun chooseScale() = pick(R.string.scale_title, listOf(true, false), ScaleSettings.integer(this),
        { getString(if (it) R.string.scale_on else R.string.scale_off) }) {
        ScaleSettings.setInteger(this, it)
        renderScale()
    }

    /** Whole bottom pixels per game pixel as Auto measures them now; null without a bottom screen. */
    private fun autoBottomScale(): Int? = Screens.bottom(this)?.let { Screens.profile(this, it).bottomScale }

    private fun renderBottom() {
        bottomSummary.text = getString(if (BottomScreenSettings.enabled(this)) R.string.bottom_screen_on else R.string.bottom_screen_off)
        val auto = autoBottomScale()
        bottomScaleSummary.text = when (val manual = BottomScreenSettings.scaleOverride(this)) {
            null -> if (auto != null) getString(R.string.bottom_scale_auto, auto) else getString(R.string.bottom_scale_auto_none)
            else -> if (auto != null) getString(R.string.bottom_scale_manual, manual, auto) else getString(R.string.bottom_scale_manual_none, manual)
        }
    }

    /** Off leaves the second screen to other apps while a game runs; the next game started uses it. */
    private fun chooseBottom() = pick(R.string.bottom_screen_title, listOf(true, false), BottomScreenSettings.enabled(this),
        { getString(if (it) R.string.bottom_screen_on else R.string.bottom_screen_off) }) {
        BottomScreenSettings.setEnabled(this, it)
        renderBottom()
    }

    /** Auto (the same physical size as a game pixel on the top screen) or a whole number; the next game started uses it. */
    private fun chooseBottomScale() {
        val auto = autoBottomScale()
        pick(R.string.bottom_scale_title, listOf<Int?>(null) + BottomScreenSettings.SCALES, BottomScreenSettings.scaleOverride(this), {
            when {
                it != null -> getString(R.string.bottom_scale_option, it)
                auto != null -> getString(R.string.bottom_scale_option_auto, auto)
                else -> getString(R.string.bottom_scale_option_auto_none)
            }
        }) {
            BottomScreenSettings.setScaleOverride(this, it)
            renderBottom()
        }
    }

    /**
     * The language of the app. Screens already open keep their old texts, so the
     * app goes back to the library to show every screen in the new language.
     */
    private fun chooseLanguage() = pick(R.string.language_title, AppLanguage.entries.toList(), Language.get(this),
        { getString(languageName(it)) }) {
        if (it == Language.get(this)) return@pick
        Language.set(this, it)
        Language.apply(this)
        startActivity(Intent(this, LibraryActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TASK))
        finish()
    }

    private fun languageName(language: AppLanguage) = when (language) {
        AppLanguage.SYSTEM -> R.string.language_system
        AppLanguage.ENGLISH -> R.string.language_english
        AppLanguage.SPANISH -> R.string.language_spanish
    }

    private fun renderAutoState() {
        autoSaveSummary.text = getString(if (AutoState.save(this)) R.string.auto_save_on else R.string.auto_save_off)
        autoLoadSummary.text = getString(if (AutoState.load(this)) R.string.auto_load_on else R.string.auto_load_off)
    }

    private fun chooseAutoSave() = pick(R.string.auto_save_title, listOf(true, false), AutoState.save(this),
        { getString(if (it) R.string.auto_save_on else R.string.auto_save_off) }) {
        AutoState.setSave(this, it)
        renderAutoState()
    }

    private fun chooseAutoLoad() = pick(R.string.auto_load_title, listOf(true, false), AutoState.load(this),
        { getString(if (it) R.string.auto_load_on else R.string.auto_load_off) }) {
        AutoState.setLoad(this, it)
        renderAutoState()
    }

    override fun onStop() {
        RetroAchievements.removeStateListener(raListener)
        super.onStop()
    }
}
