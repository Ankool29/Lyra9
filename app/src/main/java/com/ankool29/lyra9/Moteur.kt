package com.ankool29.lyra9

/** Pont vers le moteur audio C++ (Oboe). */
object Moteur {
    init { System.loadLibrary("lyra9") }

    external fun demarrer(): Boolean
    external fun arreter()
    external fun param(numero: Int, valeur: Float)
    external fun capteur(voix: Int, force: Float)
    external fun couper()
    external fun frequence(): Int
    external fun enregistrer(oui: Boolean)
    external fun aDeborde(): Boolean
    external fun lireEnregistrement(cible: FloatArray): Int
    external fun niveaux(cible: FloatArray)
}
