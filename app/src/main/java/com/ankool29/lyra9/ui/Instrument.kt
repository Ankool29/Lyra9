package com.ankool29.lyra9.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.systemBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.ankool29.lyra9.Etat
import com.ankool29.lyra9.modele.Reglages
import com.ankool29.lyra9.modele.Reglages.FAST
import com.ankool29.lyra9.modele.Reglages.HOLD
import com.ankool29.lyra9.modele.Reglages.PITCH
import com.ankool29.lyra9.modele.Reglages.SHARP
import com.ankool29.lyra9.modele.Reglages.TUNE
import com.ankool29.lyra9.modele.Reglages.VOLUME
import kotlin.math.roundToInt

internal fun pourcent(x: Float) = "${(x * 100).roundToInt()} %"

/** Onglets de réglages en haut, capteurs toujours visibles en bas. [niveaux] nul : affichage fixe de [figes] (captures de test). */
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
            if ((0 until 8).any { kotlin.math.abs(lus[it] - courants[it]) > 0.002f || (lus[it] == 0f && courants[it] != 0f) }) {
                lus.copyInto(courants)
                image.longValue = t
            }
        }
    }

    var onglet by rememberSaveable { mutableIntStateOf(0) }
    Column(Modifier.fillMaxSize().background(Fond).systemBarsPadding().padding(horizontal = 8.dp)) {
        Row(Modifier.fillMaxWidth().padding(horizontal = 4.dp), verticalAlignment = Alignment.CenterVertically) {
            Onglets(onglet) { onglet = it }
            Spacer(Modifier.weight(1f))
            BoutonCouper {
                etat[HOLD] = 0f
                etat[HOLD + 1] = 0f
                couper()
            }
            Spacer(Modifier.width(12.dp))
            Rotatif("VOLUME", etat[VOLUME], pourcent(etat[VOLUME]), Clair, { etat[VOLUME] = it }, Reglages.defaut(VOLUME), taille = 36.dp)
        }
        // Même hauteur pour tous les onglets : les capteurs ne bougent pas
        Box(Modifier.fillMaxWidth().height(334.dp)) {
            if (onglet == 0) Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Groupe(etat, 0, Corail)
                Groupe(etat, 1, Bleu)
            } else PageFm(etat)
        }
        Spacer(Modifier.height(8.dp))
        Capteurs(courants, { image.longValue }, toucher, Modifier.fillMaxWidth().weight(1f))
        Spacer(Modifier.height(6.dp))
    }
}

@Composable
private fun Onglets(actif: Int, choisir: (Int) -> Unit) {
    Row(Modifier.clip(RoundedCornerShape(20.dp)).background(Relief)) {
        listOf("Voix", "FM").forEachIndexed { i, nom ->
            Text(
                nom, color = if (i == actif) Fond else Clair, fontSize = 14.sp, fontWeight = FontWeight.SemiBold, maxLines = 1,
                modifier = Modifier.clip(RoundedCornerShape(20.dp)).background(if (i == actif) Clair else Relief)
                    .clickable { choisir(i) }.padding(horizontal = 18.dp, vertical = 9.dp),
            )
        }
    }
}

/** Réglages d'un groupe de quatre voix. */
@Composable
private fun Groupe(etat: Etat, g: Int, couleur: Color) {
    val v0 = g * 4
    val octaves = Reglages.octaves(etat[PITCH + g])
    Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
        Row(Modifier.fillMaxWidth()) {
            for (v in v0 until v0 + 4) {
                val note = Reglages.texteNote(Reglages.midi(v, etat[TUNE + v]) + 12f * octaves)
                Rotatif(
                    "TUNE ${v + 1}", etat[TUNE + v], note, couleur, { etat[TUNE + v] = it }, Reglages.defaut(TUNE + v),
                    Modifier.weight(1f), taille = 50.dp, course = 600.dp,
                )
            }
        }
        Row(Modifier.fillMaxWidth()) {
            for (p in g * 2 until g * 2 + 2) {
                val paire = "${2 * p + 1}-${2 * p + 2}"
                Rotatif(
                    "SHARP $paire", etat[SHARP + p], pourcent(etat[SHARP + p]), couleur, { etat[SHARP + p] = it },
                    Reglages.defaut(SHARP + p), Modifier.weight(1f),
                )
                val court = etat[FAST + p] > 0.5f
                Bascule("FAST $paire", court, if (court) "court" else "long", couleur, { etat[FAST + p] = if (it) 1f else 0f }, Modifier.weight(1f))
            }
            Rotatif(
                "PITCH", etat[PITCH + g], Reglages.texteDemiTons(etat[PITCH + g]), couleur, { etat[PITCH + g] = it },
                Reglages.PITCH_NEUTRE, Modifier.weight(1f), repere = Reglages.PITCH_NEUTRE, course = 400.dp,
            )
            Rotatif("HOLD", etat[HOLD + g], pourcent(etat[HOLD + g]), couleur, { etat[HOLD + g] = it }, 0f, Modifier.weight(1f))
        }
    }
}

@Composable
private fun BoutonCouper(action: () -> Unit) {
    Row(
        Modifier.clip(RoundedCornerShape(20.dp)).background(Relief).clickable(onClick = action).padding(horizontal = 14.dp, vertical = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Canvas(Modifier.size(18.dp)) {
            val u = size.width / 18f
            drawPath(
                Path().apply {
                    moveTo(1 * u, 6 * u); lineTo(4.5f * u, 6 * u); lineTo(9 * u, 2 * u); lineTo(9 * u, 16 * u)
                    lineTo(4.5f * u, 12 * u); lineTo(1 * u, 12 * u); close()
                },
                Clair,
            )
            drawLine(Clair, Offset(12 * u, 6.5f * u), Offset(17 * u, 11.5f * u), 1.6f * u, StrokeCap.Round)
            drawLine(Clair, Offset(17 * u, 6.5f * u), Offset(12 * u, 11.5f * u), 1.6f * u, StrokeCap.Round)
        }
        Spacer(Modifier.width(8.dp))
        Text("Couper", color = Clair, fontSize = 13.sp, maxLines = 1)
    }
}
