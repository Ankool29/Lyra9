package com.ankool29.lyra9

import com.ankool29.lyra9.modele.Reglages
import org.junit.Assert.assertEquals
import org.junit.Test

class ReglagesTest {
    @Test fun accordDeDepart() {
        assertEquals(440f, Reglages.versMoteur(7, Reglages.defaut(7)), 0.1f)
        assertEquals("A4", Reglages.texteNote(Reglages.midi(7, Reglages.defaut(7))))
        assertEquals("D2", Reglages.texteNote(Reglages.midi(0, Reglages.defaut(0))))
    }

    @Test fun textes() {
        assertEquals("C4 +20", Reglages.texteNote(60.2f))
        assertEquals("B3 −30", Reglages.texteNote(58.7f))
        assertEquals("0", Reglages.texteDemiTons(Reglages.PITCH_NEUTRE))
        assertEquals("+12.0", Reglages.texteDemiTons(1f))
    }

    @Test fun pitch() {
        assertEquals(1f, Reglages.versMoteur(Reglages.PITCH, Reglages.PITCH_NEUTRE), 1e-5f)
        assertEquals(2f, Reglages.versMoteur(Reglages.PITCH, 1f), 1e-4f)
    }

    @Test fun modulatrices() {
        assertEquals(listOf(1, 0, 3, 2), (0..3).map { Reglages.modulatrice(it, 0f) })
        assertEquals(listOf(3, 0, 1, 2), (0..3).map { Reglages.modulatrice(it, 1f) })
    }

    @Test fun reglagesDansLeursLimites() {
        for (i in 0 until Reglages.NB) assert(Reglages.defaut(i) in 0f..1f)
    }
}
