package com.ankool29.lyra9.modele

import kotlin.math.abs
import kotlin.math.pow
import kotlin.math.roundToInt

/** Réglages de l'instrument, tous entre 0 et 1. Numéros identiques à ceux de moteur.h. */
object Reglages {
    const val TUNE = 0 // 8 voix
    const val SHARP = 8 // 4 paires
    const val FAST = 12 // 4 paires (0 = long, 1 = court)
    const val PITCH = 16 // 2 groupes
    const val HOLD = 18 // 2 groupes
    const val VOLUME = 20
    const val MOD = 21 // 4 paires
    const val SOURCE = 25 // 4 paires : FM, ARRET ou LFO
    const val STRUCTURE = 29 // 0 = deux boucles de 4 voix, 1 = une boucle des 8
    const val VIBRATO = 30
    const val TOTAL_FB = 31 // la sortie remplace le LFO
    const val FREQ_A = 32
    const val FREQ_B = 33
    const val ET = 34 // 1 = AND, 0 = OR
    const val LINK = 35
    const val TIME = 36 // 2 lignes
    const val DMOD = 38 // 2 lignes
    const val SELF = 40 // 1 = SELF, 0 = LFO
    const val TRIANGLE = 41 // 1 = triangle, 0 = carré
    const val DFB = 42
    const val DMIX = 43
    const val DRIVE = 44
    const val XMIX = 45
    const val ANALOG = 46 // souffle, fuites entre voix, dérive, écarts entre voix
    const val NB = 47

    /** Au-delà, le delay sonne tout seul : COUPER ramène FB ici. */
    const val FB_CALME = 0.45f

    /** Hyper LFO : de 0,1 à 160 Hz. */
    fun hertzLfo(x: Float) = 0.1f * 1600f.pow(x)

    /** Delay : de 8 ms à 1,45 s. */
    fun secondes(x: Float) = 0.008f * 2f.pow(7.5f * x)

    const val ARRET = 0f
    const val FM = 0.5f
    const val LFO = 1f

    /** Position du bouton PITCH où le groupe n'est pas transposé. */
    const val PITCH_NEUTRE = 0.8f

    // Étendue de chaque voix, en notes MIDI : basses 1-2, médiums 3-6, aigus 7-8
    private fun bas(v: Int) = when { v < 2 -> -4f; v < 6 -> 8f; else -> 20f }
    private fun haut(v: Int) = when { v < 2 -> 93f; v < 6 -> 109f; else -> 117f }

    fun midi(v: Int, tune: Float) = bas(v) + (haut(v) - bas(v)) * tune.coerceIn(0f, 1f).pow(0.6f)
    fun tune(v: Int, midi: Float) = ((midi - bas(v)) / (haut(v) - bas(v))).coerceIn(0f, 1f).pow(1f / 0.6f)
    fun hertz(midi: Float) = 440f * 2f.pow((midi - 69f) / 12f)
    fun octaves(pitch: Float) = (pitch - PITCH_NEUTRE) * 5f

    /** Valeur envoyée au moteur : Hz pour TUNE, facteur pour PITCH, telle quelle sinon. */
    fun versMoteur(i: Int, x: Float): Float = when (i) {
        in TUNE until SHARP -> hertz(midi(i, x))
        in PITCH until HOLD -> 2f.pow(octaves(x))
        VOLUME -> x * x
        FREQ_A, FREQ_B -> hertzLfo(x)
        TIME, TIME + 1 -> secondes(x)
        else -> x
    }

    /** Accord de départ : ré mineur ouvert (ré la ré fa la do mi la). */
    private val accord = floatArrayOf(38f, 45f, 50f, 53f, 57f, 60f, 64f, 69f)

    fun defaut(i: Int): Float = when (i) {
        in TUNE until SHARP -> tune(i, accord[i])
        in SHARP until FAST -> 0.25f
        in PITCH until HOLD -> PITCH_NEUTRE
        VOLUME -> 0.8f
        in MOD until SOURCE -> 0.35f
        FREQ_A -> 0.35f
        FREQ_B -> 0.45f
        TIME -> 0.55f
        TIME + 1 -> 0.7f
        DMOD, DMOD + 1 -> 0.1f
        TRIANGLE -> 1f
        DFB -> 0.35f
        DMIX -> 0.3f
        DRIVE -> 0.3f
        ANALOG -> 0.5f
        else -> 0f
    }

    private val notes = arrayOf("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")

    /** Note la plus proche et écart en centièmes de demi-ton ; fréquence en Hz sous 20 Hz. */
    fun texteNote(midi: Float): String {
        val hz = hertz(midi)
        if (hz < 20f) return "${(hz * 10).roundToInt() / 10f} Hz"
        val n = midi.roundToInt()
        val ecart = ((midi - n) * 100).roundToInt()
        val nom = notes[n.mod(12)] + (Math.floorDiv(n, 12) - 1)
        return if (ecart == 0) nom else nom + (if (ecart > 0) " +" else " −") + abs(ecart)
    }

    fun texteLfo(x: Float): String {
        val hz = hertzLfo(x)
        return if (hz < 10f) "${(hz * 100).roundToInt() / 100f} Hz" else "${hz.roundToInt()} Hz"
    }

    fun texteTemps(x: Float) = "${(secondes(x) * 1000).roundToInt()} ms"

    fun texteDemiTons(pitch: Float): String {
        val dt = (octaves(pitch) * 120).roundToInt() / 10f
        return if (dt == 0f) "0" else (if (dt > 0) "+" else "−") + abs(dt)
    }

}
