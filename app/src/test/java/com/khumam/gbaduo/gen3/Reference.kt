package com.khumam.gbaduo.gen3

import java.io.ByteArrayOutputStream
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.channels.FileChannel
import java.nio.file.Files
import java.nio.file.StandardCopyOption
import java.nio.file.StandardOpenOption
import java.util.TreeMap
import java.util.zip.CRC32

/**
 * The oracle's pictures for the C translation (docs/rewrite-spec.md 8.1; read by core/tests/gen3). With the environment
 * variable GEN3_REFERENCE naming a folder, every picture a test builds is written there, each under a key that names
 * the test class, the test, the release and the case ("BagScreenRomTest/theRebuildMatchesTheGamesPixels/firered/
 * bag_firered_open"). Without it nothing is written and every call here only hands its picture back.
 *
 * In the folder:
 * - `<key>.pix`: 16 bytes ("DPIX", then the version 1, the width and the height as little-endian 32-bit numbers), then
 *   width x height little-endian 32-bit values: the IntArray as the Kotlin built it (ARGB), all 32 bits, row by row.
 * - `<key>.txt`: values that go with pictures (where a picture is placed, or a test's generated input), as text.
 * - `manifest.txt`: one line per file, sorted: `<key>.pix <width> <height> <CRC32 of the pixel bytes>` or
 *   `<key>.txt <bytes> <CRC32 of the bytes>`, the CRC32s as 8 hex digits. Kept up to date as files are written (under a
 *   lock on `manifest.lock`), so test classes may run in any order and in more than one JVM.
 *
 * A key written twice with other contents is an error (it would hide a picture). So is a file already in the folder
 * with other contents: a reference run starts with an empty folder.
 *
 * Two tests build pictures only for their mockups, so a reference run must set GEN3_MOCKUPS and POPUP_MOCKS (to any
 * scratch folder) as well; a run without them stops here instead of leaving pictures out.
 */
internal object Reference {

    private val dir: File? = System.getenv("GEN3_REFERENCE")?.takeIf { it.isNotEmpty() }?.let(::File)

    /** What this JVM has written: file name to the CRC32 of its contents. */
    private val written = HashMap<String, Long>()

    init {
        if (dir != null) {
            for (needed in listOf("GEN3_MOCKUPS", "POPUP_MOCKS")) {
                check(!System.getenv(needed).isNullOrEmpty()) {
                    "GEN3_REFERENCE is set but $needed is not: set it to a scratch folder too, or the pictures the " +
                        "tests build only for their mockups are missing from the reference"
                }
            }
            dir.mkdirs()
        }
    }

    /** Whether pictures are being written. */
    val on: Boolean get() = dir != null

    /** Writes [pixels] ([width] x [height], ARGB) as the picture [key]; gives [pixels] back. */
    fun picture(key: String, pixels: IntArray, width: Int, height: Int): IntArray {
        if (dir == null) return pixels
        check(width > 0 && height > 0 && pixels.size == width * height) {
            "reference picture $key: ${pixels.size} pixels are not $width x $height"
        }
        val body = ByteBuffer.allocate(pixels.size * 4).order(ByteOrder.LITTLE_ENDIAN)
        for (p in pixels) body.putInt(p)
        val header = ByteBuffer.allocate(HEADER_BYTES).order(ByteOrder.LITTLE_ENDIAN)
        header.put(MAGIC).putInt(VERSION).putInt(width).putInt(height)
        val crc = crc(body.array())
        store("$key.pix", header.array() + body.array(), crc, "$width $height ${hex(crc)}")
        return pixels
    }

    /** Writes [text] (ASCII, lines ending in a line feed) as the text [key]. */
    fun text(key: String, text: String) {
        if (dir == null) return
        check(text.all { it == '\n' || it in ' '..'~' }) { "reference text $key: not plain ASCII" }
        val bytes = text.toByteArray(Charsets.US_ASCII)
        val crc = crc(bytes)
        store("$key.txt", bytes, crc, "${bytes.size} ${hex(crc)}")
    }

    private fun crc(bytes: ByteArray): Long = CRC32().apply { update(bytes) }.value

    private fun hex(crc: Long): String = "%08X".format(crc)

    @Synchronized
    private fun store(name: String, bytes: ByteArray, crc: Long, manifestFields: String) {
        check(NAME.matches(name) && ".." !in name) { "reference key $name: only letters, digits, _ . - and / make a key" }
        val before = written[name]
        check(before == null || before == crc) {
            "REFERENCE KEY WRITTEN TWICE WITH DIFFERENT CONTENTS: $name (CRC32 ${hex(before!!)}, then ${hex(crc)}). " +
                "Two pictures share one key; give each its own."
        }
        if (before != null) return
        val file = File(dir, name)
        if (file.isFile) {
            check(file.readBytes().contentEquals(bytes)) {
                "REFERENCE FILE ALREADY THERE WITH DIFFERENT CONTENTS: $file. Either two pictures share this key " +
                    "(written by another test JVM) or the folder holds an older run: start with an empty folder."
            }
        } else {
            file.parentFile.mkdirs()
            val part = File(file.path + ".part")
            part.writeBytes(bytes)
            Files.move(part.toPath(), file.toPath(), StandardCopyOption.REPLACE_EXISTING)
        }
        list(name, "$name $manifestFields")
        written[name] = crc
    }

    /** Puts [line] for the file [name] into the manifest, which stays sorted by file name. */
    private fun list(name: String, line: String) {
        val lock = File(dir, "manifest.lock").toPath()
        FileChannel.open(lock, StandardOpenOption.CREATE, StandardOpenOption.WRITE).use { channel ->
            channel.lock().use {
                val manifest = File(dir, "manifest.txt")
                val lines = TreeMap<String, String>()
                if (manifest.isFile) {
                    for (old in manifest.readLines(Charsets.US_ASCII)) if (old.isNotEmpty()) lines[old.substringBefore(' ')] = old
                }
                if (lines[name] == line) return
                lines[name] = line
                val out = ByteArrayOutputStream()
                for (l in lines.values) out.write((l + "\n").toByteArray(Charsets.US_ASCII))
                val part = File(manifest.path + ".part")
                part.writeBytes(out.toByteArray())
                Files.move(part.toPath(), manifest.toPath(), StandardCopyOption.REPLACE_EXISTING)
            }
        }
    }

    private val MAGIC = byteArrayOf('D'.code.toByte(), 'P'.code.toByte(), 'I'.code.toByte(), 'X'.code.toByte())
    private const val VERSION = 1
    private const val HEADER_BYTES = 16
    private val NAME = Regex("[A-Za-z0-9_.-]+(/[A-Za-z0-9_.-]+)*")
}
