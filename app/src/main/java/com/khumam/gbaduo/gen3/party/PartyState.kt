package com.khumam.gbaduo.gen3.party

import com.khumam.gbaduo.gen3.Gen3Game
import com.khumam.gbaduo.gen3.MenuFade
import com.khumam.gbaduo.gen3.Snapshot
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** One sprite as the game shows it: top-left corner (GBA screen pixels), the frame (image or tile offset), hidden. */
data class SpriteView(val x: Int, val y: Int, val frame: Int, val visible: Boolean)

/** One party slot as the party menu draws it. */
data class SlotView(
    val empty: Boolean,
    val egg: Boolean = false,
    /** Icon species (SPECIES_EGG for an egg, Unown's letter form). */
    val iconSpecies: Int = 0,
    val nickname: List<Int> = emptyList(),
    val level: Int = 0,
    val hp: Int = 0,
    val maxHp: Int = 0,
    /** AILMENT_*: 0 none, 1 PSN, 2 PAR, 3 SLP, 4 FRZ, 5 BRN, 6 PKRS, 7 FNT. */
    val ailment: Int = 0,
    /** 0 male, 254 female, 255 none shown (genderless, or a Nidoran with its species name). */
    val gender: Int = 255,
    /** PARTY_PAL_* flags for the box's colours. */
    val palFlags: Int = 0,
    val icon: SpriteView? = null,
    val ball: SpriteView? = null,
    val item: SpriteView? = null,
    val status: SpriteView? = null,
)

/** Everything the rebuilt party menu's picture depends on; equal values draw the same picture. */
data class PartyView(
    val slots: List<SlotView>,
    /** The slot the game's cursor is on (0..5, 7 CANCEL). */
    val cursor: Int,
    /** The message box's text (the game's bytes); empty: no message box. */
    val prompt: List<Int>,
    val cancelBall: SpriteView,
    /** The player's window frame (Options > FRAME), for Emerald's message box. */
    val frameType: Int,
    /** The idle party (the overworld's bottom screen): no cursor, no message box, no CANCEL. */
    val idle: Boolean = false,
    /**
     * Under a popup: the message box without text (the game's own prompt window prints into it: gen3/popup), when
     * the game has its prompt up.
     */
    val promptBox: Boolean = false,
)

/**
 * Reads the party menu from a snapshot (render thread). [PartyMode.SHOW]: the menu is choosing a Pokémon (or setting
 * up to), drawn rebuilt; [PartyMode.POPUP]: the menu's screen with something over it or under way (the action list,
 * its item list, YES / NO, a message, an HP bar counting, a switch's slide), drawn rebuilt with the game's popups over
 * it (gen3/popup); [PartyMode.KEEP]: it is closing, what shows stays; [PartyMode.NONE]: anything else (the summary,
 * the other layouts, choosing several): the mirror.
 */
enum class PartyMode { NONE, SHOW, POPUP, KEEP }

class PartyReader(private val release: PartyRelease, private val art: PartyArt?, private val game: Gen3Game, private val saveBlock2Ptr: Long) {

    private val gMain = game.gMain

    private class Ram(buffer: ByteBuffer) {
        private val b = buffer.duplicate().order(ByteOrder.LITTLE_ENDIAN)
        private fun at(a: Long) = Snapshot.ramOffset(a)
        fun u8(a: Long): Int = at(a).let { if (it < 0) 0 else b.get(it).toInt() and 0xFF }
        fun s8(a: Long): Int = at(a).let { if (it < 0) 0 else b.get(it).toInt() }
        fun u16(a: Long): Int = at(a).let { if (it < 0) 0 else b.getShort(it).toInt() and 0xFFFF }
        fun s16(a: Long): Int = at(a).let { if (it < 0) 0 else b.getShort(it).toInt() }
        fun u32(a: Long): Long = at(a).let { if (it < 0) 0 else b.getInt(it).toLong() and 0xFFFFFFFFL }
        fun frame(): Long = b.getLong(Snapshot.OFF_FRAME)
    }

    fun frame(snapshot: ByteBuffer): Long = Ram(snapshot).frame()

    /** The game's screen as [PartyPolicy] sees it. */
    fun scene(snapshot: ByteBuffer): PartyScene {
        val cb2 = Ram(snapshot).u32(gMain + 4)
        return PartyScene(
            inMenu = cb2 == release.initCb2 || cb2 == release.updateCb2,
            home = cb2 == game.battleMainCb2 || cb2 == game.menus?.overworldCb2,
        )
    }

    /** The game is on the party menu's screen (setting up or running), whatever it is doing there. */
    fun inMenu(snapshot: ByteBuffer): Boolean = Ram(snapshot).u32(gMain + 4).let { it == release.initCb2 || it == release.updateCb2 }

    fun mode(snapshot: ByteBuffer): PartyMode {
        val s = Ram(snapshot)
        val cb2 = s.u32(gMain + 4)
        if (cb2 != release.initCb2 && cb2 != release.updateCb2) return PartyMode.NONE
        val internal = s.u32(release.partyMenuInternal)
        if (internal == 0L) return PartyMode.NONE
        val typeLayout = s.u8(release.partyMenu + 8)
        if ((typeLayout shr 4) and 3 != LAYOUT_SINGLE) return PartyMode.NONE
        if (s.u32(internal + 8) and 1L != 0L) return PartyMode.NONE // choosing several (battle facilities)
        var task = 0L
        for (t in 0 until TASKS) {
            val base = release.tasks + t * TASK_SIZE
            if (s.u8(base + 4) == 0) continue
            val func = s.u32(base)
            if (func == release.closeTask) return PartyMode.KEEP
            if (func == release.chooseMonTask) task = func
        }
        return when {
            task != 0L -> PartyMode.SHOW
            // The setup: drawn as it will come up, when it comes up choosing (back from the summary it comes up with the
            // action list: the mirror).
            cb2 == release.initCb2 && ((s.u32(internal + 8) shr 18) and 0x3FFF).toInt() in CHOOSE_MESSAGES -> PartyMode.SHOW
            cb2 == release.updateCb2 -> PartyMode.POPUP
            else -> PartyMode.NONE
        }
    }

    /**
     * The menu's picture from [snapshot] (call when [mode] is SHOW). Null where a Pokémon fails its checksum: the
     * snapshot caught the game copying the party (it reorders it for the battle as the menu opens), unless [acceptTorn]
     * (it keeps failing: a bad egg of the game's own).
     */
    fun read(snapshot: ByteBuffer, acceptTorn: Boolean = false, popup: Boolean = false): PartyView? {
        val art = art ?: return null
        val s = Ram(snapshot)
        val pm = release.partyMenu
        val action = s.u8(pm + 11)
        val slotId = s.s8(pm + 9)
        val slotId2 = s.s8(pm + 10)
        val cursor = if (action == ACTION_SWITCH || action == ACTION_SOFTBOILED) slotId2 else slotId
        val internal = s.u32(release.partyMenuInternal)
        val boxes = s.u32(release.partyMenuBoxes)
        val live = s.u32(gMain + 4) == release.updateCb2 && boxes != 0L
        val mons = (0 until 6).map { readMon(s, release.party + it * MON_SIZE) }
        if (!acceptTorn && (0 until 6).any { !checksumOk(s, release.party + it * MON_SIZE) }) return null
        val slots = mons.mapIndexed { i, m ->
            if (m == null) return@mapIndexed SlotView(empty = true, palFlags = if (release.noMonPalette) PAL_NO_MON else 0)
            var flags = 0
            if (i == cursor) flags = flags or PAL_SELECTED
            if (m.hp == 0) flags = flags or PAL_FAINTED
            if (action == ACTION_SWITCHING) flags = flags or PAL_SWITCHING
            if (action == ACTION_SWITCH && (i == slotId || i == slotId2)) flags = flags or PAL_TO_SWITCH
            if (action == ACTION_SOFTBOILED && i == slotId) flags = flags or PAL_TO_SOFTBOIL
            val sprites = if (live) liveSprites(s, art, boxes + i * BOX_SIZE) else null
            m.copy(
                palFlags = flags,
                icon = sprites?.get(0) ?: defaultIcon(art, i, i == cursor),
                ball = sprites?.get(2) ?: defaultBall(art, i, i == cursor),
                item = sprites?.get(1) ?: defaultItem(art, i, m),
                status = sprites?.get(3) ?: defaultStatus(art, i, m),
            )
        }
        val window = s.u8(internal + 12 + 1)
        // Under a popup the prompt is the game's own window (gen3/popup prints it into the box).
        if (popup) {
            val frameType = (s.u16(s.u32(saveBlock2Ptr) + OPTIONS) shr 3) and 0x1F
            val cancelBall = SpriteView(CANCEL_BALL_X - 16, CANCEL_BALL_Y - 16, if (cursor == SLOT_CANCEL) 1 else 0, true)
            return PartyView(slots, cursor, emptyList(), cancelBall, frameType, promptBox = window != WINDOW_NONE)
        }
        // The message window's text, once it is up, from gStringVar4 when that holds one of the messages the menu chooses
        // with (other code borrows the buffer for a frame now and then); else the message the menu was opened with.
        val printed = if (window != WINDOW_NONE) string(s, release.stringVar4, PROMPT_MAX) else null
        val prompt = printed?.takeIf { p -> CHOOSE_MESSAGES.any { art.actionStrings.getOrNull(it) == p } }
            ?: defaultPrompt(s, art, internal, action, mons)
        val cancelBall = SpriteView(CANCEL_BALL_X - 16, CANCEL_BALL_Y - 16, if (cursor == SLOT_CANCEL) 1 else 0, true)
        val frameType = (s.u16(s.u32(saveBlock2Ptr) + OPTIONS) shr 3) and 0x1F
        return PartyView(slots, cursor, prompt, cancelBall, frameType)
    }

    /**
     * The overworld's idle party (outside the battle scene, with at least one Pokémon): the six slots as the party menu
     * draws them, with no cursor (every ball closed, every icon at rest), no message box and no CANCEL. Null when it
     * doesn't apply, or where a Pokémon fails its checksum (see [read]).
     */
    fun readIdle(snapshot: ByteBuffer, acceptTorn: Boolean = false): PartyView? {
        val art = art ?: return null
        if (!idle(snapshot)) return null
        val s = Ram(snapshot)
        if (!acceptTorn && (0 until 6).any { !checksumOk(s, release.party + it * MON_SIZE) }) return null
        val slots = (0 until 6).map { i ->
            val m = readMon(s, release.party + i * MON_SIZE)
                ?: return@map SlotView(empty = true, palFlags = if (release.noMonPalette) PAL_NO_MON else 0)
            m.copy(
                palFlags = if (m.hp == 0) PAL_FAINTED else 0,
                icon = defaultIcon(art, i, false),
                ball = defaultBall(art, i, false),
                item = defaultItem(art, i, m),
                status = defaultStatus(art, i, m),
            )
        }
        val frameType = (s.u16(s.u32(saveBlock2Ptr) + OPTIONS) shr 3) and 0x1F
        return PartyView(slots, NO_CURSOR, emptyList(), SpriteView(0, 0, 0, false), frameType, idle = true)
    }

    /**
     * The player has 1..6 Pokémon (none: the intro, before the first one; the bottom screen is black then). The caller asks
     * only outside the battle scene (the battle UI has the bottom screen there).
     */
    fun idle(snapshot: ByteBuffer): Boolean = Ram(snapshot).u8(release.partyCount) in 1..6

    /**
     * How far the game is, for the idle party ([GameStage]): before the game proper (callback2 0 at a reset, or one of
     * [PartyRelease.preGameCb2s]), in the field (the overworld, or a battle's scene: only a loaded game gets there),
     * or elsewhere (on the way between, or a screen over the field).
     */
    fun stage(snapshot: ByteBuffer): GameStage {
        val cb2 = Ram(snapshot).u32(gMain + 4)
        return when {
            cb2 == 0L || cb2 in release.preGameCb2s -> GameStage.PRE_GAME
            cb2 == game.menus?.overworldCb2 || cb2 == game.battleMainCb2 -> GameStage.FIELD
            else -> GameStage.OTHER
        }
    }

    /** gMain.inBattle: a battle is on (setting up, running or ending). */
    fun inBattle(snapshot: ByteBuffer): Boolean = Ram(snapshot).u8(gMain + game.inBattleOffset) and 0x02 != 0

    private fun string(s: Ram, address: Long, max: Int): List<Int> {
        val out = ArrayList<Int>()
        for (i in 0 until max) {
            val b = s.u8(address + i)
            if (b == 0xFF) break
            out.add(b)
        }
        return out
    }

    /** Before the message window is up (the setup): the message the menu was opened with, as it will print it. */
    private fun defaultPrompt(s: Ram, art: PartyArt, internal: Long, action: Int, mons: List<SlotView?>): List<Int> {
        var id = ((s.u32(internal + 8) shr 18) and 0x3FFF).toInt()
        if (id == MSG_CHOOSE_MON) {
            // ShouldUseChooseMonText: more than one Pokémon able to battle (or sending one out).
            val able = mons.count { it != null && (it.hp != 0 || it.egg) }
            if (action != ACTION_SEND_OUT && able <= 1) id = MSG_CHOOSE_MON_OR_CANCEL
        }
        return art.actionStrings.getOrElse(id) { emptyList() }
    }

    /** The Pokémon's encrypted data adds up to its checksum (an empty slot, all zero, does too). */
    private fun checksumOk(s: Ram, mon: Long): Boolean {
        val key = s.u32(mon) xor s.u32(mon + 4)
        var sum = 0L
        for (i in 0 until 12) {
            val v = s.u32(mon + 0x20 + i * 4) xor key
            sum += (v and 0xFFFF) + (v shr 16)
        }
        return (sum and 0xFFFF).toInt() == s.u16(mon + 0x1C)
    }

    /** One party Pokémon (null: an empty slot): the plain fields, and species / item / egg from its encrypted data. */
    private fun readMon(s: Ram, mon: Long): SlotView? {
        val art = art ?: return null
        val personality = s.u32(mon)
        val otId = s.u32(mon + 4)
        val key = personality xor otId
        val order = ORDERS[(personality % 24).toInt()]
        fun sub(c: Char): Long = mon + 0x20 + order.indexOf(c) * 12
        fun dec32(a: Long): Long = s.u32(a) xor key
        val growth0 = dec32(sub('G'))
        val species = (growth0 and 0xFFFF).toInt()
        if (species == 0) return null
        val ivs = dec32(sub('M') + 4)
        val egg = (ivs shr 30) and 1L != 0L
        val flags = s.u8(mon + 0x13)
        val badEgg = flags and 1 != 0
        val nickname = when {
            egg || badEgg -> art.eggNickname
            else -> (0 until 10).map { s.u8(mon + 8 + it) }.takeWhile { it != 0xFF }
        }
        val status = s.u32(mon + 0x50)
        val hp = s.u16(mon + 0x56)
        val pokerus = (dec32(sub('M')) and 0xF) != 0L
        val ailment = when {
            hp == 0 -> AILMENT_FNT
            status and 0x88L != 0L -> 1
            status and 0x40L != 0L -> 2
            status and 0x07L != 0L -> 3
            status and 0x20L != 0L -> 4
            status and 0x10L != 0L -> 5
            pokerus -> AILMENT_PKRS
            else -> 0
        }
        val (name, ratio) = art.species(species)
        val gender = when {
            egg -> 255
            (species == NIDORAN_F || species == NIDORAN_M) && nickname == name -> 255
            ratio == 255 -> 255
            ratio == 254 -> 254
            ratio == 0 -> 0
            ratio > (personality and 0xFF).toInt() -> 254
            else -> 0
        }
        val iconSpecies = when {
            egg -> SPECIES_EGG
            species == UNOWN -> {
                val p = personality
                val letter = (((p and 0x3000000) shr 18) or ((p and 0x30000) shr 12) or ((p and 0x300) shr 6) or (p and 3)) % 0x1C
                if (letter == 0L) UNOWN else UNOWN_B - 1 + letter.toInt()
            }
            else -> species
        }
        return SlotView(
            empty = false, egg = egg, iconSpecies = iconSpecies, nickname = nickname, level = s.u8(mon + 0x54),
            hp = hp, maxHp = s.u16(mon + 0x58), ailment = ailment, gender = gender,
            item = SpriteView(0, 0, if ((growth0 shr 16).toInt() in MAIL) 1 else 0, (growth0 shr 16) != 0L),
        )
    }

    /** The slot's four sprites from gSprites (icon, held item, ball, status): where the game has them now, their frame, whether they show. */
    private fun liveSprites(s: Ram, art: PartyArt, box: Long): List<SpriteView>? {
        val ids = (0 until 4).map { s.u8(box + 9 + it) }
        if (ids.any { it >= MAX_SPRITES }) return null
        return ids.mapIndexed { k, id ->
            val sp = release.sprites + id * SPRITE_SIZE
            val x = s.s16(sp + 0x20) + s.s16(sp + 0x24) + s.s8(sp + 0x28)
            val y = s.s16(sp + 0x22) + s.s16(sp + 0x26) + s.s8(sp + 0x29)
            val animNum = s.u8(sp + 0x2A)
            val cmd = s.u8(sp + 0x2B)
            val visible = s.u8(sp + 0x3E) and 0x05 == 0x01 // inUse, not invisible
            val frame = when (k) {
                // The icon's image: UpdateMonIconFrame copies frame cmd n and steps to n + 1 (a jump back sets 0).
                0 -> art.animFrame(s.u32(sp + 8), animNum, if (cmd == 0) 1 else cmd - 1)
                else -> animNum // ball: 0 closed, 1 open; item: 0 item, 1 mail; status: its icon
            }
            SpriteView(x, y, frame, visible)
        }
    }

    private fun coords(art: PartyArt, slot: Int, k: Int) = art.spriteCoords[slot][k * 2] to art.spriteCoords[slot][k * 2 + 1]

    // While the menu sets up (no sprites yet): where AnimatePartySlot puts them.
    private fun defaultIcon(art: PartyArt, slot: Int, selected: Boolean): SpriteView {
        val (x, y) = coords(art, slot, 0)
        val dx = if (selected || x == 16) 0 else -4
        val dy = if (!selected && x == 16) -4 else 0
        return SpriteView(x + dx - 16, y + dy - 16, 0, true)
    }

    private fun defaultBall(art: PartyArt, slot: Int, selected: Boolean): SpriteView {
        val (x, y) = coords(art, slot, 3)
        return SpriteView(x - 16, y - 16, if (selected) 1 else 0, true)
    }

    private fun defaultItem(art: PartyArt, slot: Int, m: SlotView): SpriteView {
        val (x, y) = coords(art, slot, 1)
        val held = m.item ?: return SpriteView(x - 4, y - 4, 0, false)
        return SpriteView(x - 4, y - 4, held.frame, held.visible)
    }

    private fun defaultStatus(art: PartyArt, slot: Int, m: SlotView): SpriteView {
        val (x, y) = coords(art, slot, 2)
        val shown = m.ailment != 0 && m.ailment != AILMENT_PKRS
        return SpriteView(x - 16, y - 4, if (shown) m.ailment - 1 else 0, shown)
    }

    companion object {
        private val ORDERS = listOf("GAEM", "GAME", "GEAM", "GEMA", "GMAE", "GMEA", "AGEM", "AGME", "AEGM", "AEMG",
            "AMGE", "AMEG", "EGAM", "EGMA", "EAGM", "EAMG", "EMGA", "EMAG", "MGAE", "MGEA", "MAGE", "MAEG", "MEGA", "MEAG")
        private const val MON_SIZE = 100
        private const val BOX_SIZE = 16
        private const val SPRITE_SIZE = 0x44
        private const val MAX_SPRITES = 64
        private const val TASKS = 16
        private const val TASK_SIZE = 0x28
        private const val WINDOW_NONE = 0xFF
        private const val PROMPT_MAX = 200
        private const val OPTIONS = 0x14

        const val LAYOUT_SINGLE = 0
        const val SLOT_CANCEL = 7
        const val NO_CURSOR = -1
        const val ACTION_SEND_OUT = 1
        const val ACTION_SWITCH = 8
        const val ACTION_SWITCHING = 9
        const val ACTION_SOFTBOILED = 10
        private const val MSG_CHOOSE_MON = 0
        private const val MSG_CHOOSE_MON_OR_CANCEL = 1
        /** The messages the menu chooses with (PARTY_MSG_CHOOSE_MON, _OR_CANCEL, MOVE_TO_WHERE .. GIVE_TO_WHICH_MON, CHOOSE_MON_2). */
        private val CHOOSE_MESSAGES = setOf(0, 1, 3, 4, 5, 6, 15)

        const val PAL_SELECTED = 1
        const val PAL_FAINTED = 2
        const val PAL_TO_SWITCH = 4
        const val PAL_MULTI_ALT = 8
        const val PAL_SWITCHING = 16
        const val PAL_TO_SOFTBOIL = 32
        const val PAL_NO_MON = 64

        const val AILMENT_PKRS = 6
        const val AILMENT_FNT = 7

        private const val NIDORAN_F = 29
        private const val NIDORAN_M = 32
        private const val UNOWN = 201
        private const val UNOWN_B = 413
        private const val SPECIES_EGG = 412
        private val MAIL = 121..132

        /** The CANCEL button's Poké Ball (CreatePokeballButtonSprite(198, 148)). */
        const val CANCEL_BALL_X = 198
        const val CANCEL_BALL_Y = 148
    }
}

/** What the bottom screen does with one snapshot while the mirror is on: the rebuilt menu, the fade's colour, or the mirror. */
enum class PartyAction { DRAW, FILL, MIRROR }

/** The game's screen for [PartyPolicy]: where it is. */
data class PartyScene(
    /** On the party menu's screen (setting up or running). */
    val inMenu: Boolean,
    /** Back on the battle scene or the overworld. */
    val home: Boolean = false,
)

object PartyPolicy {
    /**
     * [mode] the menu's state, [scene] where the game is, [showing] the rebuilt menu is on screen, [involved] this mirror
     * session has been on the party menu, [fade] the game's fade (MenuFade level, 16 all black). The bottom follows the
     * game's fades frame by frame: the rebuilt menu is drawn faded as the game's screen is (from its black setup, through
     * its fade in, to its fade out when it closes), its popups over it; the summary and the rest are the game's own
     * frames (their fades included); the black between screens and the way home while the mirror is still on (home fading in
     * below the battle UI or the black screen, which take over with the same fade) are the fade's colour.
     */
    fun decide(mode: PartyMode, scene: PartyScene, showing: Boolean, involved: Boolean, fade: Int): PartyAction = when {
        mode == PartyMode.SHOW || mode == PartyMode.POPUP -> PartyAction.DRAW
        mode == PartyMode.KEEP && showing -> PartyAction.DRAW
        involved && (fade >= MenuFade.FULL || (!scene.inMenu && scene.home)) -> PartyAction.FILL
        else -> PartyAction.MIRROR
    }
}

/** See [PartyReader.stage]. */
enum class GameStage { PRE_GAME, FIELD, OTHER }

/**
 * Whether the game being played is loaded (render thread): set once the game reaches the field, cleared on the screens
 * before the game proper (boot, intro, title, CONTINUE / NEW GAME, and so after a soft reset). Between the two (a warp,
 * a screen over the field) it stays as it was. Pure logic.
 */
class GameLoaded {
    var loaded = false
        private set

    fun step(stage: GameStage) {
        when (stage) {
            GameStage.PRE_GAME -> loaded = false
            GameStage.FIELD -> loaded = true
            GameStage.OTHER -> Unit
        }
    }
}
