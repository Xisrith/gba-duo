package com.khumam.gbaduo.storage

import com.khumam.gbaduo.library.Platform
import java.io.File

/**
 * One folder per game holding everything that belongs to it:
 * `files/games/<platform>/<Title> [<code>-]<CRC32>/{game.sav, states/slotN.ss, settings.json}`.
 *
 * Identity is platform + ROM CRC32, so moving/renaming the ROM or keeping it in
 * two library folders never splits its save. The title is only there to keep the
 * folder readable: lookups match on the CRC suffix. Pure, no Android deps.
 */
class GameStorage private constructor(val dir: File) {

    val saveFile: File get() = File(dir, "game.sav")
    val statesDir: File get() = File(dir, "states")

    fun stateFile(slot: Int): File = File(statesDir, "slot$slot.ss")

    /** Every per-game setting, in `settings.json`. */
    val settings: GameSettings get() = GameSettings(File(dir, "settings.json"))

    /** The save state slot (1..9) that quick save and quick load use. Invalid or missing is 1. */
    var currentSlot: Int
        get() = settings.getInt(GameSettingsKeys.SLOT)?.takeIf { it in 1..9 } ?: 1
        set(value) = settings.put(GameSettingsKeys.SLOT, value.coerceIn(1, 9))

    /** Written when the game is left (Auto save) and loaded when it opens (Auto load); shown in the quick menu as its own slot. */
    val autoState: File get() = File(statesDir, "auto.ss")

    /** `gba`, `gbc` or `gb`: the folder above this one. */
    val platformId: String get() = dir.parentFile?.name.orEmpty()

    /** `<Title> [<code>-]<CRC32>`: also the folder's name in the save folder, if one is set. */
    val folderName: String get() = dir.name

    /** Creates the game folder (and `states/`) if missing. Call before anything writes into it. */
    fun ensureDirs(): GameStorage {
        statesDir.mkdirs()
        return this
    }

    companion object {
        private const val MAX_TITLE_LENGTH = 48

        /** Finds this game's existing folder by CRC (even if its title part differs), or names a new one. Doesn't create it. */
        fun forGame(filesDir: File, platform: Platform, title: String, gameCode: String, crc32: Long): GameStorage {
            val platformDir = File(File(filesDir, "games"), platform.id)
            val tag = crcTag(crc32)
            val existing = platformDir.listFiles()?.firstOrNull { it.isDirectory && hasCrcTag(it.name, tag) }
            return GameStorage(existing ?: File(platformDir, folderName(title, gameCode, crc32)))
        }

        fun folderName(title: String, gameCode: String, crc32: Long): String {
            val code = gameCode.trim().takeIf { it.isNotEmpty() && it.all { c -> c.isLetterOrDigit() || c == '-' } }
            val prefix = if (code != null) "$code-" else ""
            return "${sanitizeTitle(title)} [$prefix${crcTag(crc32)}]"
        }

        /** Keeps the title readable but safe on any filesystem (also if saves are ever copied to SD/FAT). */
        fun sanitizeTitle(title: String): String {
            val cleaned = title
                .map { c -> if (c.isLetterOrDigit() || c in " .-_()&'!,+") c else ' ' }
                .joinToString("")
                .replace(Regex("\\s+"), " ")
                .trim()
                .trimStart('.')
                .take(MAX_TITLE_LENGTH)
                .trim()
            return cleaned.ifEmpty { "Game" }
        }

        private fun crcTag(crc32: Long): String = "%08X".format(crc32 and 0xFFFFFFFFL)

        /** The CRC32 tag of a game folder name (`"...[BPEE-1F1C08FB]"` -> `"1F1C08FB"`), or null if it isn't one. */
        fun crcTagOf(folderName: String): String? {
            val m = Regex("[\\[-]([0-9A-F]{8})]$").find(folderName) ?: return null
            return m.groupValues[1]
        }

        /** Whether two game folder names are the same game: same CRC, whatever the title part says. */
        fun sameGame(a: String, b: String): Boolean {
            val tag = crcTagOf(a) ?: return false
            return hasCrcTag(b, tag)
        }

        private fun hasCrcTag(name: String, tag: String): Boolean {
            val suffix = "$tag]"
            if (!name.endsWith(suffix) || name.length <= suffix.length) return false
            return name[name.length - suffix.length - 1] in "[-"
        }
    }
}
