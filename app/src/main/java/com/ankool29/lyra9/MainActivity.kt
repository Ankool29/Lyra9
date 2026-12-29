package com.ankool29.lyra9

import android.os.Bundle
import android.view.MotionEvent
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.core.view.WindowCompat
import com.ankool29.lyra9.ui.Instrument

class MainActivity : ComponentActivity() {
    private lateinit var etat: Etat

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        WindowCompat.setDecorFitsSystemWindows(window, false)
        etat = Etat(getSharedPreferences("reglages", MODE_PRIVATE), Moteur::param)
        etat.toutEnvoyer()
        setContent {
            Instrument(etat, toucher = Moteur::capteur, couper = Moteur::couper, niveaux = Moteur::niveaux)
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
        for (v in 0 until 8) Moteur.capteur(v, 0f)
        Moteur.arreter()
        super.onStop()
    }
}
