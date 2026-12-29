package com.ankool29.lyra9

import android.graphics.Bitmap
import android.graphics.Canvas
import androidx.activity.ComponentActivity
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.test.ExperimentalTestApi
import androidx.compose.ui.test.click
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.test.onNodeWithContentDescription
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.onRoot
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performTouchInput
import com.ankool29.lyra9.modele.Reglages
import com.ankool29.lyra9.ui.Instrument
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import java.io.File

/** Écran dessiné et touché sans téléphone, à la taille du S25 Ultra. */
@OptIn(ExperimentalTestApi::class)
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [34], qualifiers = "w832dp-h384dp-land-xxhdpi")
class CaptureTest {
    @get:Rule val ecran = createAndroidComposeRule<ComponentActivity>()

    private fun presets(etat: Etat) = Presets(File("build/tmp-presets").apply { deleteRecursively(); mkdirs() }, etat, null)

    private fun capturer(nom: String) {
        ecran.waitForIdle()
        val vue = ecran.activity.window.decorView
        val image = Bitmap.createBitmap(vue.width, vue.height, Bitmap.Config.ARGB_8888)
        ecran.runOnUiThread { vue.draw(Canvas(image)) }
        File("build/captures").mkdirs()
        File("build/captures/$nom.png").outputStream().use { image.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }

    @Test fun leviers() {
        val etat = Etat(null) { _, _ -> }
        ecran.setContent { Instrument(etat, presets(etat), VueRec(), { _, _ -> }, {}, null, FloatArray(8)) }
        fun haut(nom: String) = ecran.onNodeWithContentDescription(nom).performTouchInput { click(Offset(centerX, height * 0.4f)) }
        fun bas(nom: String) = ecran.onNodeWithContentDescription(nom).performTouchInput { click(Offset(centerX, height * 0.95f)) }
        haut("SOURCE 1-2")
        assertEquals(Reglages.FM, etat[Reglages.SOURCE])
        bas("SOURCE 1-2")
        assertEquals(Reglages.ARRET, etat[Reglages.SOURCE])
        bas("SOURCE 1-2")
        assertEquals(Reglages.LFO, etat[Reglages.SOURCE])
        for ((nom, i) in listOf("STRUCTURE" to Reglages.STRUCTURE, "TOTAL FB" to Reglages.TOTAL_FB, "VIBRATO" to Reglages.VIBRATO, "FAST 7-8" to Reglages.FAST + 3,
            "MODE" to Reglages.ET, "LINK" to Reglages.LINK, "SOURCE DELAY" to Reglages.SELF)) {
            haut(nom)
            assertEquals(nom, 1f, etat[i])
        }
        capturer("leviers")
    }

    @Test fun presetsEtRec() {
        val etat = Etat(null) { _, _ -> }
        val p = presets(etat)
        val rec = VueRec()
        var demarres = 0
        rec.basculer = { demarres++ }
        ecran.setContent { Instrument(etat, p, rec, { _, _ -> }, {}, null, FloatArray(8)) }
        ecran.onNodeWithContentDescription("Preset suivant").performClick()
        assertEquals(Presets.usine[1].nom, p.nom)
        assertTrue(etat[Reglages.HOLD] > 0f)
        etat[Reglages.HOLD] = 0.5f
        ecran.onNodeWithContentDescription("Enregistrer le preset").performClick()
        capturer("enregistrer-preset")
        ecran.onNodeWithText("Enregistrer").performClick()
        assertEquals(1, p.miens.size)
        assertEquals(0.5f, p.miens[0].valeurs[Reglages.HOLD])
        ecran.onNodeWithContentDescription("Choisir un preset").performClick()
        capturer("liste-presets")
        ecran.onNodeWithText(Presets.usine[0].nom).performClick()
        assertEquals(0f, etat[Reglages.HOLD])
        ecran.onNodeWithContentDescription("Enregistrer le son").performClick()
        assertEquals(1, demarres)
        rec.enCours = true
        rec.secondes = 75
        capturer("rec")
        rec.enCours = false
        rec.peutEnvoyer = true
        rec.message = "Musique / Lyra9 / Lyra9 2026-12-29 13h45.wav"
        capturer("rec-fini")
    }

    @Test fun gestes() {
        val envois = mutableListOf<Pair<Int, Float>>()
        var coupe = 0
        val etat = Etat(null) { _, _ -> }
        etat[Reglages.HOLD + 1] = 0.6f
        etat[Reglages.FAST + 2] = 1f
        etat[Reglages.DFB] = 0.8f
        ecran.setContent {
            Instrument(etat, presets(etat), VueRec(), { v, f -> envois += v to f }, { coupe++ }, null, floatArrayOf(1f, .7f, .4f, .1f, 0f, .5f, .9f, .2f))
        }
        ecran.waitForIdle()
        capturer("ecran")

        // Deux doigts sur deux capteurs, puis glissé de l'un vers un troisième
        ecran.onRoot().performTouchInput {
            down(0, Offset(width * 0.08f, height * 0.8f))
            down(1, Offset(width * 0.95f, height * 0.9f))
            moveTo(0, Offset(width * 0.19f, height * 0.8f))
            up(0)
            up(1)
        }
        assertTrue(envois.any { it.first == 0 && it.second > 0f })
        assertTrue(envois.any { it.first == 7 && it.second > 0f })
        assertTrue(envois.any { it.first == 1 && it.second > 0f })
        for (v in listOf(0, 1, 7)) assertEquals("voix $v relâchée", 0f, envois.last { it.first == v }.second)

        val avant = etat[Reglages.TUNE]
        ecran.onNodeWithContentDescription("TUNE 1").performTouchInput {
            down(center); moveBy(Offset(0f, -60f)); moveBy(Offset(0f, -60f)); up()
        }
        assertTrue(etat[Reglages.TUNE] > avant)
        ecran.onNodeWithContentDescription("FAST 1-2").performClick()
        assertEquals(1f, etat[Reglages.FAST])
        ecran.onNodeWithContentDescription("COUPER").performClick()
        assertEquals(1, coupe)
        assertEquals(Reglages.FB_CALME, etat[Reglages.DFB])
        assertEquals(0f, etat[Reglages.HOLD + 1])
    }
}
