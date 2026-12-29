package com.ankool29.lyra9.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.size
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.input.pointer.changedToUp
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.sin

internal val Fond = Color(0xFF1C1B20)
internal val Panneau = Color(0xFF2A2930)
internal val Trait = Color(0xFF55525C)
internal val Clair = Color(0xFFEDEAE4)
internal val Gris = Color(0xFFB9B5BE)
internal val Corail = Color(0xFFE8836B)
internal val Bleu = Color(0xFF8FB8DE)

@Composable
internal fun Legende(texte: String, couleur: Color = Gris, gras: Boolean = false) = Text(
    texte, color = couleur, fontSize = 10.sp, lineHeight = 13.sp, maxLines = 1, softWrap = false,
    overflow = TextOverflow.Visible, fontWeight = if (gras) FontWeight.SemiBold else FontWeight.Normal,
)

/** Potentiomètre : graduations, jupe sombre, capuchon ivoire et trait de repère. */
private fun DrawScope.potentiometre(valeur: Float, couleur: Color) {
    val r = size.minDimension / 2
    fun point(v: Float, k: Float): Offset {
        val a = Math.toRadians(135.0 + 270.0 * v)
        return Offset(center.x + (r * k * cos(a)).toFloat(), center.y + (r * k * sin(a)).toFloat())
    }
    for (i in 0..10) drawLine(if (i / 10f <= valeur + 0.001f) couleur else Trait, point(i / 10f, 0.86f), point(i / 10f, 0.99f), 1.5.dp.toPx())
    drawCircle(Color.Black.copy(alpha = 0.4f), r * 0.76f, center + Offset(0f, r * 0.07f))
    drawCircle(Brush.verticalGradient(listOf(Color(0xFF4B4951), Color(0xFF121115)), center.y - r * 0.75f, center.y + r * 0.75f), r * 0.75f)
    drawCircle(Brush.verticalGradient(listOf(Color(0xFFF7F2E8), Color(0xFFBDB5A6)), center.y - r * 0.55f, center.y + r * 0.55f), r * 0.55f)
    drawLine(Fond, point(valeur, 0.08f), point(valeur, 0.53f), 2.5.dp.toPx(), StrokeCap.Butt)
    drawLine(Clair, point(valeur, 0.57f), point(valeur, 0.73f), 2.5.dp.toPx(), StrokeCap.Butt)
}

/**
 * Bouton rotatif : glisser vers le haut ou le bas. S'écarter sur le côté rend le réglage plus fin.
 * Deux tapes rapides : valeur de départ. Pendant le réglage, la valeur remplace le nom.
 */
@Composable
internal fun Rotatif(
    nom: String, titre: String, valeur: Float, texte: String, couleur: Color, changer: (Float) -> Unit, defaut: Float,
    modifier: Modifier = Modifier, taille: Dp = 46.dp, course: Dp = 200.dp, texteFixe: Boolean = false,
) {
    val v by rememberUpdatedState(valeur)
    val envoi by rememberUpdatedState(changer)
    val memoTape = remember { longArrayOf(0L) }
    var enMain by remember { mutableStateOf(false) }
    Column(
        modifier
            .semantics { contentDescription = nom; stateDescription = texte }
            .pointerInput(course, defaut) {
                awaitEachGesture {
                    val premier = awaitFirstDown()
                    premier.consume()
                    var bouge = 0f
                    var courant = v
                    enMain = true
                    try {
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
                    } finally {
                        enMain = false
                    }
                }
            },
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        if (enMain && !texteFixe) Legende(texte, Clair, gras = true) else Legende(titre)
        Canvas(Modifier.size(taille)) { potentiometre(valeur, couleur) }
        if (texteFixe) Legende(texte, Clair)
    }
}

/**
 * Levier métallique à deux ou trois positions, listées de haut en bas.
 * Deux positions : une tape bascule. Trois : une tape au-dessus ou au-dessous du centre avance d'un cran.
 */
@Composable
internal fun Levier(
    nom: String, titre: String, positions: List<String>, choix: Int, couleur: Color, choisir: (Int) -> Unit,
    modifier: Modifier = Modifier, hauteur: Dp = 46.dp, repos: Int = -1,
) {
    val c by rememberUpdatedState(choix)
    val envoi by rememberUpdatedState(choisir)
    Column(
        modifier
            .semantics { contentDescription = nom; stateDescription = positions[choix] }
            .pointerInput(positions.size) {
                awaitEachGesture {
                    val premier = awaitFirstDown()
                    premier.consume()
                    while (true) {
                        val e = awaitPointerEvent().changes.firstOrNull { it.id == premier.id } ?: break
                        val up = e.changedToUp()
                        e.consume()
                        if (!up) continue
                        val dy = e.position.y - premier.position.y
                        val milieu = size.height - hauteur.toPx() / 2
                        val sens = when {
                            abs(dy) > 10.dp.toPx() -> if (dy < 0) -1 else 1
                            positions.size == 2 -> if (c == 0) 1 else -1
                            else -> if (premier.position.y < milieu) -1 else 1
                        }
                        val n = (c + sens).coerceIn(0, positions.size - 1)
                        if (n != c) envoi(n)
                        break
                    }
                }
            },
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Legende(titre)
        DessinLevier(positions, choix, if (choix == repos) Clair else couleur, hauteur)
    }
}

@Composable
private fun DessinLevier(positions: List<String>, choix: Int, couleur: Color, hauteur: Dp) {
    val mesure = rememberTextMeasurer()
    Canvas(Modifier.fillMaxWidth().height(hauteur)) {
        val textes = positions.mapIndexed { i, t ->
            mesure.measure(t, TextStyle(color = if (i == choix) couleur else Gris.copy(alpha = 0.7f), fontSize = 9.sp, fontWeight = if (i == choix) FontWeight.Bold else FontWeight.Normal), softWrap = false)
        }
        val corps = 18.dp.toPx()
        val ecart = 4.dp.toPx()
        val largeur = corps + ecart + textes.maxOf { it.size.width }
        val x = (size.width - largeur) / 2 + corps / 2
        val cy = size.height / 2
        // Écrou et fente
        drawCircle(Brush.verticalGradient(listOf(Color(0xFFC9C6CE), Color(0xFF6A6771)), cy - corps / 2, cy + corps / 2), corps / 2, Offset(x, cy))
        drawCircle(Color(0xFF17161A), corps * 0.3f, Offset(x, cy))
        // Tige, vue de face au centre, inclinée sinon
        val k = if (positions.size == 1) 0f else 2f * choix / (positions.size - 1) - 1f
        val bout = Offset(x, cy + k * (size.height / 2 - 6.dp.toPx()))
        drawLine(Color(0xFF9B98A3), Offset(x, cy), bout, 5.dp.toPx(), StrokeCap.Round)
        val r = 5.5.dp.toPx()
        drawCircle(Brush.radialGradient(listOf(Color.White, Color(0xFFA6A3AD)), bout - Offset(r * 0.3f, r * 0.3f), r * 1.4f), r, bout)
        textes.forEachIndexed { i, t ->
            val f = if (positions.size == 1) 0.5f else i / (positions.size - 1f)
            drawText(t, topLeft = Offset(x + corps / 2 + ecart, f * (size.height - t.size.height)))
        }
    }
}

/** Potentiomètre dessiné mais pas encore branché. */
@Composable
internal fun RotatifEteint(titre: String, modifier: Modifier, taille: Dp) =
    Column(modifier, horizontalAlignment = Alignment.CenterHorizontally) {
        Legende(titre)
        Canvas(Modifier.size(taille)) { potentiometre(0f, Trait) }
    }

/** Levier dessiné mais pas encore branché. */
@Composable
internal fun LevierEteint(titre: String, positions: List<String>, modifier: Modifier, hauteur: Dp) =
    Column(modifier, horizontalAlignment = Alignment.CenterHorizontally) {
        Legende(titre)
        DessinLevier(positions, 1, Gris, hauteur)
    }

internal fun DrawScope.cadre(couleur: Color) = drawRoundRect(
    couleur, Offset.Zero, Size(size.width, size.height), CornerRadius(8.dp.toPx()),
    style = androidx.compose.ui.graphics.drawscope.Stroke(1.dp.toPx()),
)
