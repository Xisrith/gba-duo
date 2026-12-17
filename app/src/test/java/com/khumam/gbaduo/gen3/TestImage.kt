package com.khumam.gbaduo.gen3

import java.io.File

/** An ARGB picture, read from and written to the plain PNGs the research scripts write (RGB, no filter). */
internal class TestImage(val width: Int, val height: Int, val pixels: IntArray = IntArray(width * height)) {
    fun getRGB(x: Int, y: Int): Int = pixels[y * width + x]
    fun setRGB(x: Int, y: Int, c: Int) { pixels[y * width + x] = c }

    fun write(file: File) {
        val raw = java.io.ByteArrayOutputStream()
        for (y in 0 until height) {
            raw.write(0)
            for (x in 0 until width) {
                val c = pixels[y * width + x]
                raw.write((c shr 16) and 255); raw.write((c shr 8) and 255); raw.write(c and 255)
            }
        }
        val out = java.io.DataOutputStream(file.outputStream())
        out.write(byteArrayOf(0x89.toByte(), 'P'.code.toByte(), 'N'.code.toByte(), 'G'.code.toByte(), 13, 10, 26, 10))
        fun chunk(type: String, data: ByteArray) {
            out.writeInt(data.size)
            val t = type.toByteArray(Charsets.US_ASCII)
            out.write(t); out.write(data)
            val crc = java.util.zip.CRC32().apply { update(t); update(data) }
            out.writeInt(crc.value.toInt())
        }
        val header = java.nio.ByteBuffer.allocate(13).putInt(width).putInt(height).put(8).put(2).put(0).put(0).put(0).array()
        chunk("IHDR", header)
        val packed = java.io.ByteArrayOutputStream()
        java.util.zip.DeflaterOutputStream(packed).use { it.write(raw.toByteArray()) }
        chunk("IDAT", packed.toByteArray())
        chunk("IEND", ByteArray(0))
        out.close()
    }

    companion object {
        fun read(file: File): TestImage {
            val d = file.readBytes()
            var i = 8
            var w = 0
            var h = 0
            val idat = java.io.ByteArrayOutputStream()
            fun int(at: Int) = ((d[at].toInt() and 255) shl 24) or ((d[at + 1].toInt() and 255) shl 16) or
                ((d[at + 2].toInt() and 255) shl 8) or (d[at + 3].toInt() and 255)
            while (i < d.size) {
                val n = int(i)
                val type = String(d, i + 4, 4, Charsets.US_ASCII)
                if (type == "IHDR") { w = int(i + 8); h = int(i + 12) }
                if (type == "IDAT") idat.write(d, i + 8, n)
                i += 12 + n
            }
            val rows = java.util.zip.InflaterInputStream(idat.toByteArray().inputStream()).readBytes()
            val img = TestImage(w, h)
            for (y in 0 until h) for (x in 0 until w) {
                val o = y * (w * 3 + 1) + 1 + x * 3
                img.pixels[y * w + x] = (0xFF shl 24) or ((rows[o].toInt() and 255) shl 16) or
                    ((rows[o + 1].toInt() and 255) shl 8) or (rows[o + 2].toInt() and 255)
            }
            return img
        }
    }
}
