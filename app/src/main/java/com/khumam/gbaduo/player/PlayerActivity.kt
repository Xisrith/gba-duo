package com.khumam.gbaduo.player

import android.app.Activity
import android.net.Uri
import android.os.Bundle
import android.os.SystemClock
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup
import android.widget.Toast
import com.khumam.gbaduo.R
import com.khumam.gbaduo.achievements.AchievementPopups
import com.khumam.gbaduo.achievements.HardcoreMode
import com.khumam.gbaduo.achievements.RetroAchievements
import com.khumam.gbaduo.companion.WideMode
import com.khumam.gbaduo.companion.CompanionMode
import com.khumam.gbaduo.companion.CompanionSettings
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
import com.khumam.gbaduo.gen3.Gen3BattleSurface
import com.khumam.gbaduo.gen3.Gen3Game
import com.khumam.gbaduo.library.GameTitle
import com.khumam.gbaduo.library.GameMarksStore
import com.khumam.gbaduo.library.RomArchive
import com.khumam.gbaduo.library.RomHeader
import com.khumam.gbaduo.library.RomIndex
import com.khumam.gbaduo.controls.ControlPrefs
import com.khumam.gbaduo.controls.TouchControlsSettings
import com.khumam.gbaduo.controls.HotkeyAction
import com.khumam.gbaduo.emu.KeyResult
import com.khumam.gbaduo.screens.BottomScreen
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

    /** The bottom screen; null on one screen, or when Settings leaves the second screen alone. */
    private var bottomScreen: BottomScreen? = null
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
        GameMarksStore.setLastTitle(this, GameTitle.display(romFileName, header.title))   // the second screen's clock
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
        val ambientOn = storage.settings.getString(GameSettingsKeys.AMBIENT) == GameSettingsKeys.AMBIENT_ON
        gameView.setAmbient(ambientOn)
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
        emu.wideMode = when (storage.settings.getString(GameSettingsKeys.WIDE)) {
            GameSettingsKeys.WIDE_ON -> WideMode.WIDE
            GameSettingsKeys.WIDE_EXTRA -> WideMode.EXTRA
            else -> WideMode.OFF
        }
        emu.ambientOn = ambientOn
        saveMirror?.let { mirror ->
            emu.onSaveDataChanged = mirror::requestOut
            // After the core is unloaded, so the save it writes on the way out is included.
            emu.onStopped = { mirror.finish() }
        }
        openBottomScreen(header, romBytes)
        emu.start()
        perfOverlay = PerfOverlayView(findViewById(android.R.id.content) as android.widget.FrameLayout, PerfOverlaySettings.default(this)) { emu.framesRun }
            .also { it.attach() }
        if (TouchControlsSettings.enabled(this)) addTouchController(gameView)

        // The quick menu talks to the core, so wait until the emu thread has loaded it.
        waitForLoadThenSetUp(gameView, storage)
    }

    /**
     * The bottom screen, when the device has one and Settings doesn't leave it alone: the Gen III games' own screens
     * ([Gen3BattleSurface], drawn on its own thread from the snapshot channel), plain black for every other game.
     */
    private fun openBottomScreen(header: RomHeader, rom: ByteArray) {
        if (CompanionSettings.mode(this) == CompanionMode.OFF) return
        val display = Screens.bottom(this) ?: return
        val gen3 = rom.getOrNull(ROM_REVISION)
            ?.let { Gen3Game.detect(header.gameCode, it.toInt() and 0xFF) }
            ?.let { Gen3BattleSurface(this) }
        bottomScreen = BottomScreen.open(this, display, gen3, onKey = ::handleKeyEvent) ?: return
        emu.gen3Surface = gen3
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

    /** True while the bottom screen is put away because the game left the foreground (Home). */
    private var bottomAway = false

    /** Home or the menu button: the game goes to the background, so the bottom screen goes with it instead of staying on. */
    override fun onStop() {
        bottomScreen?.let { it.hide(); bottomAway = true }
        super.onStop()
    }

    /** Back in the foreground: bring the bottom screen back. */
    override fun onStart() {
        super.onStart()
        if (!bottomAway) return
        bottomAway = false
        if (bottomScreen?.reshow() == false) bottomScreen = null
    }

    /** When this screen last came to the front, for the playtime total; 0 while it is not in front. */
    private var resumedAtMs = 0L

    override fun onPause() {
        if (resumedAtMs != 0L) {
            GameMarksStore.addPlaytime(this, SystemClock.elapsedRealtime() - resumedAtMs)
            resumedAtMs = 0L
        }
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
        resumedAtMs = SystemClock.elapsedRealtime()
        if (::emu.isInitialized) {
            emu.paused = false
            emu.away = false
        }
    }

    override fun onDestroy() {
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

        /** The GBA header's version byte (a ROM offset), which tells the Gen III releases apart. */
        private const val ROM_REVISION = 0xBC
    }
}
