package com.khumam.gbaduo.gen3

/**
 * The game's full-screen menus (the Bag, the party) that the bottom screen shows whole while the top screen holds its
 * picture, for one release (see [MenuMirror]). Every address was checked in a headless mGBA against the release's own
 * ROM (gMain.callback2 read while the screen is open), from the pret symbol files.
 */
class Gen3Menus(
    /** gPaletteFade: the game's palette fade (see [fadeSettled]). */
    val paletteFade: Long,
    /** CB2_Overworld: gMain.callback2 while walking around. */
    val overworldCb2: Long,
    /** The start menu's callback pointer (FR / LG sStartMenuCallback, Emerald gMenuCallback): what the chosen item runs. */
    val startMenuCallback: Long,
    /** The mirrored screens, and what leads to them. */
    val screens: MenuScreens,
    /**
     * gMain.callback2 of the scenes the menus lead to (the item-use animation, an evolution, the Fly / Town Map, the
     * Fame Checker, Teachy TV, a letter, Easy Chat, a berry's tag): shown on the top screen as the game's picture,
     * not mirrored ([MenuMirror]).
     */
    val scenes: Set<Long> = emptySet(),
) {
    companion object {
        /**
         * Whether the game's palette fade is done and clear, from the u32 at gPaletteFade + 4 (y, the blend toward the
         * fade's colour, in bits 6..10; active in bit 31). A screen faded to black and left there is not settled.
         */
        fun fadeSettled(fade4: Long): Boolean = fade4 and FADE_ACTIVE == 0L && (fade4 shr 6) and 0x1F == 0L

        private const val FADE_ACTIVE = 0x80000000L

        /** Palette RAM colour 0: the backdrop, the colour the game shows where nothing is drawn. */
        const val BACKDROP = 0

        // ---- The Bag ----------------------------------------------------------------------------------------------

        // The screen: CB2_BagMenuRun, the same from a battle and from the start menu (its setup, CB2_OpenBagMenu /
        // CB2_Bag, is black and not mirrored on its own). Padding: FR / LG the dark blue of the bottom bar (colour 29),
        // Emerald the purple of its stripes (colour 12), both along the frame's own edge. The way in: the battle's
        // CONTROLLER_OPENBAG (21), the start menu's StartMenuBagCallback.
        // The screens the Bag opens from its item menu that nothing rebuilds yet, mirrored too (the Bag hands over to
        // the mirror on a mirrored screen; it closes through its exit fade first, as when going home): FR / LG the TM
        // Case (CB2_SetUpTMCaseUI_Blocking, CB2_Idle) and the Berry Pouch (CB2_InitBerryPouch, CB2_BerryPouchIdle),
        // Emerald the Pokéblock case (CB2_InitPokeblockMenu, CB2_PokeblockMenu); padding the backdrop.
        private val FIRERED_11_BAG = MenuScreens(
            mapOf(0x08107F59L to 29, 0x0813190DL to BACKDROP, 0x081318DDL to BACKDROP, 0x0813CEA9L to BACKDROP, 0x0813CE79L to BACKDROP),
            setOf(21), setOf(0x0806F495L),
        )
        private val LEAFGREEN_11_BAG = MenuScreens(
            mapOf(0x08107F31L to 29, 0x081318E5L to BACKDROP, 0x081318B5L to BACKDROP, 0x0813CE81L to BACKDROP, 0x0813CE51L to BACKDROP),
            setOf(21), setOf(0x0806F495L),
        )
        private val EMERALD_BAG = MenuScreens(
            mapOf(0x081AAD5DL to 12, 0x0813594DL to BACKDROP, 0x0813591DL to BACKDROP),
            setOf(21), setOf(0x0809FC25L),
        )

        // ---- The party menu and the Pokémon summary ----------------------------------------------------------------

        // The party menu (CB2_InitPartyMenu, CB2_UpdatePartyMenu), the summary opened from it (FR / LG CB2_SetUpPSS,
        // CB2_RunPokemonSummaryScreen; Emerald CB2_InitSummaryScreen, MainCB2) and the one-frame steps between them
        // (CB2_PartyMenuFromStartMenu, CB2_ShowPokemonSummaryScreen, CB2_ReturnToPartyMenuFromSummaryScreen), so the
        // mirror never drops out between the party and the summary. The battle's way back (the reshow screens) and the
        // switch-out animation run outside these and are not mirrored. Padding: the party menu's border colour (BG
        // colour 19 in all three); the summary's border (FR / LG colour 15, Emerald colour 14, the same on every page).
        // Ways in: CONTROLLER_CHOOSEPOKEMON (22) in battle, StartMenuPokemonCallback from the start menu.

        private const val CHOOSE_POKEMON = 22
        private const val PARTY_PADDING = 19

        private val FIRERED_11_PARTY = MenuScreens(
            callbacks = mapOf(
                0x08126F29L to PARTY_PADDING, 0x0811EC49L to PARTY_PADDING, 0x0811EC19L to PARTY_PADDING,
                0x08122DF1L to PARTY_PADDING, 0x08135CADL to 15, 0x08137F61L to 15, 0x08122E35L to PARTY_PADDING,
            ),
            battleCommands = setOf(CHOOSE_POKEMON),
            startMenuCallbacks = setOf(0x0806F461L),
        )
        private val LEAFGREEN_11_PARTY = MenuScreens(
            callbacks = mapOf(
                0x08126F01L to PARTY_PADDING, 0x0811EC21L to PARTY_PADDING, 0x0811EBF1L to PARTY_PADDING,
                0x08122DC9L to PARTY_PADDING, 0x08135C85L to 15, 0x08137F39L to 15, 0x08122E0DL to PARTY_PADDING,
            ),
            battleCommands = setOf(CHOOSE_POKEMON),
            startMenuCallbacks = setOf(0x0806F461L),
        )
        private val EMERALD_PARTY = MenuScreens(
            callbacks = mapOf(
                0x081B7F35L to PARTY_PADDING, 0x081B01E1L to PARTY_PADDING, 0x081B01B1L to PARTY_PADDING,
                0x081B3829L to PARTY_PADDING, 0x081BFAE5L to 14, 0x081BFAB5L to 14, 0x081B3895L to PARTY_PADDING,
            ),
            battleCommands = setOf(CHOOSE_POKEMON),
            startMenuCallbacks = setOf(0x0809FBF1L),
        )

        // ---- Scenes the menus lead to (the top screen shows them) ----------------------------------------------------

        // FR / LG: CB2_DoUseItemAnim and CB2_PSA (a medicine used from the field: the Pokémon on its own screen),
        // CB2_BeginEvolutionScene / CB2_EvolutionSceneLoadGraphics / CB2_EvolutionSceneUpdate, CB2_OpenRegionMap /
        // CB2_RegionMap (the Town Map and the Fly map), MainCB2_LoadFameChecker / MainCB2_FameCheckerMain,
        // TeachyTvMainCallback / TeachyTvCallback, CB2_InitMailView / CB2_RunShowMailCB, CB2_EasyChatScreen.
        private val FIRERED_11_SCENES = setOf(
            0x08124E59L, 0x0811C775L, 0x080CDD2DL, 0x080CE0FDL, 0x080CE725L, 0x080C0115L, 0x080C08C9L, 0x0812C471L,
            0x0812C40DL, 0x0815ACA5L, 0x0815AC0DL, 0x080BF125L, 0x080BF37DL, 0x080FEC85L,
        )
        private val LEAFGREEN_11_SCENES = setOf(
            0x08124E31L, 0x0811C74DL, 0x080CDD01L, 0x080CE0D1L, 0x080CE6F9L, 0x080C00E9L, 0x080C089DL, 0x0812C449L,
            0x0812C3E5L, 0x0815AC81L, 0x0815ABE9L, 0x080BF0F9L, 0x080BF351L, 0x080FEC5DL,
        )
        // Emerald: the evolution's three, CB2_OpenFlyMap / CB2_FlyMap, MCB2_InitRegionMapRegisters /
        // MCB2_FieldUpdateRegionMap, CB2_InitBerryTagScreen / CB2_BerryTagScreen, CB2_InitMailRead / CB2_MailRead,
        // CB2_EasyChatScreen.
        private val EMERALD_SCENES = setOf(
            0x0813D9B1L, 0x0813DD7DL, 0x0813E3A5L, 0x08124691L, 0x081248D5L, 0x081701C5L, 0x08170275L, 0x08177C85L,
            0x08177C55L, 0x081219F1L, 0x08121C65L, 0x0811A279L,
        )

        // ---- Per release --------------------------------------------------------------------------------------------

        val FIRERED_11 = Gen3Menus(
            paletteFade = 0x02037AB8, overworldCb2 = 0x080565C9, startMenuCallback = 0x020370F0,
            screens = FIRERED_11_BAG + FIRERED_11_PARTY, scenes = FIRERED_11_SCENES,
        )
        val LEAFGREEN_11 = Gen3Menus(
            paletteFade = 0x02037AB8, overworldCb2 = 0x080565C9, startMenuCallback = 0x020370F0,
            screens = LEAFGREEN_11_BAG + LEAFGREEN_11_PARTY, scenes = LEAFGREEN_11_SCENES,
        )
        val EMERALD = Gen3Menus(
            paletteFade = 0x02037FD4, overworldCb2 = 0x08085E5D, startMenuCallback = 0x03005DF4,
            screens = EMERALD_BAG + EMERALD_PARTY, scenes = EMERALD_SCENES,
        )
    }
}

/** Some of a release's mirrored screens (the Bag's, the party's), and what leads to them. */
class MenuScreens(
    /** gMain.callback2 of each mirrored screen, to the palette RAM colour (index 0..511) the padding around it takes. */
    val callbacks: Map<Long, Int> = emptyMap(),
    /** Battle controller commands (gBattleBufferA[0][0]) that fade out to one: the top holds from the start. */
    val battleCommands: Set<Int> = emptySet(),
    /** Start menu callbacks ([Gen3Menus.startMenuCallback]) that fade out to one: the top holds from the start. */
    val startMenuCallbacks: Set<Long> = emptySet(),
) {
    operator fun plus(other: MenuScreens) = MenuScreens(
        callbacks + other.callbacks, battleCommands + other.battleCommands, startMenuCallbacks + other.startMenuCallbacks,
    )
}

/**
 * Whether a full-screen menu is mirrored to the bottom screen ([mirror]) and the top screen holds its picture ([hold]),
 * decided once a loop on the emu thread from the game's state, with the same steadiness as the battle split: the
 * mirror starts once the menu's screen has held for [ON_LOOPS] loops and ends once the game is back home (the battle
 * scene or the overworld) for [OFF_LOOPS] loops; the hold ends once home has also finished its fade back in for as
 * long. In between (a menu's setup, its fade out, a second menu opened from the first) the bottom keeps showing the
 * game's whole frame and the top keeps holding, so the top never shows the black between the menu and home.
 * A battle command that leads to a menu holds the top at once, before its fade to black shows. A popup the top screen
 * shouldn't show (the level-up stat window) holds it the same way, from the first loop it is coming until it has been
 * gone for [OFF_LOOPS] loops. A scene a menu leads to (the item-use animation, an evolution, a map) is the game's
 * picture on the top screen: once it has held for [ON_LOOPS] loops neither mirror nor hold is on (the top screen's kept
 * picture comes back when the next menu holds it). Pure logic.
 */
class MenuMirror {

    var mirror = false
        private set

    var hold = false
        private set

    /** The picture has been steady at home for a while and nothing holds it: worth keeping a copy of (for [hold]). */
    var keep = false
        private set

    private var menuStreak = 0
    private var homeStreak = 0
    private var settledStreak = 0
    private var mirrored = false
    private var popupGone = OFF_LOOPS
    private var sceneStreak = 0

    /**
     * One loop: [menu] the game is on a mirrored screen, [opening] a way in (a battle command, a start menu choice) is
     * fading out to one, [home] the game is on the battle scene or the overworld, [settled] its palette fade is done and
     * clear, [popup] a popup the top shouldn't show is coming or up, [scene] the game is on a scene a menu led to.
     */
    fun step(menu: Boolean, opening: Boolean, home: Boolean, settled: Boolean, popup: Boolean = false, scene: Boolean = false) {
        popupGone = if (popup) 0 else minOf(popupGone + 1, OFF_LOOPS)
        sceneStreak = if (scene) sceneStreak + 1 else 0
        menuStreak = if (menu) menuStreak + 1 else 0
        // On the way back the way in can still read as set (the battle command ends after the fade back in): once a
        // menu has been mirrored it no longer keeps the game from being home.
        homeStreak = if (!menu && (!opening || mirrored) && home) homeStreak + 1 else 0
        settledStreak = if (homeStreak > 0 && settled) settledStreak + 1 else 0
        if (!mirror && menuStreak >= ON_LOOPS) {
            mirror = true
            mirrored = true
            hold = true
        } else if (opening || popup) {
            hold = true
        }
        if (homeStreak >= OFF_LOOPS) mirror = false
        if (sceneStreak >= ON_LOOPS) {
            mirror = false
            hold = false
        }
        if (settledStreak >= OFF_LOOPS && popupGone >= OFF_LOOPS) {
            hold = false
            mirrored = false
        }
        keep = !hold && settledStreak >= KEEP_LOOPS
    }

    fun reset() {
        mirror = false
        hold = false
        keep = false
        menuStreak = 0
        homeStreak = 0
        settledStreak = 0
        mirrored = false
        popupGone = OFF_LOOPS
        sceneStreak = 0
    }

    companion object {
        const val ON_LOOPS = 2
        const val OFF_LOOPS = 3
        const val KEEP_LOOPS = 2
    }
}
