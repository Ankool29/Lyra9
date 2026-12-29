package com.ankool29.lyra9

import android.content.SharedPreferences
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.ankool29.lyra9.modele.Reglages
import java.io.File

class Preset(val nom: String, val valeurs: FloatArray)

/** Presets d'usine et de l'utilisateur. Un fichier texte, une ligne par preset : nom, tabulation, valeurs. */
class Presets(dossier: File, private val etat: Etat, private val memoire: SharedPreferences?) {
    private val fichier = File(dossier, "presets.txt")
    val miens = mutableStateListOf<Preset>()
    var nom by mutableStateOf(memoire?.getString("preset", null) ?: usine[0].nom)
        private set

    init {
        try {
            if (fichier.exists()) miens += fichier.readLines().mapNotNull(::lire)
        } catch (e: Exception) {
            // Illisible : on le met de côté au lieu de l'écraser
            fichier.renameTo(File(dossier, "presets-illisible.txt"))
        }
    }

    val tous get() = usine + miens
    val courant get() = tous.firstOrNull { it.nom == nom }
    val modifie get() = courant?.let { !etat.pareilQue(it.valeurs) } ?: true

    fun charger(p: Preset) {
        etat.appliquer(p.valeurs)
        choisirNom(p.nom)
    }

    fun voisin(pas: Int) {
        val l = tous
        val i = l.indexOfFirst { it.nom == nom }
        charger(l[if (i < 0) 0 else (i + pas).mod(l.size)])
    }

    fun nettoyer(n: String) = n.replace(Regex("[\\t\\r\\n]"), " ").trim().take(24)
    fun estUsine(n: String) = usine.any { it.nom == nettoyer(n) }
    fun existe(n: String) = miens.any { it.nom == nettoyer(n) }

    fun nomPropose(): String {
        if (miens.any { it.nom == nom }) return nom
        return generateSequence(1) { it + 1 }.map { "Mon preset $it" }.first { !existe(it) }
    }

    /** Vrai si le preset est bien écrit sur le téléphone. */
    fun enregistrer(n: String): Boolean {
        val propre = nettoyer(n)
        if (propre.isEmpty() || estUsine(propre)) return false
        val p = Preset(propre, etat.copie())
        val i = miens.indexOfFirst { it.nom == propre }
        val avant = miens.toList()
        if (i >= 0) miens[i] = p else miens += p
        if (!ecrire()) {
            miens.clear()
            miens += avant
            return false
        }
        choisirNom(propre)
        return true
    }

    fun supprimer(p: Preset) {
        miens.remove(p)
        ecrire()
    }

    private fun choisirNom(n: String) {
        nom = n
        memoire?.edit()?.putString("preset", n)?.apply()
    }

    private fun ecrire(): Boolean = try {
        val tmp = File(fichier.path + ".tmp")
        tmp.outputStream().use { s ->
            s.write(miens.joinToString("\n") { it.nom + "\t" + it.valeurs.joinToString(" ") }.toByteArray())
            s.fd.sync()
        }
        tmp.renameTo(fichier)
    } catch (e: Exception) {
        false
    }

    private fun lire(ligne: String): Preset? {
        val (n, v) = ligne.split("\t").takeIf { it.size == 2 } ?: return null
        val x = v.split(" ").map { it.toFloatOrNull() }
        // Un réglage ajouté dans une version plus récente prend sa valeur de départ
        return Preset(n, FloatArray(Reglages.NB) { i -> x.getOrNull(i)?.takeIf { it in 0f..1f } ?: Reglages.defaut(i) })
    }

    companion object {
        private val noms = mapOf(
            "TUNE" to Reglages.TUNE, "SHARP" to Reglages.SHARP, "FAST" to Reglages.FAST, "PITCH" to Reglages.PITCH, "HOLD" to Reglages.HOLD,
            "MOD" to Reglages.MOD, "SOURCE" to Reglages.SOURCE, "STRUCTURE" to Reglages.STRUCTURE, "VIBRATO" to Reglages.VIBRATO,
            "TOTALFB" to Reglages.TOTAL_FB, "FREQA" to Reglages.FREQ_A, "FREQB" to Reglages.FREQ_B, "ET" to Reglages.ET, "LINK" to Reglages.LINK,
            "TIME" to Reglages.TIME, "DMOD" to Reglages.DMOD, "SELF" to Reglages.SELF, "TRIANGLE" to Reglages.TRIANGLE, "DFB" to Reglages.DFB,
            "DMIX" to Reglages.DMIX, "DRIVE" to Reglages.DRIVE, "XMIX" to Reglages.XMIX, "ANALOG" to Reglages.ANALOG,
        )

        /** Exemple : « TUNE=38,45 HOLD=.7 ». Plusieurs valeurs : réglages qui se suivent. TUNE en notes MIDI. */
        private fun usine(nom: String, texte: String): Preset {
            val v = FloatArray(Reglages.NB) { Reglages.defaut(it) }
            for (mot in texte.split(" ").filter { it.isNotEmpty() }) {
                val (cle, liste) = mot.split("=")
                val base = noms.getValue(cle)
                liste.split(",").forEachIndexed { k, x -> v[base + k] = if (cle == "TUNE") Reglages.tune(k, x.toFloat()) else x.toFloat() }
            }
            return Preset(nom, v)
        }

        val usine = listOf(
            usine("Départ", ""),
            usine("Orgue de brume", "TUNE=38,45,50,57,62,65,69,76 SHARP=.1,.15,.2,.1 HOLD=.75,.6 VIBRATO=1 TIME=.62,.74 DFB=.42 DMIX=.5 DMOD=.15,.12"),
            usine("Cloches de verre", "TUNE=57,64,71,74.3,78,81.4,86,93 SHARP=0,0,0,0 SOURCE=.5,.5,.5,.5 MOD=.42,.45,.48,.5 STRUCTURE=1 TIME=.6,.72 DFB=.44 DMIX=.45"),
            usine("Moteur diesel", "TUNE=26,26.2,33,38,40,45,50,57 SHARP=.8,.6,.5,.4 HOLD=.85,.3 SOURCE=1,.5,0,0 MOD=.2,.25,.3,.3 FREQA=.6 FREQB=.66 ET=1 DMIX=.25 TIME=.3,.42 DRIVE=.45 XMIX=.45"),
            usine("Essaim", "TUNE=57,57.3,57.6,58,69,69.2,69.5,70 SHARP=.5,.4,.5,.4 HOLD=.6,.55 VIBRATO=1 SOURCE=1,.5,1,.5 MOD=.18,.2,.2,.22 FREQA=.52 FREQB=.57 LINK=1 TIME=.25,.31 DMOD=.3,.35 DFB=.4 DMIX=.45"),
            usine("Delay qui chante", "TUNE=38,45,52,57,64,69,71,76 SHARP=.2,.2,.1,.1 FAST=1,1,1,1 TIME=.36,.5 DMOD=.35,.3 SELF=1 DFB=.58 DMIX=.6"),
            usine("Radio perdue", "TUNE=45,52,57,59,64,71,76,83 SHARP=.3,.3,.4,.3 HOLD=.5,.65 SOURCE=1,1,1,1 TOTALFB=1 MOD=.3,.33,.4,.42 TIME=.45,.68 DMOD=.3,.4 TRIANGLE=0 FREQA=.4 FREQB=.5 ET=1 DFB=.46 DMIX=.5 DRIVE=.35 XMIX=.3 ANALOG=.75"),
            usine("Tempête", "TUNE=29,36,41,43,48,55,60,67 SHARP=.7,.6,.5,.6 HOLD=.8,.7 SOURCE=.5,1,.5,1 TOTALFB=1 STRUCTURE=1 MOD=.6,.55,.6,.65 FREQA=.3 FREQB=.42 TIME=.7,.85 DMOD=.5,.45 DFB=.52 DMIX=.55 DRIVE=.55 XMIX=.6 ANALOG=.8"),
        )
    }
}
