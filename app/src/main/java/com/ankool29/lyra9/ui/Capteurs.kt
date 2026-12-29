package com.ankool29.lyra9.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.systemGestureExclusion
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.clipPath
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.geometry.RoundRect
import androidx.compose.ui.input.pointer.PointerType
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

/**
 * Les 8 capteurs, en une rangée. Haut du capteur = contact franc, bas = contact léger
 * (attaque lente, voix entrouverte). Au S Pen, c'est la pression qui compte.
 * On peut glisser d'un capteur à l'autre. Le remplissage montre l'enveloppe de la voix.
 */
@Composable
internal fun Capteurs(niveaux: FloatArray, image: () -> Long, toucher: (Int, Float) -> Unit, modifier: Modifier = Modifier) {
    val envoi by rememberUpdatedState(toucher)
    val mesure = rememberTextMeasurer()
    Canvas(
        modifier.systemGestureExclusion().pointerInput(Unit) {
            val forces = FloatArray(8)
            try {
                awaitPointerEventScope {
                    while (true) {
                        val ev = awaitPointerEvent()
                        val neuves = FloatArray(8)
                        for (c in ev.changes) {
                            c.consume()
                            if (!c.pressed) continue
                            val l = size.width / 8f
                            val h = size.height.toFloat()
                            val col = (c.position.x / l).toInt().coerceIn(0, 7)
                            val haut = 1f - c.position.y / h
                            val force = if (c.type == PointerType.Stylus) c.pressure else (haut - 0.08f) / 0.72f
                            val v = col
                            neuves[v] = maxOf(neuves[v], force.coerceIn(0.08f, 1f))
                        }
                        for (v in 0 until 8) if (neuves[v] != forces[v]) { forces[v] = neuves[v]; envoi(v, neuves[v]) }
                    }
                }
            } finally {
                for (v in 0 until 8) if (forces[v] > 0f) envoi(v, 0f)
            }
        },
    ) {
        image() // redessine quand les niveaux changent
        val l = size.width / 8
        val h = size.height
        val m = 3.dp.toPx()
        val rayon = CornerRadius(10.dp.toPx())
        for (v in 0 until 8) {
            val couleur = if (v < 4) Corail else Bleu
            val o = Offset(v * l + m, m)
            val s = Size(l - 2 * m, h - 2 * m)
            val forme = Path().apply { addRoundRect(RoundRect(Rect(o, s), rayon)) }
            drawPath(forme, Brush.verticalGradient(listOf(Color(0xFF55525C), Color(0xFF36343C)), o.y, o.y + s.height))
            clipPath(forme) {
                val n = niveaux[v].coerceIn(0f, 1f)
                drawRect(couleur.copy(alpha = 0.25f + 0.6f * n), Offset(o.x, o.y + s.height * (1 - n)), Size(s.width, s.height * n))
            }
            drawPath(forme, couleur.copy(alpha = 0.7f), style = Stroke(1.5.dp.toPx()))
            val t = mesure.measure("${v + 1}", TextStyle(color = Clair, fontSize = 18.sp, fontWeight = FontWeight.SemiBold))
            drawText(t, topLeft = Offset(o.x + (s.width - t.size.width) / 2, o.y + s.height - t.size.height - 6.dp.toPx()))
        }
    }
}
