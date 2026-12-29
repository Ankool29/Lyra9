package com.ankool29.lyra9.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.selected
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.ankool29.lyra9.Etat
import com.ankool29.lyra9.modele.Reglages
import com.ankool29.lyra9.modele.Reglages.MOD
import com.ankool29.lyra9.modele.Reglages.SOURCE
import com.ankool29.lyra9.modele.Reglages.STRUCTURE
import com.ankool29.lyra9.modele.Reglages.VIBRATO

private fun nomPaire(p: Int) = "${2 * p + 1}-${2 * p + 2}"
private fun couleurPaire(p: Int) = if (p < 2) Corail else Bleu

/** Modulation : qui module qui (schéma vivant), profondeur et source de chaque paire. */
@Composable
internal fun PageFm(etat: Etat) {
    Column(Modifier.fillMaxSize(), verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Row(Modifier.fillMaxWidth().weight(1f), verticalAlignment = Alignment.CenterVertically) {
            val une = etat[STRUCTURE] > 0.5f
            Bascule("STRUCTURE", une, if (une) "1 boucle" else "2 boucles", Clair, { etat[STRUCTURE] = if (it) 1f else 0f }, Modifier.width(74.dp))
            Schema(etat, Modifier.weight(1f).fillMaxHeight())
            val vib = etat[VIBRATO] > 0.5f
            Bascule("VIBRATO", vib, if (vib) "oui" else "non", Clair, { etat[VIBRATO] = if (it) 1f else 0f }, Modifier.width(74.dp))
        }
        Row(Modifier.fillMaxWidth()) {
            for (p in 0 until 4) Rotatif(
                "MOD ${nomPaire(p)}", etat[MOD + p], pourcent(etat[MOD + p]), couleurPaire(p), { etat[MOD + p] = it },
                Reglages.defaut(MOD + p), Modifier.weight(1f), taille = 46.dp, course = 300.dp,
            )
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            for (p in 0 until 4) ChoixSource(p, etat[SOURCE + p], { etat[SOURCE + p] = it }, Modifier.weight(1f))
        }
    }
}

@Composable
private fun ChoixSource(p: Int, valeur: Float, choisir: (Float) -> Unit, modifier: Modifier) {
    Column(modifier, horizontalAlignment = Alignment.CenterHorizontally) {
        Legende("SOURCE ${nomPaire(p)}")
        Column(Modifier.padding(top = 3.dp).clip(RoundedCornerShape(8.dp)).background(Relief)) {
            for ((nom, x) in listOf("FM" to Reglages.FM, "arrêt" to Reglages.ARRET, "TOTAL FB" to Reglages.RETOUR)) {
                val actif = valeur == x
                val fond = when { !actif -> Relief; x == Reglages.ARRET -> Trait; else -> couleurPaire(p) }
                Box(
                    Modifier.fillMaxWidth().height(28.dp).clip(RoundedCornerShape(8.dp)).background(fond)
                        .semantics { contentDescription = "SOURCE ${nomPaire(p)} $nom"; selected = actif }
                        .clickable { choisir(x) },
                    contentAlignment = Alignment.Center,
                ) {
                    Text(nom, color = if (actif && x != Reglages.ARRET) Fond else Clair, fontSize = 12.sp, maxLines = 1, softWrap = false)
                }
            }
        }
    }
}

/** Les quatre paires en carré et la sortie au centre. Une flèche par modulation active, plus épaisse avec MOD. */
@Composable
private fun Schema(etat: Etat, modifier: Modifier) {
    val mesure = rememberTextMeasurer()
    Canvas(modifier) {
        val l = 48.dp.toPx()
        val h = 26.dp.toPx()
        // 1-2 en haut à gauche, 3-4 en haut à droite, 5-6 en bas à droite, 7-8 en bas à gauche : la grande boucle tourne
        val gauche = l / 2 + 2.dp.toPx()
        val droite = size.width - gauche
        val haut = h / 2 + 2.dp.toPx()
        val bas = size.height - haut
        val centres = listOf(Offset(gauche, haut), Offset(droite, haut), Offset(droite, bas), Offset(gauche, bas))
        val milieu = Offset(size.width / 2, size.height / 2)

        fun boite(c: Offset, nom: String, couleur: Color, active: Boolean) {
            val o = Offset(c.x - l / 2, c.y - h / 2)
            drawRoundRect(if (active) couleur.copy(alpha = 0.25f) else Relief, o, Size(l, h), CornerRadius(6.dp.toPx()))
            drawRoundRect(couleur, o, Size(l, h), CornerRadius(6.dp.toPx()), style = Stroke(1.5.dp.toPx()))
            val t = mesure.measure(nom, TextStyle(color = Clair, fontSize = 12.sp, fontWeight = FontWeight.SemiBold))
            drawText(t, topLeft = Offset(c.x - t.size.width / 2, c.y - t.size.height / 2))
        }

        val retour = (0 until 4).any { etat[SOURCE + it] == Reglages.RETOUR }
        for (p in 0 until 4) {
            val ep = 1.5.dp.toPx() + 3.dp.toPx() * etat[MOD + p]
            val c = centres[p]
            when (etat[SOURCE + p]) {
                Reglages.FM -> {
                    val m = Reglages.modulatrice(p, etat[STRUCTURE])
                    val s = centres[m]
                    // Aller et retour décalés pour rester lisibles
                    val d = 6.dp.toPx()
                    if (s.y == c.y) {
                        val sens = if (c.x > s.x) 1f else -1f
                        val y = c.y - d * sens
                        fleche(Offset(s.x + sens * (l / 2 + 4.dp.toPx()), y), Offset(c.x - sens * (l / 2 + 4.dp.toPx()), y), couleurPaire(m), ep)
                    } else {
                        val sens = if (c.y > s.y) 1f else -1f
                        fleche(Offset(s.x, s.y + sens * (h / 2 + 4.dp.toPx())), Offset(c.x, c.y - sens * (h / 2 + 4.dp.toPx())), couleurPaire(m), ep)
                    }
                }
                Reglages.RETOUR -> {
                    val sx = if (c.x > milieu.x) 1f else -1f
                    val sy = if (c.y > milieu.y) 1f else -1f
                    fleche(
                        Offset(milieu.x + sx * l * 0.3f, milieu.y + sy * (h / 2 + 3.dp.toPx())),
                        Offset(c.x - sx * l * 0.3f, c.y - sy * (h / 2 + 4.dp.toPx())), Clair, ep,
                    )
                }
            }
        }
        for (p in 0 until 4) boite(centres[p], nomPaire(p), couleurPaire(p), etat[SOURCE + p] != Reglages.ARRET)
        if (retour) boite(milieu, "sortie", Clair, false)
    }
}

private fun DrawScope.fleche(de: Offset, a: Offset, couleur: Color, epaisseur: Float) {
    val d = a - de
    val n = d.getDistance().coerceAtLeast(1f)
    val u = Offset(d.x / n, d.y / n)
    val t = epaisseur * 1.2f + 4.dp.toPx()
    val base = a - u * t
    drawLine(couleur, de, base, epaisseur, StrokeCap.Butt)
    val cote = Offset(-u.y, u.x) * (t * 0.6f)
    drawPath(Path().apply { moveTo(a.x, a.y); lineTo(base.x + cote.x, base.y + cote.y); lineTo(base.x - cote.x, base.y - cote.y); close() }, couleur)
}
