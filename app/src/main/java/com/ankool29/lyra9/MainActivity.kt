package com.ankool29.lyra9

import android.os.Bundle
import android.view.MotionEvent
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import com.ankool29.lyra9.ui.Instrument

class MainActivity : ComponentActivity() {
    private lateinit var etat: Etat
    private lateinit var presets: Presets
    private lateinit var rec: Enregistreur

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        WindowCompat.setDecorFitsSystemWindows(window, false)
        // Plein écran : les barres du système reviennent en glissant depuis un bord
        WindowCompat.getInsetsController(window, window.decorView).apply {
            systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            hide(WindowInsetsCompat.Type.systemBars())
        }
        window.attributes = window.attributes.apply { layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES }
        etat = Etat(getSharedPreferences("reglages", MODE_PRIVATE), Moteur::param)
        etat.toutEnvoyer()
        presets = Presets(filesDir, etat, getSharedPreferences("reglages", MODE_PRIVATE))
        rec = Enregistreur(applicationContext)
        rec.recuperer()
        setContent {
            Instrument(etat, presets, rec.vue, toucher = Moteur::capteur, couper = Moteur::couper, niveaux = Moteur::niveaux)
        }
    }

    override fun onStart() {
        super.onStart()
        Moteur.demarrer()
    }

    /** Les doigts sont transmis sans attendre l'image suivante. */
    override fun dispatchTouchEvent(ev: MotionEvent): Boolean {
        if (ev.actionMasked == MotionEvent.ACTION_DOWN || ev.actionMasked == MotionEvent.ACTION_POINTER_DOWN) {
            window.decorView.requestUnbufferedDispatch(ev)
        }
        return super.dispatchTouchEvent(ev)
    }

    override fun onStop() {
        etat.enregistrer()
        rec.arreter()
        for (v in 0 until 8) Moteur.capteur(v, 0f)
        Moteur.arreter()
        super.onStop()
    }
}
