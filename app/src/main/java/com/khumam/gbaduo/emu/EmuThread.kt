package com.khumam.gbaduo.emu

import android.os.Process
import android.util.Log
import com.khumam.gbaduo.achievements.AchievementList
import com.khumam.gbaduo.achievements.RetroAchievements
import com.khumam.gbaduo.cheats.GameCheats
import com.khumam.gbaduo.frontend.FrontendSession
import com.khumam.gbaduo.frontend.Frontends
import com.khumam.gbaduo.frontend.LoadedGame
import com.khumam.gbaduo.frontend.NativeTopScreenCore
import com.khumam.gbaduo.frontend.TopScreenController
import com.khumam.gbaduo.frontend.TopScreenView
import com.khumam.gbaduo.screens.ScreenProfile
import java.io.File

/**
 * Owns the native core for one play session. Runs frames paced to the GBA's
 * native rate (or faster under fast-forward) on its own thread.
 */
class EmuThread(
    romBytes: ByteArray,
    private val savePath: String,
    private val gameView: GameView,
    private val audioOut: AudioOut,
    private val input: InputMapper,
    private val cheatGeneration: Long,
) : Thread("gbaduo-emu") {

    @Volatile private var running = false
    @Volatile var paused = false

    /** The game left the foreground: it stops at once, without asking [PauseGate]. */
    @Volatile var away = false
    @Volatile var ffMultiplier = 2

    /** While rewinding, how many frames back each shown frame steps (1 is real time). */
    @Volatile var rewindMultiplier = 1

    /** Hardcore mode: no fast-forward, no rewind, no save or load states. Set before [start]. */
    @Volatile var hardcore = false

    /** Keep a rewind history ([REWIND_FRAMES]) so holding the rewind key goes back in time. Set before [start]. */
    @Volatile var rewindEnabled = false
    private var rewindOn = false
    @Volatile private var cheatLockRequested = false
    private var cheatLockApplied = false

    /** Can be requested from Settings while the current game is running. */
    fun requestCheatLock() {
        cheatLockRequested = true
    }

    /** Called on the emulation thread if mGBA rejects any enabled cheat set. */
    var onCheatsRejected: (() -> Unit)? = null

    private val frameNanos = (1_000_000_000.0 / 59.7275).toLong()

    /** Only until the core has its own copy: a whole ROM (up to 32 MB) shouldn't be held twice. */
    @Volatile private var romBytes: ByteArray? = romBytes

    private val pendingSaveState = java.util.concurrent.atomic.AtomicReference<StateRequest?>(null)
    @Volatile var lastStateResult: Boolean? = null

    @Volatile var loaded = false
        private set

    /**
     * Called on this thread when the game's save data may have changed on disk: the
     * save file's size or time changed (checked every [SAVE_CHECK_FRAMES]), or a save
     * state was written. Used to copy saves out to the save folder.
     */
    @Volatile var onSaveDataChanged: (() -> Unit)? = null

    /** Called on this thread as it ends, after the core is unloaded (its save written): every time, even after a failure. */
    @Volatile var onStopped: (() -> Unit)? = null

    /** Where Auto save writes the state when the game stops or leaves the screen; null is off. Ignored in hardcore. */
    @Volatile var autoSavePath: String? = null

    /** A state loaded once as the game starts (Auto load); null or missing file is a normal start. Ignored in hardcore. */
    @Volatile var autoLoadPath: String? = null

    @Volatile private var autoSaveRequested = false

    /** Thread-safe; writes [autoSavePath] on the emu thread, even while paused. */
    fun requestAutoSave() {
        if (autoSavePath != null) autoSaveRequested = true
    }

    /** Frames the core has run since the game started, fast-forwarded ones included; read by the performance overlay. */
    @Volatile var framesRun = 0L
        private set

    private val saveFile = File(savePath)
    private var saveSeen = 0L to 0L
    private var framesSinceSaveCheck = 0

    /** Both screens (the bottom one if the frontend has it to draw on). Set before [start]. */
    @Volatile lateinit var screens: ScreenProfile

    private val screensNow = java.util.concurrent.atomic.AtomicReference<ScreenProfile?>(null)

    /** Any thread: the bottom screen appeared, went away or was switched off; the frontend hears of it between loops. */
    fun screensChanged(screens: ScreenProfile) {
        screensNow.set(screens)
    }

    /** Called on this thread once the game is loaded, with its frontend (see [Frontends]), before the first frame. */
    @Volatile var onFrontendStarted: ((FrontendSession) -> Unit)? = null

    /** The top screen: the whole frame, or what the frontend asks for (the battle split, a menu's hold). */
    private val topScreen = TopScreenController(NativeTopScreenCore, object : TopScreenView {
        override fun setVideoSize(width: Int, height: Int) = gameView.setVideoSize(width, height)
        override fun setAspectOverride(aspect: AspectRatio?) = gameView.setAspectOverride(aspect)
    })

    override fun run() {
        // Above the UI work: on a device with two fast cores this keeps the frame loop (and the speaker it feeds) from
        // being pushed onto a slow core or behind other threads. Same level Android gives display work.
        runCatching { Process.setThreadPriority(Process.THREAD_PRIORITY_URGENT_DISPLAY) }
        try {
            play()
        } finally {
            onStopped?.invoke()
        }
    }

    private fun play() {
        loaded = loadCore()
        if (!loaded) return
        val game = LoadedGame(NativeCore.gameCode(), NativeCore.rawRead8(ROM_REVISION), NativeCore::rawRead8, NativeCore::rawRead32)
        val screens = screens
        Log.i(TAG, "screens: ${screens.describe()}")
        val frontend = Frontends.forGame(game).start(game, screens)
        gameView.setTopFit(frontend.topFit)
        onFrontendStarted?.invoke(frontend)
        saveSeen = saveFile.length() to saveFile.lastModified()
        RetroAchievements.gameStarted(hardcore, File(saveFile.parentFile, AchievementList.FILE_NAME))

        gameView.setVideoSize(NativeCore.videoWidth(), NativeCore.videoHeight())
        gameView.frameBuffer = NativeCore.videoBuffer()
        audioOut.start()
        running = true
        loadAutoState()
        if (!enforceCheatLock()) applyCheats()
        rewindOn = rewindEnabled && !hardcore
        if (rewindOn) NativeCore.setRewind(REWIND_FRAMES)

        var nextFrameAt = System.nanoTime()
        var audioPaused = false
        val pauseGate = PauseGate(RetroAchievements::canPause)
        var wasRewinding = false
        while (running) {
            enforceCheatLock()
            if (autoSaveRequested) writeAutoState()
            if (away || pauseGate.pauseNow(paused)) {
                if (!audioPaused) {
                    audioPaused = true
                    audioOut.pause() // what is queued waits for the game instead of playing on after it stopped
                }
                RetroAchievements.paused()
                Thread.sleep(16)
                nextFrameAt = System.nanoTime()
                continue
            }
            if (audioPaused) {
                audioPaused = false
                if (!wasRewinding) audioOut.resume() // still rewinding: the speaker stays quiet until it ends
            }
            servicePendingStateRequest()

            // Rewinding plays each earlier frame forward again; its sound is that frame's, so it is dropped.
            val rewinding = rewindOn && input.rewind()
            if (rewinding != wasRewinding) {
                wasRewinding = rewinding
                if (rewinding) {
                    audioOut.pause()
                } else {
                    audioOut.resume()
                    RetroAchievements.timeJumped()
                }
            }
            val fastForward = input.fastForward()
            val speed = if (fastForward && !hardcore && !rewinding) ffMultiplier.coerceAtLeast(2) else 1

            screensNow.getAndSet(null)?.let { now ->
                Log.i(TAG, "screens changed: ${now.describe()}")
                frontend.screensChanged(now)
            }
            topScreen.apply()
            repeat(speed) {
                enforceCheatLock()
                if (rewinding) {
                    // Back to where an earlier frame started, then run it: the picture is [rewindMultiplier] frames
                    // earlier. With no history left the game holds still on its oldest frame.
                    var stepped = false
                    repeat(rewindMultiplier.coerceIn(1, MAX_REWIND_SPEED)) { if (NativeCore.rewindStep()) stepped = true }
                    if (!stepped) return@repeat
                    NativeCore.runFrame(input.keys())
                    framesRun++
                    audioOut.discard()
                    return@repeat
                }
                if (rewindOn) NativeCore.rewindPush()
                NativeCore.runFrame(input.keys())
                framesRun++
                RetroAchievements.frame()
                audioOut.pump(speed)
            }
            if (rewinding) RetroAchievements.paused() // replayed frames are not new progress
            gameView.postFrame()
            topScreen.step(frontend.afterFrames())

            checkSaveFile()

            nextFrameAt += frameNanos / speed
            val sleepNanos = nextFrameAt - System.nanoTime()
            if (sleepNanos > 0) {
                Thread.sleep(sleepNanos / 1_000_000, (sleepNanos % 1_000_000).toInt())
            } else {
                nextFrameAt = System.nanoTime()
            }
        }

        frontend.stop()
        writeAutoState() // before the core is unloaded
        audioOut.stop()
        RetroAchievements.gameStopped()
        NativeCore.unload()
    }

    /** mGBA writes the save file itself shortly after the game saves; notice when it has. */
    private fun checkSaveFile() {
        if (++framesSinceSaveCheck < SAVE_CHECK_FRAMES) return
        framesSinceSaveCheck = 0
        val now = saveFile.length() to saveFile.lastModified()
        if (now != saveSeen) {
            saveSeen = now
            onSaveDataChanged?.invoke()
        }
    }

    /** In its own frame so nothing in [run] keeps the ROM reachable once the core has copied it. */
    private fun loadCore(): Boolean {
        val rom = romBytes ?: return false
        romBytes = null
        return NativeCore.load(rom, savePath)
    }

    private fun applyCheats() {
        val gameDir = saveFile.parentFile ?: return
        var rejected = false
        for ((source, lines) in GameCheats(gameDir, cheatGeneration).groups()) {
            if (enforceCheatLock()) break
            if (!NativeCore.addCheatSet(lines.toTypedArray())) {
                Log.w(TAG, "mGBA rejected cheats from $source")
                rejected = true
            }
        }
        if (rejected) onCheatsRejected?.invoke()
    }

    private fun enforceCheatLock(): Boolean {
        if (!cheatLockApplied && (hardcore || cheatLockRequested)) {
            NativeCore.blockCheats()
            cheatLockApplied = true
        }
        return cheatLockApplied
    }

    private fun loadAutoState() {
        val path = autoLoadPath?.takeIf { !hardcore && File(it).isFile } ?: return
        if (!NativeCore.loadState(path)) Log.w(TAG, "could not load the auto state")
    }

    /** Written beside the target and renamed over it, so a failed or interrupted write never leaves a half state. */
    private fun writeAutoState() {
        autoSaveRequested = false
        val path = autoSavePath?.takeIf { !hardcore } ?: return
        val target = File(path)
        val temp = File("$path.tmp")
        target.parentFile?.mkdirs()
        if (NativeCore.saveState(temp.absolutePath) && temp.renameTo(target)) return
        temp.delete()
        Log.w(TAG, "could not save the auto state")
    }

    private class StateRequest(val path: String, val save: Boolean, val onDone: ((Boolean) -> Unit)?)

    /** Thread-safe; services the request on the emu thread between frames. [onDone] runs there with the core's result. */
    fun requestState(path: String, save: Boolean, onDone: ((Boolean) -> Unit)? = null) {
        pendingSaveState.set(StateRequest(path, save, onDone))
    }

    private fun servicePendingStateRequest() {
        val request = pendingSaveState.getAndSet(null) ?: return
        if (hardcore) { // the menus and hotkeys already refuse; this is the backstop
            request.onDone?.invoke(false)
            return
        }
        val (path, save) = request.path to request.save
        val ok = if (save) NativeCore.saveState(path) else NativeCore.loadState(path)
        lastStateResult = ok
        if (save && ok) onSaveDataChanged?.invoke()
        if (!save && ok) RetroAchievements.timeJumped()
        request.onDone?.invoke(ok)
    }

    fun shutdown() {
        running = false
    }

    private companion object {
        const val TAG = "EmuThread"

        /** The ROM header's version byte (which release of a game). */
        const val ROM_REVISION = 0x080000BCL

        /** About every 3 seconds. */
        const val SAVE_CHECK_FRAMES = 180

        /** How far back rewind goes: one state per frame, about 15 seconds. */
        const val REWIND_FRAMES = 900

        const val MAX_REWIND_SPEED = 4
    }
}
