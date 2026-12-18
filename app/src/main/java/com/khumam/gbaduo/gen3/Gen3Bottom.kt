package com.khumam.gbaduo.gen3

import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.Paint
import android.graphics.PorterDuff
import android.graphics.Rect
import android.util.Log
import com.khumam.gbaduo.frontend.BottomPainter
import com.khumam.gbaduo.frontend.BottomTarget
import com.khumam.gbaduo.screens.BottomFit
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * The Gen III games' bottom screen, drawn on the bottom screen's render thread from the snapshot channel: the app's
 * main thread (which also delivers the controller's buttons to the game) does nothing per frame.
 *
 * It shows the game's own art: the battle's windows rebuilt from the ROM's frames, fonts and colours ([BattleScreen]),
 * one GBA pixel as the screen profile's bottom scale ([resize]), the top screen's own pixel size; the Bag and the
 * party; the idle party outside them. The player's normal buttons drive the real game.
 *
 * Black where it has nothing of the game to show (before the player has a Pokémon, a release whose art is not mapped).
 */
class Gen3Bottom(private val battle: Gen3Battle) : BottomPainter {

    private var surfaceWidth = 0
    private var surfaceHeight = 0
    private var redraw = true
    private lateinit var target: BottomTarget

    private val slots = arrayOfNulls<ByteBuffer>(3)
    private var band: Bitmap? = null
    private var bandRows = 0
    private var mode: BattleMode? = null
    private var clear = false
    private val pixels = Paint().apply { isFilterBitmap = false }
    private val src = Rect()
    private val dst = Rect()

    /** Bottom pixels per GBA pixel ([com.khumam.gbaduo.screens.ScreenProfile.bottomScale]). */
    private var scale = 1

    override fun resize(widthPx: Int, heightPx: Int, scale: Int) {
        surfaceWidth = widthPx
        surfaceHeight = heightPx
        this.scale = scale
        party.scale = scale
        redraw = true
        val canvasWidth = widthPx / scale.coerceAtLeast(1)
        val canvasHeight = heightPx / scale.coerceAtLeast(1)
        if (canvasWidth != Gen3BattleLayout.WIDTH || canvasHeight != Gen3BattleLayout.HEIGHT) {
            // The battle, the Bag and the party are laid out for 213x160 only: centred on a bigger canvas, at a smaller
            // scale (or shrunk) on a smaller one (BottomFit).
            Log.i(TAG, "canvas ${canvasWidth}x$canvasHeight at scale $scale; the layout is ${Gen3BattleLayout.WIDTH}x${Gen3BattleLayout.HEIGHT}")
        }
    }

    /** Once a vsync: the newest snapshot, drawn when what it shows changed. */
    override fun frame(target: BottomTarget) {
        this.target = target
        val b = battle
        var buffer: ByteBuffer? = null
        bagPanel.prepare(b) // BAG v1: its art loads on its own thread before the Bag first opens
        val slot = Gen3Native.snapshotAcquire()
        if (slot >= 0) buffer = slots[slot] ?: Gen3Native.snapshotBuffer(slot)?.also { slots[slot] = it }
        if (buffer != null) {
            val flags = buffer.duplicate().order(ByteOrder.LITTLE_ENDIAN).getInt(Snapshot.OFF_FLAGS)
            mirroring = flags and Snapshot.FLAG_MIRROR != 0
            holding = flags and Snapshot.FLAG_HOLD != 0
        }
        if (mirroring) {
            renderMirror(b, buffer)
            return
        }
        if (mirrorShown) {
            bagPanel.reset() // BAG v1
            // Back from a menu: the last mirrored frame stays until the battle's next screen is steady (never the
            // screen from before the menu, never a cleared one in between).
            mirrorShown = false
            shown = null
            candidate = null
            candidateCount = 0
            afterMirror = true
            redraw = true
        }
        if (b.assets != null) renderFromAssets(b, buffer) else renderLive(buffer)
    }

    // ---- A full-screen menu, mirrored whole (the game's own frame) --------------------------------------------------

    private var mirroring = false
    /** The top holds its picture (a menu opening or closing): the bottom is never cleared meanwhile. */
    private var holding = false
    private var mirrorShown = false
    private var afterMirror = false
    private val mirrorFrame = Bitmap.createBitmap(Snapshot.BAND_WIDTH, Snapshot.BAND_MAX_ROWS, Bitmap.Config.ARGB_8888)
    private val party = com.khumam.gbaduo.gen3.party.PartyScreen() // PARTY v1
    private var mirrorPadding = Color.BLACK
    private val bagPanel = com.khumam.gbaduo.gen3.bag.BagPanel() // BAG v1

    /**
     * The game's whole frame at the biggest whole scale that fits, centred, the gap around it in one colour from the
     * game's palette RAM (the menu screen's own [MenuScreens.callbacks] entry, as the game shows it now, so it fades with
     * the frame); kept as it was while the game is on a screen that names none (a setup or the way back home).
     */
    private fun renderMirror(battle: Gen3Battle, buffer: ByteBuffer?) {
        // ---- PARTY v1 (gen3/party/PartyScreen.kt): the party menu rebuilt at scale 6 while it chooses; else the mirror.
        if (party.render(battle, buffer, redraw) { draw -> target.draw(draw) }) {
            mirrorShown = true
            redraw = false
            clear = false
            return
        }
        // BAG v1 (gen3/bag): the Bag's item list rebuilt at the bottom scale instead of the mirrored frame.
        if (bagPanel.update(battle, buffer)) {
            if (bagPanel.dirty || redraw) bagPanel.drawTo(target, surfaceWidth, surfaceHeight, scale)
            mirrorShown = true
            redraw = false
            clear = false
            return
        }
        if (buffer != null) {
            val view = buffer.duplicate()
            view.position(Snapshot.OFF_BAND)
            view.limit(Snapshot.OFF_BAND + Snapshot.BAND_WIDTH * Snapshot.BAND_MAX_ROWS * 4)
            mirrorFrame.copyPixelsFromBuffer(view.slice())
            val index = battle.mirrorPadding(buffer)
            if (index in 0 until Snapshot.PALETTE_SIZE / 2) {
                val c = buffer.duplicate().order(ByteOrder.LITTLE_ENDIAN).getShort(Snapshot.OFF_PALETTE + index * 2).toInt()
                mirrorPadding = gbaColor(c)
            }
        } else if (!redraw) {
            return
        }
        val drawn = target.draw { canvas ->
            canvas.drawColor(mirrorPadding, PorterDuff.Mode.SRC)
            // As big as fits (not a whole-number scale): on the 4:3 screen it fills the width, the padding
            // only above and below.
            val scale = minOf(surfaceWidth.toFloat() / Snapshot.BAND_WIDTH, surfaceHeight.toFloat() / Snapshot.BAND_MAX_ROWS)
            val w = Math.round(Snapshot.BAND_WIDTH * scale)
            val h = Math.round(Snapshot.BAND_MAX_ROWS * scale)
            val x = (surfaceWidth - w) / 2
            val y = (surfaceHeight - h) / 2
            blit(canvas, mirrorFrame, 0, 0, Snapshot.BAND_WIDTH, Snapshot.BAND_MAX_ROWS, x, y, x + w, y + h)
        }
        if (!drawn) return
        mirrorShown = true
        redraw = false
        clear = false
    }

    // ---- From the game's own art, preloaded (FR / LG / Emerald) ------------------------------------------------

    private var builder: BattleBandBuilder? = null
    private var builderFor: Gen3Battle? = null
    private var shown: BandState? = null
    private var candidate: BandState? = null
    private var candidateCount = 0
    private var lastCommands: BandState? = null
    private var screen: BattleScreen? = null
    private var screenFor: BattleWindows? = null
    /** The whole battle picture in GBA pixels, drawn at the bottom scale. */
    private val screenBitmap = Bitmap.createBitmap(Gen3BattleLayout.WIDTH, Gen3BattleLayout.HEIGHT, Bitmap.Config.ARGB_8888)
    private val stateBand = IntArray(BattleBandBuilder.WIDTH * BattleBandBuilder.ROWS)
    /** The command screen's band as the game last showed it: the dimmed commands, the level-up stats' frame. */
    private val commandsBand = IntArray(BattleBandBuilder.WIDTH * BattleBandBuilder.ROWS)

    /**
     * The battle's state from the newest snapshot, through a steadiness filter: a change of screen (message, commands,
     * moves, or the battle starting or ending) must hold for two snapshots, so a frame in between never shows; within
     * a screen (the message printing on, the cursor moving) a change shows at once. Drawn only when it changed.
     */
    private fun renderFromAssets(battle: Gen3Battle, buffer: ByteBuffer?) {
        if (builderFor !== battle) {
            builder = battle.newBandBuilder()
            builderFor = battle
            shown = null
            candidate = null
            lastCommands = null
            redraw = true
        }
        // MENU FADE (gen3/MenuFade.kt; the party and Bag screens fade their own pictures the same way): on the way into
        // or out of the Bag or the party screen the battle UI fades with the game frame by frame (the commands as the
        // player left them), never the empty message box the battle has meanwhile.
        if (buffer != null && battle.inMenuTransition(buffer)) {
            val fade = battle.game.menus?.let { MenuFade.of(buffer, it.paletteFade) } ?: MenuFade.CLEAR
            val picture = shown ?: lastCommands
            if (picture == null || (fade == fadeShown && !redraw)) return
            drawState(picture, fade)
            redraw = false
            clear = false
            return
        } else if (buffer != null) {
            val state = battle.bandState(buffer)
            if (!afterMirror && state?.mode == shown?.mode && (state == null) == (shown == null)) {
                candidate = state
                candidateCount = SCREEN_CHANGE_SNAPSHOTS
            } else if (state?.mode == candidate?.mode && (state == null) == (candidate == null) && candidateCount > 0) {
                candidate = state
                candidateCount++
            } else {
                candidate = state
                candidateCount = 1
            }
        }
        if (afterMirror) {
            if (candidateCount < SCREEN_CHANGE_SNAPSHOTS) return // the mirrored frame stays meanwhile
            afterMirror = false
        }
        val next = if (candidateCount >= SCREEN_CHANGE_SNAPSHOTS) candidate else shown
        // ---- OVERWORLD PARTY (gen3/party/PartyScreen.kt): outside the battle scene the idle party (before the game proper
        // or the first Pokémon the placeholder), faded with the game (false: a release without the party art, black).
        if (next == null && party.renderIdle(battle, buffer, redraw) { draw -> target.draw(draw) }) {
            shown = null
            redraw = false
            clear = false
            fadeShown = MenuFade.CLEAR
            return
        } else {
            party.idleHidden() // OVERWORLD PARTY: the bottom screen shows something else from here
        }
        if (next == null && holding) {
            // A menu's way in or out. Outside a battle the black screen, under the game's fade (MENU FADE). In a
            // battle what shows stays until the hold ends.
            if (shown == null && buffer != null) {
                val fade = battle.game.menus?.let { MenuFade.of(buffer, it.paletteFade) } ?: MenuFade.CLEAR
                if (fade != fadeShown || redraw) {
                    present(null, fade)
                    redraw = false
                    clear = fade.level == 0
                }
            }
            return
        }
        // Once in a fade (MENU FADE), the picture follows the game's fade until it is clear, whatever the battle's
        // controller says meanwhile.
        // OVERWORLD PARTY: and in a battle from its scene (its fade in and its fade out at the end, back to the idle party).
        var fade = if ((fadeShown.level > 0 || next != null) && buffer != null) {
            // (in a battle only a fade of all the palettes: not a move's animation)
            battle.game.menus?.let { MenuFade.of(buffer, it.paletteFade, allPalettes = next != null) } ?: MenuFade.CLEAR
        } else {
            fadeShown
        }
        // Between two fades (FR's battle end: a fast fade out, then a normal one) the game's fade reads clear for a
        // snapshot or two while the screen stays dark: a black picture stays black that long.
        if (fadeShown.level >= MenuFade.FULL - 1 && fade.level == 0 && darkGap < DARK_GAP_SNAPSHOTS) {
            fade = fadeShown
            darkGap++
        } else {
            darkGap = 0
        }
        if (fade != fadeShown) redraw = true
        if (next == shown && !redraw) return
        if (next == null && shown == null && clear && !redraw) return
        drawState(next, fade)
        shown = next
        redraw = false
        clear = next == null && fade.level == 0
    }

    private fun screenFor(windows: BattleWindows): BattleScreen =
        screen?.takeIf { screenFor === windows } ?: BattleScreen(windows).also { screen = it; screenFor = windows }

    private fun drawState(state: BandState?, fade: MenuFade = MenuFade.CLEAR) {
        val builder = builder ?: return
        val game = battle.game
        var backdrop = Color.TRANSPARENT
        if (state != null) {
            builder.build(state).copyInto(stateBand)
            if (state.mode == BattleMode.ACTION) lastCommands = state
            // The commands as the game last showed them (the prompt the move screen keeps in the text box: the game
            // has written the move's type over it by then); before the first command screen of the battle, as it will
            // show them (an empty text box).
            val commands = lastCommands?.takeIf { it.frameType == state.frameType } ?: BandState(BattleMode.ACTION, state.frameType)
            builder.build(commands).copyInto(commandsBand)
            val picture = screenFor(game.windows).compose(state, builder.backdrop, stateBand, commandsBand, builder, commands)
            screenBitmap.setPixels(picture, 0, Gen3BattleLayout.WIDTH, 0, 0, Gen3BattleLayout.WIDTH, Gen3BattleLayout.HEIGHT)
            backdrop = builder.backdrop
        } else {
            lastCommands = null
        }
        present(if (state != null) backdrop else null, fade)
    }

    /** The game's fade the bottom screen was last drawn with (MENU FADE). */
    private var fadeShown = MenuFade.CLEAR
    private var darkGap = 0

    /**
     * The battle picture at the bottom scale, centred on [backdrop] ([BottomFit]); null: black; [fade] laid over it all.
     */
    private fun present(backdrop: Int?, fade: MenuFade = MenuFade.CLEAR) {
        fadeShown = fade
        target.draw { canvas ->
            canvas.drawColor(Color.BLACK, PorterDuff.Mode.SRC)
            if (backdrop != null) {
                canvas.drawColor(backdrop)
                val at = BottomFit.place(Gen3BattleLayout.WIDTH, Gen3BattleLayout.HEIGHT, surfaceWidth, surfaceHeight, scale)
                blit(canvas, screenBitmap, 0, 0, Gen3BattleLayout.WIDTH, Gen3BattleLayout.HEIGHT, at.left, at.top, at.right, at.bottom)
            }
            fade.paint(canvas)
        }
    }

    // ---- From the game's live pixels (Ruby / Sapphire until their art is mapped) ------------------------------

    private val liveBand = IntArray(BattleBandBuilder.WIDTH * BattleBandBuilder.ROWS)
    /** The band as it last showed the command menu this battle: the dimmed menu while the battle talks. */
    private var menuCopy: IntArray? = null

    private fun renderLive(buffer: ByteBuffer?) {
        var fresh = false
        afterMirror = false
        if (buffer != null) {
            takeBand(buffer)
            mode = battle.mode(buffer)
            keepMenuCopy()
            fresh = true
        }
        val b = band
        val game = battle.game
        val m = mode
        val showing = bandRows >= BandWindow.BAND_ROWS && b != null && m != null
        if (!fresh && !redraw) return
        if (!showing && clear && !redraw) return
        var backdrop: Int? = null
        if (showing) {
            b!!.getPixels(liveBand, 0, BattleBandBuilder.WIDTH, 0, 0, BattleBandBuilder.WIDTH, BattleBandBuilder.ROWS)
            backdrop = liveBand[0] // the band's own backdrop
            val picture = screenFor(game.windows).composeLive(m!!, backdrop, liveBand, menuCopy)
            screenBitmap.setPixels(picture, 0, Gen3BattleLayout.WIDTH, 0, 0, Gen3BattleLayout.WIDTH, Gen3BattleLayout.HEIGHT)
        }
        present(backdrop)
        redraw = false
        clear = !showing
    }

    private fun blit(
        c: android.graphics.Canvas, b: Bitmap,
        sl: Int, st: Int, sr: Int, sb: Int, dl: Int, dt: Int, dr: Int, db: Int, mirror: Boolean = false,
    ) {
        if (sr <= sl || sb <= st || dr <= dl || db <= dt) return
        src.set(sl, st, sr, sb)
        dst.set(dl, dt, dr, db)
        if (mirror) {
            c.save()
            c.scale(-1f, 1f, (dl + dr) / 2f, 0f)
            c.drawBitmap(b, src, dst, pixels)
            c.restore()
        } else {
            c.drawBitmap(b, src, dst, pixels)
        }
    }

    /** Render thread: keeps the command menu as the game last drew it; forgets it when the battle ends. */
    private fun keepMenuCopy() {
        val b = band
        if (bandRows < BandWindow.BAND_ROWS || b == null) {
            menuCopy = null
            return
        }
        if (mode != BattleMode.ACTION) return
        val copy = menuCopy ?: IntArray(BattleBandBuilder.WIDTH * BattleBandBuilder.ROWS).also { menuCopy = it }
        b.getPixels(copy, 0, BattleBandBuilder.WIDTH, 0, 0, BattleBandBuilder.WIDTH, BattleBandBuilder.ROWS)
    }

    /** Copies the band (the game's own pixels of its text box and menus) out of a snapshot slot. */
    private fun takeBand(slot: ByteBuffer) {
        val rows = slot.duplicate().order(java.nio.ByteOrder.LITTLE_ENDIAN).getInt(Snapshot.OFF_BAND_ROWS)
            .coerceIn(0, Snapshot.BAND_MAX_ROWS)
        bandRows = rows
        if (rows == 0) return
        var b = band
        if (b == null || b.height != rows) {
            b?.recycle()
            b = Bitmap.createBitmap(Snapshot.BAND_WIDTH, rows, Bitmap.Config.ARGB_8888)
            band = b
        }
        val view = slot.duplicate()
        view.position(Snapshot.OFF_BAND)
        view.limit(Snapshot.OFF_BAND + Snapshot.BAND_WIDTH * rows * 4)
        b.copyPixelsFromBuffer(view.slice())
    }

    private companion object {
        const val TAG = "Gen3Bottom"

        /** A GBA colour (BGR555) as the frame shows it (mGBA widens each 5-bit channel as x << 3 | x >> 2). */
        fun gbaColor(c: Int): Int {
            fun wide(x: Int) = (x shl 3) or (x shr 2)
            return Color.rgb(wide(c and 0x1F), wide((c shr 5) and 0x1F), wide((c shr 10) and 0x1F))
        }

        /** Snapshots in a row a new screen (or the battle starting or ending) must hold before it shows. */
        const val SCREEN_CHANGE_SNAPSHOTS = 2

        /** How long a black picture stays black while the game's fade reads clear between two fades. */
        const val DARK_GAP_SNAPSHOTS = 20
    }
}
