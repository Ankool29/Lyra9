package com.ankool29.lyra9

import android.content.SharedPreferences
import androidx.compose.runtime.mutableFloatStateOf
import com.ankool29.lyra9.modele.Reglages
import kotlin.math.abs

/** Réglages affichés à l'écran, envoyés au moteur et gardés d'une fois sur l'autre. */
class Etat(private val memoire: SharedPreferences?, private val envoyer: (Int, Float) -> Unit) {
    private val valeurs = List(Reglages.NB) { i ->
        mutableFloatStateOf(lireMemoire(i).takeIf { it in 0f..1f } ?: Reglages.defaut(i))
    }

    private fun lireMemoire(i: Int): Float {
        val x = memoire?.getFloat("r$i", Float.NaN) ?: return Float.NaN
        // Avant la façade paysage, TOTAL FB était une position de SOURCE : on garde le même son
        if (i == Reglages.TOTAL_FB && x.isNaN()) return if ((0 until 4).any { lireMemoire(Reglages.SOURCE + it) == Reglages.LFO }) 1f else x
        return x
    }

    operator fun get(i: Int) = valeurs[i].floatValue

    operator fun set(i: Int, x: Float) {
        valeurs[i].floatValue = x.coerceIn(0f, 1f)
        envoyer(i, Reglages.versMoteur(i, valeurs[i].floatValue))
    }

    fun toutEnvoyer() = valeurs.forEachIndexed { i, v -> envoyer(i, Reglages.versMoteur(i, v.floatValue)) }

    fun copie() = FloatArray(Reglages.NB) { valeurs[it].floatValue }

    /** Applique un preset. VOLUME n'en fait pas partie : pas de saut de niveau. */
    fun appliquer(v: FloatArray) {
        for (i in 0 until Reglages.NB) if (i != Reglages.VOLUME) this[i] = v[i]
    }

    fun pareilQue(v: FloatArray) = (0 until Reglages.NB).all { it == Reglages.VOLUME || abs(valeurs[it].floatValue - v[it]) < 1e-4f }

    fun enregistrer() {
        memoire?.edit()?.apply { valeurs.forEachIndexed { i, v -> putFloat("r$i", v.floatValue) } }?.apply()
    }
}
