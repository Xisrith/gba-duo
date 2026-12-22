# The walks of walk.cmake: for each game, a state fixture (GEN3_SAVES/<game>/<state>.ss, or "-" for power-on), keys
# that walk through its screens, the frames to run, the checks, and the frames whose stacked picture's CRC32 must stay
# what walk_crcs.cmake recorded when the pictures were looked at (core/tests/README.md). Read by tests/CMakeLists.txt
# (W_<game>_WALKS) and by walk.cmake.
#
# walk(<game> <name> STATE <state or -> [SAVE <sav>] FRAMES <n> [KEYS <script>] [CHECKS <check>...] [CRC_FRAMES <frame>...])
macro(walk game name)
    cmake_parse_arguments(walk_arg "" "STATE;SAVE;FRAMES;KEYS" "CHECKS;CRC_FRAMES" ${ARGN})
    list(APPEND W_${game}_WALKS ${name})
    set(W_${game}_${name}_STATE "${walk_arg_STATE}")
    set(W_${game}_${name}_SAVE "${walk_arg_SAVE}")
    set(W_${game}_${name}_FRAMES "${walk_arg_FRAMES}")
    set(W_${game}_${name}_KEYS "${walk_arg_KEYS}")
    set(W_${game}_${name}_CHECKS "${walk_arg_CHECKS}")
    set(W_${game}_${name}_CRC_FRAMES "${walk_arg_CRC_FRAMES}")
endmacro()

# ---- FireRed and Emerald: the same walks (their menus take the same keys), each from its own fixtures ----

foreach(game firered emerald)
    if(game STREQUAL "firered")
        set(route route1_grass)
        set(bag_route bag_route1_grass)
    else()
        set(route route101_grass)
        set(bag_route bag_route101_grass)
    endif()

    # A battle's command menu: the split takes two loops (SplitGate), the top is the widened battle picture from the
    # third frame. The bottom is black on the first frame (no snapshot before the frontend's first afterFrames, as in
    # the old app), kept on the second (the battle's state must hold two snapshots: SCREEN_CHANGE_SNAPSHOTS), the
    # commands from the third. The move menu (A), back (B), the cursor moved; the bottom stands still between keys.
    walk(${game} battle STATE wild_action_menu FRAMES 200 KEYS "20:A 60:B 90:RIGHT 120:DOWN 150:LEFT"
        CHECKS 1:size=240x160 2:size=240x160 3-200:size=wide 1:new 2:null 3:new 5-19:still 10:picture 30:picture
               30:bottomdiff=10 45-59:still 100:bottomdiff=10 100:picture 180:picture
        CRC_FRAMES 10 30 80 100 130 180)

    # The move menu from the state (no command screen seen yet: an empty text box, as the Kotlin draws it).
    walk(${game} moves STATE wild_move_menu FRAMES 90 KEYS "40:RIGHT"
        CHECKS 3-90:size=wide 10:picture 60:bottomdiff=10
        CRC_FRAMES 10 60)

    # The battle's intro: the scene splits once it is the battle's, widened; the message prints on the bottom.
    walk(${game} intro STATE wild_battle_intro FRAMES 200
        CHECKS 100:picture 200:size=wide 200:picture
        CRC_FRAMES 20 45 70 100 130 200)

    # The Bag from a battle: BAG chosen, native Bag runs on top (edge-extended to the widened size) while bottom keeps the dimmed battle menu;
    # back to the widened battle scene and bright commands.
    walk(${game} battle_bag STATE bag_wild_action_menu FRAMES 330 KEYS "20:RIGHT 40:A 200:B"
        CHECKS 3-330:size=wide 30:picture 150:size=wide 150:picture 150:bottomdiff=30 330:size=wide 330:picture
        CRC_FRAMES 30 50 60 150 250 330)

    # The party from a battle: POKéMON chosen, native Party runs on top (edge-extended to the widened size) while bottom keeps the dimmed battle menu.
    walk(${game} battle_party STATE party6_action_menu FRAMES 330 KEYS "20:DOWN 40:A 200:B"
        CHECKS 3-330:size=wide 30:picture 150:size=wide 150:picture 150:bottomdiff=30 330:size=wide 330:picture
        CRC_FRAMES 30 60 150 250 330)

    # The Bag from the overworld: START, BAG; native Bag runs on top (edge-extended to the widened size) while bottom keeps the dimmed live party
    # HUD; closed, back to the widened overworld and bright party HUD.
    walk(${game} bag STATE ${bag_route} FRAMES 450
        KEYS "10:START 40:UP 55:UP 70:A 150:RIGHT 180:LEFT 210:A 250:DOWN 265:DOWN 280:A 310:UP 340:B 360:B"
        CHECKS 1-450:size=wide 30:picture 140:size=wide 140:picture 140:bottomdiff=30 165:topdiff=140
               450:size=wide 450:picture
        CRC_FRAMES 30 80 100 140 165 195 240 300 330 350 380 450)

    # The party from the overworld: START, POKéMON; native Party runs on top (edge-extended to the widened size) while bottom keeps the dimmed
    # live party HUD; closed, back to the widened overworld.
    walk(${game} party STATE party6_grass FRAMES 450 KEYS "10:START 40:UP 55:UP 70:UP 90:A 200:DOWN 230:A 300:B 340:B"
        CHECKS 1-450:size=wide 30:picture 150:size=wide 150:picture 150:bottomdiff=30 210:topdiff=150
               450:size=wide 450:picture
        CRC_FRAMES 30 100 150 210 250 310 350 450)

    # The summary screen from the party menu: native Summary on top (edge-extended), dimmed live party HUD on bottom.
    walk(${game} summary STATE party6_grass FRAMES 450 KEYS "10:START 40:UP 55:UP 70:UP 90:A 200:A 240:A 330:B"
        CHECKS 1-450:size=wide 320:size=wide 320:picture 420:size=wide 420:picture
        CRC_FRAMES 300 320 360 420)

    # The idle party: icons toggle between their 2 ROM frames at HP-based speeds (8 frames green, 16 yellow, 32 red).
    walk(${game} idle STATE party3_grass FRAMES 120 CHECKS 1-120:size=wide 30:picture 38:picture
        38:bottomdiff=30 62:bottom=30
        CRC_FRAMES 30 38)

    # The overworld with one Pokémon, and the popups' fixtures, as they come up.
    walk(${game} route STATE ${route} FRAMES 60 CHECKS 60:picture 60:size=wide CRC_FRAMES 60)
    walk(${game} pop_grass STATE pop_grass FRAMES 60 CHECKS 60:picture CRC_FRAMES 60)
    walk(${game} pop_battle STATE pop_battle FRAMES 60 CHECKS 60:picture 60:size=wide CRC_FRAMES 60)

    # From power-on, no save: the placeholder (the party menu's background, faded with the game) through the intro
    # (240x160 until frame 901) and the title screen (widened from frame 902 once A skips the intro).
    walk(${game} power_on STATE - FRAMES 1500 KEYS "900-1500/60:A" CHECKS 1-901:size=240x160 600:picture 1500:picture
        CRC_FRAMES 300 600 900 1200 1500)
endforeach()

# ---- LeafGreen: FireRed's walks from LeafGreen's own fixtures ----
# LeafGreen shares FireRed's code and RAM layout but not its ROM addresses (Gen3Game.c), so every screen is walked
# here too. Its fixtures are fewer: one Pokémon (BULBASAUR) and an empty Bag, so the battle's Bag and party open
# from wild_action_menu, the Bag walk only changes pocket, and the party walk opens the Pokémon's own menu.
# The LeafGreen saves on the Retroid are the user's: LeafGreen is checked by these walks only, never on the device.

walk(leafgreen battle STATE wild_action_menu FRAMES 200 KEYS "20:A 60:B 90:RIGHT 120:DOWN 150:LEFT"
    CHECKS 1:size=240x160 2:size=240x160 3-200:size=wide 1:new 2:null 3:new 5-19:still 10:picture 30:picture
           30:bottomdiff=10 45-59:still 100:bottomdiff=10 100:picture 180:picture
    CRC_FRAMES 10 30 80 100 130 180)
walk(leafgreen moves STATE wild_move_menu FRAMES 90 KEYS "40:RIGHT"
    CHECKS 3-90:size=wide 10:picture 60:bottomdiff=10
    CRC_FRAMES 10 60)
walk(leafgreen intro STATE wild_battle_intro FRAMES 200
    CHECKS 100:picture 200:size=wide 200:picture
    CRC_FRAMES 20 45 70 100 130 200)
walk(leafgreen battle_bag STATE wild_action_menu FRAMES 330 KEYS "20:RIGHT 40:A 200:B"
    CHECKS 3-330:size=wide 30:picture 150:size=wide 150:picture 150:bottomdiff=30 330:size=wide 330:picture
    CRC_FRAMES 30 50 60 150 250 330)
walk(leafgreen battle_party STATE wild_action_menu FRAMES 330 KEYS "20:DOWN 40:A 200:B"
    CHECKS 3-330:size=wide 30:picture 150:size=wide 150:picture 150:bottomdiff=30 330:size=wide 330:picture
    CRC_FRAMES 30 60 150 250 330)
walk(leafgreen bag STATE route1_grass FRAMES 360 KEYS "10:START 40:UP 55:UP 70:A 150:RIGHT 180:LEFT 210:B 280:B"
    CHECKS 1-360:size=wide 30:picture 140:size=wide 140:picture 140:bottomdiff=30 165:topdiff=140
           360:size=wide 360:picture
    CRC_FRAMES 30 80 100 140 165 195 250 360)
walk(leafgreen party STATE route1_grass FRAMES 480 KEYS "10:START 40:UP 55:UP 70:UP 90:A 200:A 300:B 340:B 420:B"
    CHECKS 1-480:size=wide 30:picture 150:size=wide 150:picture 150:bottomdiff=30 250:topdiff=150
           480:size=wide 480:picture
    CRC_FRAMES 30 100 150 250 350 400 480)
walk(leafgreen summary STATE route1_grass FRAMES 450 KEYS "10:START 40:UP 55:UP 70:UP 90:A 200:A 240:A 330:B"
    CHECKS 1-450:size=wide 320:size=wide 320:picture 420:size=wide 420:picture
    CRC_FRAMES 300 320 360 420)
walk(leafgreen idle STATE route1_grass FRAMES 120 CHECKS 1-120:size=wide 30:picture 38:picture
    38:bottomdiff=30 62:bottom=30
    CRC_FRAMES 30 38)
walk(leafgreen route STATE route1_grass FRAMES 60 CHECKS 60:picture 60:size=wide CRC_FRAMES 60)
walk(leafgreen power_on STATE - FRAMES 1500 KEYS "900-1500/60:A" CHECKS 1-901:size=240x160 600:picture 1500:picture
    CRC_FRAMES 300 600 900 1200 1500)
walk(leafgreen title STATE - SAVE route1_grass FRAMES 1050 KEYS "250:A 700:START"
    CHECKS 1-251:size=240x160 253-1050:size=wide 550:picture 1000:picture
    CRC_FRAMES 200 550 1000)
walk(leafgreen overworld_wide STATE route1_grass FRAMES 540
    KEYS "10-165/1:DOWN 170-188/1:LEFT 195-235/1:DOWN 240-310/1:RIGHT 320-370/1:UP"
    CHECKS 1-540:size=wide 5:picture 520:picture
    CRC_FRAMES 5 90 315 520)
walk(leafgreen rival_intro STATE rival_battle_intro FRAMES 200 KEYS "60:A"
    CHECKS 50:picture 100:picture 100:bottomdiff=50 200:picture CRC_FRAMES 50 100 150 200)
walk(leafgreen help_overworld STATE route1_grass FRAMES 200 KEYS "30:L 70:A 110:B"
    CHECKS 1-200:size=wide 20:picture 95:picture 95:bottomdiff=20 160:picture
    CRC_FRAMES 20 60 95 160)
walk(leafgreen help_battle STATE wild_action_menu FRAMES 200 KEYS "30:L 70:A 110:B"
    CHECKS 3-200:size=wide 20:picture 95:picture 95:bottomdiff=20 160:picture 160:bottom=20
    CRC_FRAMES 20 60 95 160)
walk(leafgreen help_bag STATE route1_grass FRAMES 320 KEYS "10:START 40:UP 55:UP 70:A 140:L 180:A 220:B"
    CHECKS 1-320:size=wide 130:picture 205:picture 205:topdiff=130 270:picture
    CRC_FRAMES 130 170 205 270)
walk(leafgreen help_party STATE route1_grass FRAMES 340 KEYS "10:START 40:UP 55:UP 70:UP 90:A 160:L 200:A 240:B"
    CHECKS 1-340:size=wide 150:picture 225:picture 225:topdiff=150 290:picture
    CRC_FRAMES 150 190 225 290)
# The battle transition: wide on every frame, from the overworld through the transition into the battle (never a
# 240x160 frame with black side bars at either end).
walk(leafgreen battle_transition STATE route1_grass FRAMES 370
    KEYS "10:LEFT*20 40:RIGHT*20 70:LEFT*20 100:RIGHT*20 130:LEFT*20 160:RIGHT*20 190:LEFT*20 220:RIGHT*20"
    CHECKS 1-370:size=wide 100:picture 200:bottomdiff=100 365:picture
    CRC_FRAMES 150 157 200 225 260 270 315 365)

# Title sequence and Main Menu (with a save file so CONTINUE / NEW GAME shows): boot intro stays 240x160, then
# the title screen and Main Menu widen continuously to 284x160 (or top canvas width) with no snap in between.
walk(firered title STATE - SAVE route1_grass FRAMES 1050 KEYS "250:A 700:START"
    CHECKS 1-251:size=240x160 253-1050:size=wide 550:picture 1000:picture
    CRC_FRAMES 200 550 1000)
walk(emerald title STATE - SAVE route101_grass FRAMES 1250 KEYS "250:A 1000:START"
    CHECKS 1-251:size=240x160 253-1250:size=wide 900:picture 1200:picture
    CRC_FRAMES 200 900 1200)

# A level gained: the attack, the messages, the level-up window on the bottom (page 1, the gains; page 2, the stats;
# never on the top, which holds), the battle's end with its fade, the overworld's idle party (widened to 284x160).
walk(firered levelup STATE levelup_ready FRAMES 2400 KEYS "20:A 50:A 200-2160/45:A"
    CHECKS 3-1900:size=wide 2400:size=wide 1930:picture 1980:bottomdiff=1930 2400:picture
    CRC_FRAMES 1880 1930 1980 2040 2100 2400)
walk(emerald levelup STATE levelup_ready FRAMES 1000 KEYS "20:A 50:A 200-700/45:A"
    CHECKS 3-600:size=wide 1000:size=wide 530:picture 580:bottomdiff=530 1000:picture
    CRC_FRAMES 480 530 580 640 700 1000)

# Widened overworld exploration: route -> town (map-name popup, mid-step scroll, side-margin NPCs) -> indoor house.
walk(firered overworld_wide STATE route1_grass FRAMES 540
    KEYS "10-165/1:DOWN 170-188/1:LEFT 195-235/1:DOWN 240-310/1:RIGHT 320-370/1:UP"
    CHECKS 1-350:size=wide 450-540:size=wide 5:picture 520:picture
    CRC_FRAMES 5 90 315 520)
walk(emerald overworld_wide STATE route101_grass FRAMES 720
    KEYS "10-120/1:RIGHT 130-280/1:DOWN 290-360/1:LEFT 370-388/1:RIGHT 395-435/1:DOWN 440-510/1:LEFT 520-570/1:UP"
    CHECKS 1-550:size=wide 650-720:size=wide 5:picture 700:picture
    CRC_FRAMES 5 250 380 700)

# FireRed's rival battle: a trainer's intro.
walk(firered rival_intro STATE rival_battle_intro FRAMES 200 CHECKS 100:picture 200:picture CRC_FRAMES 50 100 150 200)

# Bag sub-menus: TM Case (FR), Berry Pouch (FR), and Pokeblock Case (Emerald) run natively on top (edge-extended) with
# the dimmed live party HUD on bottom.
walk(firered tm_case STATE bag_route1_grass FRAMES 420
    KEYS "10:START 40:UP 55:UP 70:A 150:RIGHT 180:DOWN 195:DOWN 215:A 245:A 340:A"
    CHECKS 320:size=wide 320:picture 380:size=wide 380:picture 380:topdiff=320
    CRC_FRAMES 320 380)
walk(firered berry_pouch STATE bag_route1_grass FRAMES 440
    KEYS "10:START 40:UP 55:UP 70:A 150:RIGHT 180:DOWN 195:DOWN 210:DOWN 230:A 260:A 360:A"
    CHECKS 340:size=wide 340:picture 400:size=wide 400:picture 400:topdiff=340
    CRC_FRAMES 340 400)
walk(emerald pokeblock_case STATE bag_route101_grass FRAMES 360
    KEYS "10:START 40:UP 55:UP 70:A 150:LEFT 180:DOWN 195:DOWN 215:A 245:A"
    CHECKS 320:size=wide 320:picture
    CRC_FRAMES 320)

# FireRed's L/R Help System runs natively on the top screen (edge-extended) while the bottom screen keeps its previous view
# (live party HUD or battle menu) dimmed, then un-dims cleanly on close.
walk(firered help_overworld STATE party3_grass FRAMES 200 KEYS "30:L 70:A 110:B"
    CHECKS 1-200:size=wide 20:picture 95:size=wide 95:picture 95:bottomdiff=20 160:size=wide 160:picture
    CRC_FRAMES 20 60 95 160)
walk(firered help_battle STATE wild_action_menu FRAMES 200 KEYS "30:L 70:A 110:B"
    CHECKS 3-200:size=wide 20:picture 95:size=wide 95:picture 95:bottomdiff=20 160:size=wide 160:picture 160:bottom=20
    CRC_FRAMES 20 60 95 160)
walk(firered help_bag STATE bag_route1_grass FRAMES 320 KEYS "10:START 40:UP 55:UP 70:A 140:L 180:A 220:B"
    CHECKS 1-320:size=wide 130:picture 205:size=wide 205:picture 205:topdiff=130 270:size=wide 270:picture
    CRC_FRAMES 130 170 205 270)
walk(firered help_party STATE party6_grass FRAMES 340 KEYS "10:START 40:UP 55:UP 70:UP 90:A 160:L 200:A 240:B"
    CHECKS 1-340:size=wide 150:picture 225:size=wide 225:picture 225:topdiff=150 290:size=wide 290:picture
    CRC_FRAMES 150 190 225 290)

# In-battle Yes/No prompt (Master Ball catch -> "Give a nickname to the captured ...?"): two stacked full-width
# Yes/No buttons replace the action grid on the bottom screen, cursor moves YES -> NO -> YES -> NO and selects NO.
# battle_top masks B_WIN_YESNO on BG0 per scanline so the prompt never appears on top while open or during the
# post-selection fade-out.
walk(firered battle_yesno STATE bag_wild_action_menu FRAMES 2145
    KEYS "20:RIGHT 40:A 140:RIGHT 180:RIGHT 210:DOWN 225:DOWN 240:DOWN 260:A 285:A 1150:A 1550:A 1700:A 1980:DOWN 2040:UP 2080:DOWN 2100:A"
    CHECKS 1950:picture 2010:picture 2010:top=1950 2010:bottomdiff=1950 2070:top=1950 2070:bottom=1950 2130:topdiff=1950
    CRC_FRAMES 1950 2010 2070 2130)
walk(emerald battle_yesno STATE bag_wild_action_menu FRAMES 2325
    KEYS "20:RIGHT 40:A 140:RIGHT 170:DOWN 185:DOWN 200:DOWN 220:A 245:A 1000:A 1400:A 1650:A 1800:A 2150:DOWN 2210:UP 2260:DOWN 2280:A"
    CHECKS 2100:picture 2180:picture 2180:top=2100 2180:bottomdiff=2100 2250:top=2100 2250:bottom=2100 2310:topdiff=2100
    CRC_FRAMES 2100 2180 2250 2310)

# Overworld-to-battle transition: Phase 1 pulse, Phase 2 wild horizontal-blinds wipe to black, solid black during
# CB2_InitBattle, and smooth battle UI fade-in on BattleMainCB2.
walk(firered battle_transition STATE route1_grass FRAMES 370
    KEYS "10:LEFT*20 40:RIGHT*20 70:LEFT*20 100:RIGHT*20 130:LEFT*20 160:RIGHT*20 190:LEFT*20 220:RIGHT*20"
    CHECKS 1-370:size=wide 100:picture 270:bottomdiff=100 315:black 348:bottomdiff=315 348:bottomdiff=365
           365:size=wide 365:picture
    CRC_FRAMES 225 270 315 348 365)
walk(emerald battle_transition STATE route101_grass FRAMES 295
    KEYS "10:UP*20 40:UP*20 70:LEFT*20 100:RIGHT*20 130:LEFT*20 160:RIGHT*20"
    CHECKS 1-295:size=wide 60:picture 205:bottomdiff=60 240:black 272:bottomdiff=240 272:bottomdiff=285
           285:size=wide 285:picture
    CRC_FRAMES 150 205 240 272 285)

# ---- Ruby and Sapphire: Emerald's walks where their fixtures allow (Route 101 with one Pokémon; the first battle) ----
# Their start menu has no Pokédex yet (POKéMON, BAG, the player, SAVE, OPTION, EXIT; the cursor on SAVE); the native
# menus run on the top edge-extended to the wide picture (284).

foreach(game ruby sapphire)
    # The battle scene widened with its terrain (Emerald's look), the battle UI rebuilt from the game's own art below.
    walk(${game} battle STATE wild_action_menu FRAMES 120 KEYS "40:A 80:B"
        CHECKS 3-120:size=wide 10:picture 60:bottomdiff=10 110:picture CRC_FRAMES 10 60 110)
    walk(${game} moves STATE wild_move_menu FRAMES 60 CHECKS 3-60:size=wide 30:picture CRC_FRAMES 30)
    walk(${game} intro STATE wild_battle_intro FRAMES 200 CHECKS 200:size=wide 200:picture CRC_FRAMES 100 200)

    # The Bag and the party from the battle: the native menu on the top, the battle's commands dimmed below; back.
    walk(${game} battle_bag STATE wild_action_menu FRAMES 330 KEYS "20:RIGHT 40:A 200:B"
        CHECKS 3-45:size=wide 30:picture 150:picture 150:bottomdiff=30 330:size=wide 330:picture
        CRC_FRAMES 30 150 330)
    walk(${game} battle_party STATE wild_action_menu FRAMES 330 KEYS "20:DOWN 40:A 200:B"
        CHECKS 3-45:size=wide 30:picture 150:picture 150:bottomdiff=30 330:size=wide 330:picture
        CRC_FRAMES 30 150 330)

    # Outside a battle: the widened overworld on the top, the idle party (Ruby / Sapphire's party menu) below.
    walk(${game} route STATE route101_grass FRAMES 60 CHECKS 1-60:size=wide 60:picture CRC_FRAMES 60)
    # The idle party: the icon toggles between its 2 frames (8 frames each at full HP).
    walk(${game} idle STATE route101_grass FRAMES 120 CHECKS 1-120:size=wide 30:picture 38:picture
        38:bottomdiff=30 62:bottom=30
        CRC_FRAMES 30 38)
    # The Bag, the party and the summary from the start menu: the native screens on the top (one 240x160 frame as
    # each opens), the idle party dimmed below; closed, the bright idle party again.
    walk(${game} bag STATE route101_grass FRAMES 360 KEYS "10:START 40:UP 55:UP 70:A 200:B 280:B"
        CHECKS 1-91:size=wide 93-360:size=wide 30:picture 150:picture 150:bottomdiff=30 150:topdiff=30 360:picture
        CRC_FRAMES 30 150 360)
    walk(${game} party STATE route101_grass FRAMES 400 KEYS "10:START 40:UP 55:UP 70:UP 90:A 250:B 300:B"
        CHECKS 1-111:size=wide 113-400:size=wide 30:picture 180:picture 180:bottomdiff=30 180:topdiff=30 400:picture
        CRC_FRAMES 30 180 400)
    walk(${game} summary STATE route101_grass FRAMES 480
        KEYS "10:START 40:UP 55:UP 70:UP 90:A 200:A 240:A 330:B 380:B 420:B"
        CHECKS 1-111:size=wide 113-480:size=wide 300:picture 300:topdiff=180
        CRC_FRAMES 180 300 480)

    # From power-on, no save: the placeholder (the party menu's background, faded with the game) through the intro
    # (240x160 until frame 901) and the title screen (widened from frame 902 once A skips the intro).
    walk(${game} power_on STATE - FRAMES 1500 KEYS "900-1500/60:A" CHECKS 1-901:size=240x160 600:picture 1500:picture
        CRC_FRAMES 300 600 900 1200 1500)

    # Title sequence and Main Menu: the intro 240x160, then the title screen (Groudon / Kyogre) and the Main Menu
    # widened from frame 252 on, with no snap in between.
    walk(${game} title STATE - SAVE route101_grass FRAMES 1250 KEYS "250:A 1000:START"
        CHECKS 1-251:size=240x160 252-1250:size=wide
        CRC_FRAMES 200 850 1200)

    # Widened overworld exploration: Route 101 -> Littleroot Town (map-name popup, side-margin houses) -> a house
    # (240x160 through the warp's fade only).
    walk(${game} overworld_wide STATE route101_grass FRAMES 720
        KEYS "10-120/1:RIGHT 130-280/1:DOWN 290-360/1:LEFT 370-388/1:RIGHT 395-435/1:DOWN 440-510/1:LEFT 520-570/1:UP"
        CHECKS 1-620:size=wide 640-720:size=wide
        CRC_FRAMES 5 250 380 700)
endforeach()

# A level gained (the fixture: the command menu, the foe 2 HP from fainting): Scratch, the messages, the level-up
# window on the bottom (page 1, the gains; page 2, the stats) while the top holds without the game's own window, the
# battle's end, the overworld.
walk(ruby levelup STATE levelup_ready FRAMES 1300 KEYS "20:A 50:A 200-1100/45:A"
    CHECKS 3-900:size=wide 850:picture 900:bottomdiff=850 900:top=850 1300:size=wide
    CRC_FRAMES 760 850 900 1300)
walk(sapphire levelup STATE levelup_ready FRAMES 1400 KEYS "20:A 50:A 200-1100/45:A"
    CHECKS 3-1040:size=wide 990:picture 1040:bottomdiff=990 1040:top=990 1400:size=wide
    CRC_FRAMES 900 990 1040 1400)

# Overworld-to-battle transition: the transition and the battle's setup edge-extended to the wide picture, then the
# widened battle (one 240x160 frame at each hand-over, as Emerald).
walk(ruby battle_transition STATE route101_grass FRAMES 220
    KEYS "10:UP*20 40:UP*20 70:LEFT*20 100:RIGHT*20 130:LEFT*20 160:RIGHT*20"
    CHECKS 1-35:size=wide 37-148:size=wide 150-220:size=wide 200:picture
    CRC_FRAMES 60 120 200)
walk(sapphire battle_transition STATE route101_grass FRAMES 280
    KEYS "10:UP*20 40:LEFT*20 70:RIGHT*20 100:LEFT*20 130:RIGHT*20 160:LEFT*20 190:RIGHT*20 220:LEFT*20 250:RIGHT*20"
    CHECKS 1-95:size=wide 97-208:size=wide 210-280:size=wide 270:picture
    CRC_FRAMES 120 180 270)

# ---- a game with no frontend of its own: the plain frontend, black bottom, the whole frame on the top ----

walk(advancewars power_on STATE - FRAMES 900 KEYS "300:START 400:START 500:A 600:A"
    CHECKS 1-900:size=240x160 1:new 2-900:still 900:black CRC_FRAMES 900)
