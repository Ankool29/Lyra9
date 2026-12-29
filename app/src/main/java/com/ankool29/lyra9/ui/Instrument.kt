package com.ankool29.lyra9.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.displayCutout
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import com.ankool29.lyra9.Etat
import com.ankool29.lyra9.modele.Reglages
import com.ankool29.lyra9.modele.Reglages.FAST
import com.ankool29.lyra9.modele.Reglages.HOLD
import com.ankool29.lyra9.modele.Reglages.MOD
import com.ankool29.lyra9.modele.Reglages.PITCH
import com.ankool29.lyra9.modele.Reglages.SHARP
import com.ankool29.lyra9.modele.Reglages.SOURCE
import com.ankool29.lyra9.modele.Reglages.STRUCTURE
import com.ankool29.lyra9.modele.Reglages.TOTAL_FB
import com.ankool29.lyra9.modele.Reglages.TUNE
import com.ankool29.lyra9.modele.Reglages.VIBRATO
import com.ankool29.lyra9.modele.Reglages.VOLUME
import kotlin.math.abs
import kotlin.math.roundToInt

private val HAUT = 40.dp // commandes du bandeau supérieur
private val MILIEU = 46.dp
private val ACCORD = 50.dp

private fun pourcent(x: Float) = "${(x * 100).roundToInt()} %"

/**
 * Façade en paysage : LFO, delay et distorsion en haut, voix au milieu, capteurs en bas.
 * [niveaux] nul : affichage fixe de [figes] (captures de test).
 */
@Composable
fun Instrument(
    etat: Etat, toucher: (Int, Float) -> Unit, couper: () -> Unit,
    niveaux: ((FloatArray) -> Unit)?, figes: FloatArray? = null,
) {
    val courants = remember { figes ?: FloatArray(8) }
    val image = remember { mutableLongStateOf(0L) }
    if (niveaux != null) LaunchedEffect(Unit) {
        val lus = FloatArray(8)
        while (true) withFrameNanos { t ->
            niveaux(lus)
            // On ne redessine que si quelque chose a bougé
            if ((0 until 8).any { abs(lus[it] - courants[it]) > 0.002f || (lus[it] == 0f && courants[it] != 0f) }) {
                lus.copyInto(courants)
                image.longValue = t
            }
        }
    }

    Column(
        Modifier.fillMaxSize().background(Brush.verticalGradient(listOf(Panneau, Fond)))
            .windowInsetsPadding(WindowInsets.displayCutout).padding(horizontal = 6.dp, vertical = 4.dp),
        verticalArrangement = Arrangement.spacedBy(5.dp),
    ) {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(5.dp)) {
            val eteint = Modifier.alpha(0.4f)
            Section("HYPER LFO · étape 3", 4f, eteint) {
                RotatifEteint("FREQ A", Modifier.weight(1f), HAUT)
                RotatifEteint("FREQ B", Modifier.weight(1f), HAUT)
                LevierEteint("MODE", listOf("AND", "OR"), Modifier.weight(1f), HAUT)
                LevierEteint("LINK", listOf("oui", "non"), Modifier.weight(1f), HAUT)
            }
            Section("MOD DELAY · étape 3", 8f, eteint) {
                RotatifEteint("TIME 1", Modifier.weight(1f), HAUT)
                RotatifEteint("MOD 1", Modifier.weight(1f), HAUT)
                RotatifEteint("TIME 2", Modifier.weight(1f), HAUT)
                RotatifEteint("MOD 2", Modifier.weight(1f), HAUT)
                LevierEteint("SOURCE", listOf("SELF", "LFO"), Modifier.weight(1f), HAUT)
                LevierEteint("ONDE", listOf("TRI", "SQR"), Modifier.weight(1f), HAUT)
                RotatifEteint("FB", Modifier.weight(1f), HAUT)
                RotatifEteint("MIX", Modifier.weight(1f), HAUT)
            }
            Section("DISTORTION", 4f, Modifier) {
                RotatifEteint("DRIVE", eteint.weight(1f), HAUT)
                RotatifEteint("MIX", eteint.weight(1f), HAUT)
                Rotatif("VOLUME", "VOL", etat[VOLUME], pourcent(etat[VOLUME]), Clair, { etat[VOLUME] = it }, Reglages.defaut(VOLUME), Modifier.weight(1f), HAUT)
                BoutonCouper(Modifier.weight(1f), HAUT) {
                    etat[HOLD] = 0f
                    etat[HOLD + 1] = 0f
                    couper()
                }
            }
        }
        Row(Modifier.fillMaxWidth().height(IntrinsicSize.Min), horizontalArrangement = Arrangement.spacedBy(5.dp)) {
            Groupe(etat, 0, Corail, Modifier.weight(1f))
            Column(Modifier.width(78.dp).fillMaxHeight(), verticalArrangement = Arrangement.SpaceBetween) {
                fun regler(i: Int) = { n: Int -> etat[i] = if (n == 0) 1f else 0f }
                fun position(i: Int) = if (etat[i] > 0.5f) 0 else 1
                Levier("TOTAL FB", "TOTAL FB", listOf("oui", "non"), position(TOTAL_FB), Corail, regler(TOTAL_FB), Modifier.fillMaxWidth(), 30.dp, repos = 1)
                Levier("STRUCTURE", "34>56 · 78>12", listOf("1 boucle", "2 boucles"), position(STRUCTURE), Corail, regler(STRUCTURE), Modifier.fillMaxWidth(), 30.dp, repos = 1)
                Levier("VIBRATO", "VIBRATO", listOf("oui", "non"), position(VIBRATO), Corail, regler(VIBRATO), Modifier.fillMaxWidth(), 30.dp, repos = 1)
            }
            Groupe(etat, 1, Bleu, Modifier.weight(1f))
        }
        Capteurs(courants, { image.longValue }, toucher, Modifier.fillMaxWidth().weight(1f))
    }
}

@Composable
private fun RowScope.Section(titre: String, poids: Float, modifier: Modifier, contenu: @Composable RowScope.() -> Unit) {
    Column(
        modifier.weight(poids).drawBehind { cadre(Trait) }.padding(horizontal = 3.dp, vertical = 2.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Legende(titre, Clair, gras = true)
        Row(Modifier.fillMaxWidth(), content = contenu)
    }
}

/** Quatre voix : modulation, forme d'onde et groupe en haut, accord et FAST en dessous. */
@Composable
private fun Groupe(etat: Etat, g: Int, couleur: Color, modifier: Modifier) {
    val octaves = Reglages.octaves(etat[PITCH + g])
    Column(
        modifier.drawBehind { cadre(couleur.copy(alpha = 0.5f)) }.padding(horizontal = 3.dp, vertical = 3.dp),
        verticalArrangement = Arrangement.spacedBy(3.dp),
    ) {
        Row(Modifier.fillMaxWidth()) {
            Paire(etat, g * 2, couleur)
            Rotatif("HOLD ${g + 1}", "HOLD", etat[HOLD + g], pourcent(etat[HOLD + g]), couleur, { etat[HOLD + g] = it }, 0f, Modifier.weight(1f), MILIEU)
            Rotatif(
                "PITCH ${g + 1}", "PITCH", etat[PITCH + g], Reglages.texteDemiTons(etat[PITCH + g]), couleur, { etat[PITCH + g] = it },
                Reglages.PITCH_NEUTRE, Modifier.weight(1f), MILIEU, course = 350.dp,
            )
            Paire(etat, g * 2 + 1, couleur)
        }
        Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
            for (p in g * 2 until g * 2 + 2) {
                Accord(etat, 2 * p, octaves, couleur)
                val court = etat[FAST + p] > 0.5f
                Levier(
                    "FAST ${2 * p + 1}-${2 * p + 2}", "FAST", listOf("long", "court"), if (court) 1 else 0, couleur,
                    { etat[FAST + p] = it.toFloat() }, Modifier.weight(1f), repos = 0,
                )
                Accord(etat, 2 * p + 1, octaves, couleur)
            }
        }
    }
}

/** SOURCE, MOD et SHARP d'une paire de voix. */
@Composable
private fun RowScope.Paire(etat: Etat, p: Int, couleur: Color) {
    val paire = "${2 * p + 1}-${2 * p + 2}"
    val valeurs = listOf(Reglages.FM, Reglages.ARRET, Reglages.LFO)
    Levier(
        "SOURCE $paire", "SOURCE", listOf("FM", "off", "LFO"), valeurs.indexOf(etat[SOURCE + p]).coerceAtLeast(0).let { if (etat[SOURCE + p] in valeurs) it else 1 },
        couleur, { etat[SOURCE + p] = valeurs[it] }, Modifier.weight(1f), MILIEU, repos = 1,
    )
    Rotatif("MOD $paire", "MOD", etat[MOD + p], pourcent(etat[MOD + p]), couleur, { etat[MOD + p] = it }, Reglages.defaut(MOD + p), Modifier.weight(1f), MILIEU, course = 280.dp)
    Rotatif("SHARP $paire", "SHARP", etat[SHARP + p], pourcent(etat[SHARP + p]), couleur, { etat[SHARP + p] = it }, Reglages.defaut(SHARP + p), Modifier.weight(1f), MILIEU)
}

@Composable
private fun RowScope.Accord(etat: Etat, v: Int, octaves: Float, couleur: Color) = Rotatif(
    "TUNE ${v + 1}", "TUNE ${v + 1}", etat[TUNE + v], Reglages.texteNote(Reglages.midi(v, etat[TUNE + v]) + 12f * octaves), couleur,
    { etat[TUNE + v] = it }, Reglages.defaut(TUNE + v), Modifier.weight(1f), ACCORD, course = 500.dp, texteFixe = true,
)

/** Poussoir : coupe tout le son et remet HOLD à zéro. */
@Composable
private fun BoutonCouper(modifier: Modifier, taille: Dp, action: () -> Unit) {
    Column(
        modifier.semantics { contentDescription = "COUPER" }.clickable(onClick = action),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Legende("COUPER")
        Canvas(Modifier.size(taille)) {
            val r = size.minDimension / 2
            drawCircle(Brush.verticalGradient(listOf(Color(0xFF4B4951), Color(0xFF121115))), r * 0.8f)
            drawCircle(Color(0xFFB5452F), r * 0.62f)
            val u = r / 20f
            fun o(x: Float, y: Float) = Offset(center.x + x * u, center.y + y * u)
            drawPath(
                Path().apply {
                    val pts = listOf(o(-8f, -2.5f), o(-5f, -2.5f), o(-1f, -6f), o(-1f, 6f), o(-5f, 2.5f), o(-8f, 2.5f))
                    moveTo(pts[0].x, pts[0].y); pts.drop(1).forEach { lineTo(it.x, it.y) }; close()
                },
                Clair,
            )
            drawLine(Clair, o(2f, -3f), o(8f, 3f), 1.8f * u, StrokeCap.Round)
            drawLine(Clair, o(8f, -3f), o(2f, 3f), 1.8f * u, StrokeCap.Round)
        }
    }
}
