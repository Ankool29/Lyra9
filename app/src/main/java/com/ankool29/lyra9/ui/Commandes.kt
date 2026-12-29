package com.ankool29.lyra9.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.changedToUp
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.sin

internal val Fond = Color(0xFF1C1B20)
internal val Relief = Color(0xFF2B2A31)
internal val Trait = Color(0xFF4A4852)
internal val Clair = Color(0xFFEDEAE4)
internal val Gris = Color(0xFFA9A5AE)
internal val Corail = Color(0xFFE8836B)
internal val Bleu = Color(0xFF8FB8DE)

@Composable
internal fun Legende(texte: String, couleur: Color = Gris, gras: Boolean = false) = Text(
    texte, color = couleur, fontSize = 11.sp, lineHeight = 14.sp, maxLines = 1, softWrap = false,
    overflow = TextOverflow.Clip, fontWeight = if (gras) FontWeight.SemiBold else FontWeight.Normal,
)

/**
 * Bouton rotatif : glisser vers le haut ou le bas. S'écarter sur le côté rend le réglage plus fin.
 * Deux tapes rapides : valeur de départ.
 */
@Composable
internal fun Rotatif(
    nom: String, valeur: Float, texte: String, couleur: Color, changer: (Float) -> Unit, defaut: Float,
    modifier: Modifier = Modifier, taille: Dp = 44.dp, course: Dp = 220.dp, repere: Float? = null,
) {
    val v by rememberUpdatedState(valeur)
    val envoi by rememberUpdatedState(changer)
    val memoTape = remember { longArrayOf(0L) }
    Column(
        modifier
            .semantics { contentDescription = nom; stateDescription = texte }
            .pointerInput(course, defaut) {
                awaitEachGesture {
                    val premier = awaitFirstDown()
                    premier.consume()
                    var bouge = 0f
                    var courant = v
                    while (true) {
                        val c = awaitPointerEvent().changes.firstOrNull { it.id == premier.id } ?: break
                        if (c.changedToUp()) {
                            if (bouge < 8.dp.toPx()) {
                                if (c.uptimeMillis - memoTape[0] < 350) { envoi(defaut); memoTape[0] = 0 } else memoTape[0] = c.uptimeMillis
                            }
                            break
                        }
                        val d = c.position - c.previousPosition
                        bouge += abs(d.x) + abs(d.y)
                        if (bouge >= 8.dp.toPx() && d.y != 0f) {
                            val ecart = abs(c.position.x - premier.position.x) / 40.dp.toPx()
                            courant = (courant - d.y / course.toPx() / (1f + ecart * ecart)).coerceIn(0f, 1f)
                            envoi(courant)
                        }
                        c.consume()
                    }
                }
            },
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Legende(nom)
        Canvas(Modifier.size(taille)) {
            val e = 3.dp.toPx()
            val r = size.minDimension / 2 - e
            val coin = Offset(center.x - r, center.y - r)
            val s = Size(2 * r, 2 * r)
            drawCircle(Relief, r - 4.dp.toPx())
            drawArc(Trait, 135f, 270f, false, coin, s, style = Stroke(e, cap = StrokeCap.Round))
            val depart = repere ?: 0f
            drawArc(couleur, 135f + 270f * depart, 270f * (valeur - depart), false, coin, s, style = Stroke(e, cap = StrokeCap.Round))
            val a = Math.toRadians(135.0 + 270.0 * valeur)
            fun point(k: Float) = Offset(center.x + (r * k * cos(a)).toFloat(), center.y + (r * k * sin(a)).toFloat())
            drawLine(Clair, point(0.3f), point(0.7f), 2.dp.toPx(), StrokeCap.Round)
        }
        Legende(texte, Clair)
    }
}

/** Interrupteur à deux positions ; le texte dit la position active. */
@Composable
internal fun Bascule(
    nom: String, active: Boolean, texte: String, couleur: Color, changer: (Boolean) -> Unit, modifier: Modifier = Modifier,
) {
    Column(
        modifier
            .semantics { contentDescription = nom; stateDescription = texte }
            .clickable(remember { MutableInteractionSource() }, null) { changer(!active) },
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Legende(nom)
        Canvas(Modifier.width(24.dp).height(44.dp)) {
            val l = 18.dp.toPx()
            val h = 34.dp.toPx()
            val x = (size.width - l) / 2
            val y = (size.height - h) / 2
            drawRoundRect(if (active) couleur.copy(alpha = 0.35f) else Relief, Offset(x, y), Size(l, h), CornerRadius(l / 2))
            drawRoundRect(if (active) couleur else Trait, Offset(x, y), Size(l, h), CornerRadius(l / 2), style = Stroke(1.5.dp.toPx()))
            val cy = if (active) y + h - l / 2 else y + l / 2
            drawCircle(if (active) couleur else Clair, l / 2 - 3.dp.toPx(), Offset(size.width / 2, cy))
        }
        Legende(texte, Clair)
    }
}
