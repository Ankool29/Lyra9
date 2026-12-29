package com.ankool29.lyra9

import com.ankool29.lyra9.modele.Wav
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.ByteArrayOutputStream
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.sin

class WavTest {
    @Test fun conversion() {
        for (fs in listOf(44100, 48000, 96000)) {
            val n = fs * 2
            val b = ByteBuffer.allocate(4 * n).order(ByteOrder.LITTLE_ENDIAN)
            for (i in 0 until n) b.putFloat((0.8 * sin(2 * PI * 1000 * i / fs)).toFloat())
            val f = File.createTempFile("rec", ".f32").apply { writeBytes(b.array()) }
            val s = ByteArrayOutputStream()
            Wav.convertir(f, fs, s)
            f.delete()
            val w = ByteBuffer.wrap(s.toByteArray()).order(ByteOrder.LITTLE_ENDIAN)
            assertEquals(44 + 3 * 88200, w.limit())
            assertEquals(44100, w.getInt(24))
            assertEquals(24, w.getShort(34).toInt())
            assertEquals(3 * 88200, w.getInt(40))
            var pire = 0.0
            for (i in 1000 until 87000) {
                val o = 44 + 3 * i
                val v = (w.get(o).toInt() and 255) or ((w.get(o + 1).toInt() and 255) shl 8) or (w.get(o + 2).toInt() shl 16)
                pire = maxOf(pire, abs(v / 8388607.0 - 0.8 * sin(2 * PI * 1000 * i / 44100)))
            }
            assertTrue("$fs Hz : écart $pire", pire < 1e-3)
        }
    }

    @Test fun presets() {
        val d = File("build/tmp-presets2").apply { deleteRecursively(); mkdirs() }
        val etat = Etat(null) { _, _ -> }
        val p = Presets(d, etat, null)
        etat[0] = 0.123f
        assertTrue(p.enregistrer("Mon son"))
        assertTrue(!p.enregistrer("Départ") && !p.enregistrer("  "))
        etat[0] = 0.9f
        assertTrue(p.modifie)
        val q = Presets(d, etat, null)
        assertEquals("Mon son", q.miens.single().nom)
        val volume = etat[com.ankool29.lyra9.modele.Reglages.VOLUME]
        q.charger(q.miens[0])
        assertEquals(0.123f, etat[0])
        assertEquals(volume, etat[com.ankool29.lyra9.modele.Reglages.VOLUME])
        q.supprimer(q.miens[0])
        assertTrue(Presets(d, etat, null).miens.isEmpty())
        for (u in Presets.usine) assertTrue(u.nom, u.valeurs.all { it in 0f..1f })
    }
}
