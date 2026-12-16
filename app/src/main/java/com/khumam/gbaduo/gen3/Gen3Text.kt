package com.khumam.gbaduo.gen3

/** The Gen III (English) character encoding, for names and battle messages read from the game. */
object Gen3Text {

    private const val END = 0xFF
    private const val NEWLINE = 0xFE
    private const val PLACEHOLDER = 0xFD
    private const val CONTROL = 0xFC
    private const val PARAGRAPH = 0xFB
    private const val SCROLL = 0xFA

    /** Bytes after a 0xFC control code, by code (pret's text control codes); codes not listed take one. */
    private val CONTROL_ARGS = mapOf(0x04 to 3, 0x07 to 0, 0x09 to 0, 0x0A to 0, 0x0F to 0, 0x15 to 0, 0x16 to 0, 0x17 to 0, 0x18 to 0)

    private val CHARS: Map<Int, Char> = buildMap {
        put(0x00, ' ')
        put(0x1B, 'é')
        for (i in 0..9) put(0xA1 + i, '0' + i)
        put(0xAB, '!'); put(0xAC, '?'); put(0xAD, '.'); put(0xAE, '-'); put(0xB0, '…')
        put(0xB1, '“'); put(0xB2, '”'); put(0xB3, '‘'); put(0xB4, '’'); put(0xB5, '♂'); put(0xB6, '♀')
        put(0xB8, ','); put(0xBA, '/'); put(0xF0, ':')
        for (i in 0 until 26) {
            put(0xBB + i, 'A' + i)
            put(0xD5 + i, 'a' + i)
        }
    }

    /**
     * Decodes up to [max] bytes from [byteAt] (an index into the string) until its end mark. Line and paragraph
     * breaks become [lineBreak]; control codes and placeholders are skipped; unknown characters are dropped.
     */
    fun decode(max: Int, lineBreak: String = "\n", byteAt: (Int) -> Int): String {
        val out = StringBuilder()
        var i = 0
        while (i < max) {
            val b = byteAt(i) and 0xFF
            i++
            when (b) {
                END -> break
                NEWLINE, PARAGRAPH, SCROLL -> if (out.isNotEmpty() && !out.endsWith(lineBreak)) out.append(lineBreak)
                PLACEHOLDER -> i++
                CONTROL -> {
                    val code = byteAt(i) and 0xFF
                    i += 1 + (CONTROL_ARGS[code] ?: 1)
                }
                else -> CHARS[b]?.let(out::append)
            }
        }
        return out.toString().trim()
    }
}
