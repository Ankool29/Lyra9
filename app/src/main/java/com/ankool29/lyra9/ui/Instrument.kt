package com.ankool29.lyra9.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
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
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import com.ankool29.lyra9.Etat
import com.ankool29.lyra9.Presets
import com.ankool29.lyra9.VueRec
import com.ankool29.lyra9.modele.Reglages
import com.ankool29.lyra9.modele.Reglages.ANALOG
import com.ankool29.lyra9.modele.Reglages.DFB
import com.ankool29.lyra9.modele.Reglages.DMIX
import com.ankool29.lyra9.modele.Reglages.DMOD
import com.ankool29.lyra9.modele.Reglages.DRIVE
import com.ankool29.lyra9.modele.Reglages.ET
import com.ankool29.lyra9.modele.Reglages.FAST
import com.ankool29.lyra9.modele.Reglages.FREQ_A
import com.ankool29.lyra9.modele.Reglages.FREQ_B
import com.ankool29.lyra9.modele.Reglages.HOLD
import com.ankool29.lyra9.modele.Reglages.LINK
import com.ankool29.lyra9.modele.Reglages.MOD
import com.ankool29.lyra9.modele.Reglages.PITCH
import com.ankool29.lyra9.modele.Reglages.SELF
import com.ankool29.lyra9.modele.Reglages.SHARP
import com.ankool29.lyra9.modele.Reglages.SOURCE
import com.ankool29.lyra9.modele.Reglages.STRUCTURE
import com.ankool29.lyra9.modele.Reglages.TIME
import com.ankool29.lyra9.modele.Reglages.TOTAL_FB
import com.ankool29.lyra9.modele.Reglages.TRIANGLE
import com.ankool29.lyra9.modele.Reglages.TUNE
import com.ankool29.lyra9.modele.Reglages.VIBRATO
import com.ankool29.lyra9.modele.Reglages.VOLUME
import com.ankool29.lyra9.modele.Reglages.XMIX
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
    etat: Etat, presets: Presets, rec: VueRec, toucher: (Int, Float) -> Unit, couper: () -> Unit,
    niveaux: ((FloatArray) -> Unit)?, figes: FloatArray? = null,
) {
    val courants = remember { figes ?: FloatArray(8) }
    val image = remember { mutableLongStateOf(0L) }
    val imageLfo = remember { mutableFloatStateOf(0f) }
    if (niveaux != null) LaunchedEffect(Unit) {
        val lus = FloatArray(9) // 8 voix, puis le LFO
        while (true) withFrameNanos { t ->
            niveaux(lus)
            // Le voyant a son propre état : son clignotement ne redessine pas les capteurs
            if (abs(lus[8] - imageLfo.floatValue) > 0.05f) imageLfo.floatValue = lus[8]
            // On ne redessine que si quelque chose a bougé
            if ((0 until 8).any { abs(lus[it] - courants[it]) > 0.002f || (lus[it] == 0f && courants[it] != 0f) }) {
                lus.copyInto(courants, 0, 0, 8)
                image.longValue = t
            }
        }
    }

    var panneau by remember { mutableStateOf(Panneau.AUCUN) }
    Box(Modifier.fillMaxSize()) {
    Column(
        Modifier.fillMaxSize().background(Brush.verticalGradient(listOf(Facade, Fond)))
            .windowInsetsPadding(WindowInsets.displayCutout).padding(horizontal = 6.dp, vertical = 4.dp),
        verticalArrangement = Arrangement.spacedBy(5.dp),
    ) {
        Barre(presets, rec, { panneau = it }) {
            etat[HOLD] = 0f
            etat[HOLD + 1] = 0f
            if (etat[DFB] > Reglages.FB_CALME) etat[DFB] = Reglages.FB_CALME
            couper()
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(5.dp)) {
            @Composable
            fun RowScope.bouton(i: Int, nom: String, titre: String, texte: String = pourcent(etat[i]), course: Dp = 200.dp) = Rotatif(
                nom, titre, etat[i], texte, Clair, { etat[i] = it }, Reglages.defaut(i), Modifier.weight(1f), HAUT, course,
            )
            // Levier dont la position haute vaut 1
            @Composable
            fun RowScope.levier(i: Int, nom: String, titre: String, haut: String, bas: String, repos: Int = -1) = Levier(
                nom, titre, listOf(haut, bas), if (etat[i] > 0.5f) 0 else 1, Clair, { etat[i] = if (it == 0) 1f else 0f }, Modifier.weight(1f), HAUT, repos,
            )
            Section("HYPER LFO", 4f, Modifier, voyant = { imageLfo.floatValue }) {
                bouton(FREQ_A, "FREQ A", "FREQ A", Reglages.texteLfo(etat[FREQ_A]), 300.dp)
                bouton(FREQ_B, "FREQ B", "FREQ B", Reglages.texteLfo(etat[FREQ_B]), 300.dp)
                levier(ET, "MODE", "MODE", "AND", "OR")
                levier(LINK, "LINK", "LINK", "oui", "non")
            }
            Section("MOD DELAY", 8f, Modifier) {
                bouton(TIME, "TIME 1", "TIME 1", Reglages.texteTemps(etat[TIME]), 300.dp)
                bouton(DMOD, "MOD DELAY 1", "MOD 1")
                bouton(TIME + 1, "TIME 2", "TIME 2", Reglages.texteTemps(etat[TIME + 1]), 300.dp)
                bouton(DMOD + 1, "MOD DELAY 2", "MOD 2")
                levier(SELF, "SOURCE DELAY", "SOURCE", "SELF", "LFO")
                levier(TRIANGLE, "ONDE", "ONDE", "TRI", "SQR")
                bouton(DFB, "FB", "FB")
                bouton(DMIX, "MIX DELAY", "MIX")
            }
            Section("DISTORTION", 4f, Modifier) {
                bouton(DRIVE, "DRIVE", "DRIVE")
                bouton(XMIX, "MIX DISTORTION", "MIX")
                Rotatif("VOLUME", "VOL", etat[VOLUME], pourcent(etat[VOLUME]), Clair, { etat[VOLUME] = it }, Reglages.defaut(VOLUME), Modifier.weight(1f), HAUT)
                bouton(ANALOG, "ANALOG", "ANALOG")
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
    when (panneau) {
        Panneau.LISTE -> PanneauPresets(presets) { panneau = Panneau.AUCUN }
        Panneau.ENREGISTRER -> PanneauEnregistrer(presets) { panneau = Panneau.AUCUN }
        Panneau.AUCUN -> if (rec.message != null) PanneauRec(rec)
    }
    }
}

@Composable
private fun RowScope.Section(titre: String, poids: Float, modifier: Modifier, voyant: (() -> Float)? = null, contenu: @Composable RowScope.() -> Unit) {
    Column(
        modifier.weight(poids).drawBehind { cadre(Trait) }.padding(horizontal = 3.dp, vertical = 2.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Legende(titre, Clair, gras = true)
            if (voyant != null) Canvas(Modifier.padding(start = 6.dp).size(8.dp)) {
                drawCircle(Color(0xFF26402B))
                drawCircle(Color(0xFF7CE38B), alpha = ((voyant() + 1f) / 2f).coerceIn(0f, 1f))
            }
        }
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
