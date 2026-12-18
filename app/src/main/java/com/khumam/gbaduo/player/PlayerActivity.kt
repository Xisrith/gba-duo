package com.khumam.gbaduo.player

import android.app.Activity
import android.hardware.display.DisplayManager
import android.net.Uri
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.Display
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup
import android.widget.Toast
import com.khumam.gbaduo.R
import com.khumam.gbaduo.achievements.AchievementPopups
import com.khumam.gbaduo.achievements.HardcoreMode
import com.khumam.gbaduo.achievements.RetroAchievements
import com.khumam.gbaduo.emu.AspectSettings
import com.khumam.gbaduo.emu.AudioOut
import com.khumam.gbaduo.emu.ColorSettings
import com.khumam.gbaduo.emu.EmuThread
import com.khumam.gbaduo.emu.GameView
import com.khumam.gbaduo.emu.InputMapper
import com.khumam.gbaduo.emu.PerfOverlaySettings
import com.khumam.gbaduo.emu.ScaleSettings
import com.khumam.gbaduo.emu.ShaderChoice
import com.khumam.gbaduo.emu.ShaderSettings
import com.khumam.gbaduo.emu.TiltShiftSettings
import com.khumam.gbaduo.library.GameTitle
import com.khumam.gbaduo.library.GameMarksStore
import com.khumam.gbaduo.library.RomArchive
import com.khumam.gbaduo.library.RomHeader
import com.khumam.gbaduo.library.RomIndex
import com.khumam.gbaduo.controls.ControlPrefs
import com.khumam.gbaduo.controls.TouchControlsSettings
import com.khumam.gbaduo.controls.HotkeyAction
import com.khumam.gbaduo.emu.KeyResult
import com.khumam.gbaduo.frontend.FrontendSession
import com.khumam.gbaduo.frontend.TopFit
import com.khumam.gbaduo.screens.BottomScreen
import com.khumam.gbaduo.screens.BottomScreenSettings
import com.khumam.gbaduo.screens.BottomSurface
import com.khumam.gbaduo.screens.ScreenProfile
import com.khumam.gbaduo.screens.Screens
import com.khumam.gbaduo.storage.GameSettingsKeys
import com.khumam.gbaduo.storage.GameStorage
import com.khumam.gbaduo.storage.LegacyMigration
import com.khumam.gbaduo.storage.SaveMirror

class PlayerActivity : Activity() {

    private lateinit var input: InputMapper

    /** Read once as the game starts; see [HardcoreMode]. */
    private val hardcore by lazy { HardcoreMode.enabled(this) }
    private lateinit var emu: EmuThread
    private var stopHardcoreObserver: (() -> Unit)? = null
    private lateinit var audioOut: AudioOut
    private var quickMenu: QuickMenu? = null
    private var hotkeys: HotkeyActions? = null
    private var playerNotes: PlayerNotes? = null

    /** The bottom screen; null on one screen, and while the bottom screen is off or gone. */
    private var bottomScreen: BottomScreen? = null

    /** What the bottom screen shows; written on the main thread, read by the emu thread as the frontend starts. */
    @Volatile private var bottomSurface: BottomSurface? = null

    /** The game's frontend once the emu thread has started it (the emu thread writes it). */
    @Volatile private var session: FrontendSession? = null

    /** Both screens as the game has them now (main thread). */
    private lateinit var screens: ScreenProfile

    /** Settings > Screens, read as the game starts: off leaves the second display to Android. */
    private var bottomEnabled = true

    /** Settings > Screens > Bottom pixel size; null: Auto. */
    private var bottomScaleOverride: Int? = null

    /** The bottom screen coming, going, or being switched off or on while the game runs. */
    private val displayListener = object : DisplayManager.DisplayListener {
        override fun onDisplayAdded(displayId: Int) = displayEvent()
        override fun onDisplayRemoved(displayId: Int) = displayEvent()
        override fun onDisplayChanged(displayId: Int) {
            if (displayId != Screens.TOP) displayEvent()
        }
    }

    private val mainHandler = Handler(Looper.getMainLooper())

    /**
     * Looks again a moment after a display event while the bottom screen is there but off: a screen switched back on
     * comes back as "added" while still off, and Android does not always send the change to on that follows (GammaOS
     * on the Retroid Pocket Duo Lite drops it every other time).
     */
    private val recheck = Runnable {
        rechecks++
        updateBottomScreen()
    }
    private var rechecks = 0
    private var achievementPopups: AchievementPopups? = null
    private var saveMirror: SaveMirror? = null
    private var perfOverlay: PerfOverlayView? = null
    private var touchController: TouchControllerView? = null

    /** This game's shader, from its `settings.json`; Off until the player picks one. */
    private var savedShader: ShaderChoice = ShaderChoice.OFF

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.decorView.systemUiVisibility = (
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY or
                View.SYSTEM_UI_FLAG_LAYOUT_STABLE or
                View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION or
                View.SYSTEM_UI_FLAG_HIDE_NAVIGATION or
                View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN or
                View.SYSTEM_UI_FLAG_FULLSCREEN
            )
        setContentView(R.layout.activity_player)
        // RetroAchievements: logs in with the stored token (if any) and shows popups over the game.
        RetroAchievements.init(this)
        achievementPopups = AchievementPopups(findViewById(android.R.id.content) as android.widget.FrameLayout, hardcore).also { it.attach() }

        val romUriString = intent.getStringExtra(EXTRA_ROM_URI)
        val romFileName = intent.getStringExtra(EXTRA_ROM_FILE_NAME)
        if (romUriString == null || romFileName == null) {
            finish()
            return
        }

        // A zip is unpacked here: the core gets the ROM's own bytes either way.
        val rom = runCatching {
            contentResolver.openInputStream(Uri.parse(romUriString))?.use { RomArchive.readRom(romFileName, it) }
        }.getOrNull()
        if (rom == null) {
            Toast.makeText(this, getString(R.string.load_failed, romFileName), Toast.LENGTH_SHORT).show()
            finish()
            return
        }
        val romBytes = rom.bytes
        GameMarksStore.recordPlayed(this, romFileName)   // feeds the home screen's Recent filter

        // Everything about this game lives in one folder keyed by platform + ROM CRC.
        // mGBA's own CRC32 is over the same bytes, so this matches NativeCore.crc32().
        val header = RomHeader.parse(rom.fileName, romBytes.copyOf(minOf(romBytes.size, RomHeader.SIZE)))
        val crc32 = RomIndex.crc32Of(romBytes)
        val storage = GameStorage.forGame(filesDir, header.platform, header.title, header.gameCode, crc32)
        LegacyMigration.migrate(filesDir, romFileName, crc32, storage)
        storage.ensureDirs()
        // Shaders used to be one app-wide choice; they are per game now (Library > Game settings).
        getSharedPreferences("player", MODE_PRIVATE).edit().remove("shader_id").apply()
        savedShader = ShaderSettings.forGame(this, storage.settings)

        // With a save folder set, take in newer saves from it (another device) before the
        // core opens game.sav, then mirror changes out while playing.
        saveMirror = SaveMirror.forGame(this, storage, romFileName)?.also { mirror ->
            mirror.onUnavailable = {
                runOnUiThread { Toast.makeText(this, R.string.save_folder_unavailable, Toast.LENGTH_LONG).show() }
            }
            mirror.syncIn()
        }

        val controls = ControlPrefs.load(this)
        input = InputMapper(controls)
        audioOut = AudioOut()
        val gameView = findViewById<GameView>(R.id.game_view)
        gameView.setShader(savedShader)
        gameView.onShaderError = { message -> Toast.makeText(this, getString(R.string.shader_start_failed, message), Toast.LENGTH_LONG).show() }
        gameView.setColorCorrection(ColorSettings.forGame(this, storage.settings))
        gameView.setIntegerScaling(ScaleSettings.integer(this))
        gameView.setAspectRatio(AspectSettings.default(this))
        gameView.setTiltShift(TiltShiftSettings.default(this))
        val cheatAccess = HardcoreMode.cheatAccess(this)
        emu = EmuThread(romBytes, storage.saveFile.absolutePath, gameView, audioOut, input, cheatAccess.generation)
        emu.hardcore = hardcore
        // No history to keep (and no cost) when no key can rewind.
        emu.rewindEnabled = controls.actions.containsKey(HotkeyAction.REWIND)
        stopHardcoreObserver = HardcoreMode.observe(this) { enabled -> if (enabled) emu.requestCheatLock() }
        if (cheatAccess.blocked || HardcoreMode.cheatAccess(this) != cheatAccess) emu.requestCheatLock()
        emu.onCheatsRejected = {
            runOnUiThread {
                if (!isFinishing) Toast.makeText(this, R.string.cheats_rejected, Toast.LENGTH_LONG).show()
            }
        }
        if (AutoState.save(this)) emu.autoSavePath = storage.autoState.absolutePath
        if (AutoState.load(this)) emu.autoLoadPath = storage.autoState.absolutePath
        saveMirror?.let { mirror ->
            emu.onSaveDataChanged = mirror::requestOut
            // After the core is unloaded, so the save it writes on the way out is included.
            emu.onStopped = { mirror.finish() }
        }
        bottomEnabled = BottomScreenSettings.enabled(this)
        bottomScaleOverride = BottomScreenSettings.scaleOverride(this)
        screens = openBottomScreen(bottomDisplay())
        emu.screens = screens
        emu.onFrontendStarted = { started ->
            session = started
            bottomSurface?.show(started)
        }
        getSystemService(DisplayManager::class.java).registerDisplayListener(displayListener, mainHandler)
        emu.start()
        perfOverlay = PerfOverlayView(findViewById(android.R.id.content) as android.widget.FrameLayout, PerfOverlaySettings.default(this)) { emu.framesRun }
            .also { it.attach() }
        if (TouchControlsSettings.enabled(this)) addTouchController(gameView)

        // The quick menu talks to the core, so wait until the emu thread has loaded it.
        waitForLoadThenSetUp(gameView, storage)
    }

    /**
     * The bottom screen on [display] (null: none): what the game's frontend draws there ([BottomSurface], on its own
     * thread), black for a game whose frontend draws nothing. Returns both screens as the game has them now (no bottom
     * screen when it could not open).
     */
    private fun openBottomScreen(display: Display?): ScreenProfile {
        val profile = Screens.profile(this, display, bottomScaleOverride)
        if (display == null) return profile
        val surface = BottomSurface(this, profile.bottomScale!!)
        bottomScreen = BottomScreen.open(this, display, surface, onKey = ::handleKeyEvent)
            ?: return Screens.profile(this, null, bottomScaleOverride)
        bottomSurface = surface
        session?.let(surface::show)
        return profile
    }

    /** The bottom screen the game may use now: none when Settings > Screens has it off. */
    private fun bottomDisplay(): Display? = if (bottomEnabled) Screens.bottom(this) else null

    /** A display came, went, or changed: a fresh round of [recheck]s. */
    private fun displayEvent() {
        rechecks = 0
        updateBottomScreen()
    }

    /**
     * After a display came, went, or was switched off or on: the bottom screen opened, closed or opened again (another
     * size) as needed, and the frontend told. Waits while the game is in the background ([onStart] catches up).
     */
    private fun updateBottomScreen() {
        if (bottomAway || isFinishing || isDestroyed) return
        val display = bottomDisplay()
        mainHandler.removeCallbacks(recheck)
        if (display == null && bottomEnabled && Screens.bottomOff(this) && rechecks < RECHECKS) {
            mainHandler.postDelayed(recheck, RECHECK_MS)
        }
        val now = Screens.profile(this, display, bottomScaleOverride)
        if (now == screens && (bottomScreen != null) == (display != null)) return
        bottomScreen?.dismiss()
        bottomScreen = null
        bottomSurface = null
        screens = openBottomScreen(display)
        emu.screensChanged(screens)
    }

    /** Settings > Controller > Touch controller: the on-screen GBA buttons, just above the game picture. */
    private fun addTouchController(gameView: GameView) {
        val root = gameView.parent as ViewGroup
        val view = TouchControllerView(this, TouchControlsSettings.positions(this),
            onKeys = { input.touchKeys = it }, onMenu = ::openQuickMenu)
        root.addView(view, root.indexOfChild(gameView) + 1, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
        touchController = view
    }

    private fun waitForLoadThenSetUp(gameView: GameView, storage: GameStorage) {
        gameView.post(object : Runnable {
            override fun run() {
                if (!emu.isAlive) return
                if (emu.loaded) {
                    quickMenu = QuickMenu(
                        context = this@PlayerActivity,
                        emu = emu,
                        states = SaveStates(storage),
                        initialShader = savedShader,
                        initialTilt = TiltShiftSettings.default(this@PlayerActivity),
                        initialIntegerScaling = ScaleSettings.integer(this@PlayerActivity),
                        integerScalingFixed = { session?.topFit == TopFit.FIT_HEIGHT },
                        hardcore = hardcore,
                        onSetFfSpeed = { emu.ffMultiplier = it },
                        onSetRewindSpeed = { emu.rewindMultiplier = it },
                        onSetShader = { savedShader = it; storage.settings.put(GameSettingsKeys.SHADER, it.id); gameView.setShader(it) },
                        onSetTiltShift = { TiltShiftSettings.setDefault(this@PlayerActivity, it); gameView.setTiltShift(it) },
                        onSetIntegerScaling = { ScaleSettings.setInteger(this@PlayerActivity, it); gameView.setIntegerScaling(it) },
                        onQuit = { finish() },
                        achievements = RetroAchievements::achievements,
                    )
                    val notes = PlayerNotes(findViewById(android.R.id.content) as android.widget.FrameLayout).also { playerNotes = it }
                    hotkeys = HotkeyActions(
                        activity = this@PlayerActivity, emu = emu, states = SaveStates(storage), storage = storage, hardcore = hardcore,
                        quickMenu = quickMenu!!, notes = notes, onQuit = { finish() },
                    )
                } else {
                    gameView.postDelayed(this, 16)
                }
            }
        })
    }

    /** Shared by this activity and the bottom screen, so the game gets the controller whichever window has focus. */
    private fun handleKeyEvent(event: KeyEvent): Boolean {
        val down = when (event.action) {
            KeyEvent.ACTION_DOWN -> true
            KeyEvent.ACTION_UP -> false
            else -> return false
        }
        if (event.keyCode == KeyEvent.KEYCODE_BACK) {
            if (down && event.repeatCount == 0) openQuickMenu()
            return true
        }
        if (!::input.isInitialized) return false
        return when (val result = input.onKey(event.keyCode, down, event.repeatCount)) {
            KeyResult.Ignored -> false
            KeyResult.Consumed -> true
            is KeyResult.Action -> {
                perform(result.action)
                true
            }
        }
    }

    /** Lifts held keys first, so nothing stays pressed while the menu has the focus. */
    private fun openQuickMenu() {
        if (::input.isInitialized) input.releaseAll()
        touchController?.releaseAll()
        quickMenu?.show()
    }

    private fun perform(action: HotkeyAction) {
        if (action == HotkeyAction.QUICK_MENU) return openQuickMenu()
        // A dialog (exit) takes the focus: lift what's held first.
        if (action == HotkeyAction.EXIT) input.releaseAll()
        hotkeys?.perform(action)
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean =
        handleKeyEvent(event) || super.onKeyDown(keyCode, event)

    override fun onKeyUp(keyCode: Int, event: KeyEvent): Boolean =
        handleKeyEvent(event) || super.onKeyUp(keyCode, event)

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        // A key released after focus moved elsewhere would never reach us and stay held.
        if (!hasFocus && ::input.isInitialized) input.releaseAll()
    }

    /** True while the game is in the background (Home) and the bottom screen put away with it. */
    private var bottomAway = false

    /** Home or the menu button: the game goes to the background, so the bottom screen goes with it instead of staying on. */
    override fun onStop() {
        bottomScreen?.hide()
        bottomAway = true
        super.onStop()
    }

    /** Back in the foreground: bring the bottom screen back, and catch up with a display that came or went meanwhile. */
    override fun onStart() {
        super.onStart()
        if (!bottomAway) return
        bottomAway = false
        if (bottomScreen?.reshow() == false) {
            bottomScreen = null
            bottomSurface = null
        }
        if (::screens.isInitialized) displayEvent()
    }

    override fun onPause() {
        super.onPause()
        if (::emu.isInitialized) {
            emu.paused = true
            emu.away = true
            emu.requestAutoSave() // the app may be killed while in the background, so don't wait for onDestroy
        }
        saveMirror?.requestOut()
    }

    override fun onResume() {
        super.onResume()
        if (::emu.isInitialized) {
            emu.paused = false
            emu.away = false
        }
    }

    override fun onDestroy() {
        getSystemService(DisplayManager::class.java).unregisterDisplayListener(displayListener)
        mainHandler.removeCallbacks(recheck)
        stopHardcoreObserver?.invoke()
        achievementPopups?.detach()
        playerNotes?.remove()
        perfOverlay?.detach()
        if (::emu.isInitialized) {
            emu.shutdown()
            emu.join(1000)
        }
        if (::audioOut.isInitialized) audioOut.release()
        bottomScreen?.dismiss()
        super.onDestroy()
    }

    companion object {
        const val EXTRA_ROM_URI = "rom_uri"
        const val EXTRA_ROM_FILE_NAME = "rom_file_name"

        /** How often and how far apart [recheck] looks again: 3 seconds in all. */
        private const val RECHECKS = 12
        private const val RECHECK_MS = 250L
    }
}
