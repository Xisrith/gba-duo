package com.khumam.gbaduo.gen3

/** The GBA BIOS's LZ77 (type 0x10), as the games compress their art. */
object Lz77 {
    /** Decompresses the stream at [offset] in [data]; null if it isn't one (or runs past the end). */
    fun decompress(data: ByteArray, offset: Int = 0): ByteArray? {
        if (offset + 4 > data.size || data[offset].toInt() and 0xFF != 0x10) return null
        val size = (data[offset + 1].toInt() and 0xFF) or ((data[offset + 2].toInt() and 0xFF) shl 8) or
            ((data[offset + 3].toInt() and 0xFF) shl 16)
        val out = ByteArray(size)
        var o = 0
        var p = offset + 4
        while (o < size) {
            if (p >= data.size) return null
            val flags = data[p++].toInt() and 0xFF
            for (bit in 0 until 8) {
                if (o >= size) break
                if (flags and (0x80 shr bit) != 0) {
                    if (p + 1 >= data.size) return null
                    val b0 = data[p].toInt() and 0xFF
                    val b1 = data[p + 1].toInt() and 0xFF
                    p += 2
                    val distance = (((b0 and 0xF) shl 8) or b1) + 1
                    val count = (b0 shr 4) + 3
                    if (distance > o) return null
                    repeat(count) {
                        if (o < size) {
                            out[o] = out[o - distance]
                            o++
                        }
                    }
                } else {
                    if (p >= data.size) return null
                    out[o++] = data[p++]
                }
            }
        }
        return out
    }
}
