// Moteur de Lyra9 : 8 voix triangle → carré, enveloppes liées à la hauteur et au timbre.
// Le fil d'interface écrit des valeurs atomiques ; le fil audio les lit, sans verrou ni allocation.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace lyra {

constexpr int VOIX = 8;
constexpr int SURECH = 4;    // suréchantillonnage (la FM de l'étape 2 en aura besoin)
constexpr int TAPS = 64;

// Numéros de réglages, identiques dans modele/Reglages.kt
enum Param { TUNE = 0, SHARP = 8, FAST = 12, PITCH = 16, HOLD = 18, VOLUME = 20, NB = 21 };

inline float sature(float x) {  // approximation de tanh
    x = std::clamp(x, -3.f, 3.f);
    const float x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}

class Moteur {
public:
    Moteur() {
        for (int i = 0; i < NB; ++i) params[i].store(0.f);
        for (int v = 0; v < VOIX; ++v) {
            params[TUNE + v].store(110.f);  // Hz
            contact[v].store(0.f);
            pic[v].store(0.f);
            niveau[v].store(0.f);
        }
        params[PITCH].store(1.f);  // facteur
        params[PITCH + 1].store(1.f);
        params[VOLUME].store(0.7f);
    }

    void param(int i, float x) {
        if (i >= 0 && i < NB && std::isfinite(x)) params[i].store(x, std::memory_order_relaxed);
    }
    /** Capteur : 0 = relâché, sinon force du contact jusqu'à 1. */
    void capteur(int v, float force) {
        if (v < 0 || v >= VOIX || !std::isfinite(force)) return;
        contact[v].store(force);
        // Un appui plus court qu'un bloc audio ne doit pas être perdu
        if (force > 0.f) pic[v].store(force);
    }
    void couper() { coupure.store(true); }
    float niveauVoix(int v) const { return niveau[v].load(std::memory_order_relaxed); }

    void rendre(float* out, int n, float fs) {
        if (fs != fsActuel) preparer(fs);
        if (coupure.exchange(false)) resteCoupure = (int)(0.15f * fs);

        float force[VOIX];
        for (int v = 0; v < VOIX; ++v) {
            const float p = pic[v].exchange(0.f);
            force[v] = std::max(contact[v].load(), p);
        }
        for (int i = 0; i < n; ++i) {
            const bool coupe = resteCoupure > 0;
            if (coupe) --resteCoupure;
            volume += lissage * (lire(VOLUME) - volume);
            for (int v = 0; v < VOIX; ++v) reglerVoix(v, force[v], coupe);
            for (int k = 0; k < SURECH; ++k) {
                float s = 0.f;
                for (int v = 0; v < VOIX; ++v) s += echantillon(v);
                ligne[pos] = ligne[pos + TAPS] = s;
                pos = (pos + 1) % TAPS;
            }
            float y = 0.f;
            for (int k = 0; k < TAPS; ++k) y += fir[k] * ligne[pos + k];
            // Aigus adoucis et continu supprimé, comme sur l'original
            doux += coefDoux * (y - doux);
            const float h = doux - continu;
            continu += coefContinu * h;
            const float s = sature(h * volume * 1.4f);
            out[2 * i] = out[2 * i + 1] = s;
        }
        for (int v = 0; v < VOIX; ++v) niveau[v].store(voix[v].env, std::memory_order_relaxed);
    }

private:
    struct Voix {
        float phase = 0.f, env = 0.f, hz = 0.f, sharp = 0.f;
        float inc = 0.f, gain = 1.f, norme = 1.f, amp = 0.f, dAmp = 0.f;
        float derive = 0.f, cibleDerive = 0.f;
        int tirage = 0;
    };

    float lire(int i) const { return params[i].load(std::memory_order_relaxed); }

    float hasard() {  // -1..1
        graine = graine * 1664525u + 1013904223u;
        return (float)(int32_t)graine / 2147483648.f;
    }

    static float coef(float secondes, float fs) { return 1.f - std::exp(-1.f / (secondes * fs)); }

    void preparer(float fs) {
        fsActuel = fs;
        lissage = coef(0.015f, fs);
        coefDoux = 1.f - std::exp(-2.f * (float)M_PI * 11000.f / fs);
        coefContinu = 1.f - std::exp(-2.f * (float)M_PI * 12.f / fs);
        coefFast = coef(0.18f, fs);
        coefHold = coef(0.25f, fs);
        coefCoupe = coef(0.02f, fs);
        for (int v = 0; v < VOIX; ++v)  // environ 20 s de relâchement, un peu différent par voix
            coefLent[v] = coef(9.f * (1.f + 0.07f * std::sin(2.3f * (float)v + 0.5f)), fs);
        for (int k = 0; k < 64; ++k) coefAttaque[k] = coef(0.008f + 1.1f * std::pow(1.f - (float)k / 63.f, 2.2f), fs);
        // Filtre de décimation : sinus cardinal fenêtré (Blackman)
        const float fc = std::min(19000.f, 0.42f * fs) / (fs * SURECH);
        float somme = 0.f;
        for (int k = 0; k < TAPS; ++k) {
            const float x = (float)k - 0.5f * (TAPS - 1);
            const float w = 0.42f - 0.5f * std::cos(2.f * (float)M_PI * k / (TAPS - 1)) +
                            0.08f * std::cos(4.f * (float)M_PI * k / (TAPS - 1));
            fir[k] = std::sin(2.f * (float)M_PI * fc * x) / ((float)M_PI * x) * w;
            somme += fir[k];
        }
        for (float& c : fir) c /= somme;
    }

    void reglerVoix(int v, float force, bool coupe) {
        Voix& x = voix[v];
        const bool rapide = lire(FAST + v / 2) > 0.5f;
        // HOLD : plancher de l'enveloppe. Les voix en FAST demandent un HOLD plus haut.
        const float h = lire(HOLD + v / 4);
        const float seuil = rapide ? 0.55f : 0.03f;
        const float plancher = h <= seuil ? 0.f : std::pow((h - seuil) / (1.f - seuil), 0.7f);
        const float cible = coupe ? 0.f : std::max(force, plancher);
        float c;
        if (coupe) c = coefCoupe;
        else if (cible > x.env) c = force >= plancher ? coefAttaque[std::clamp((int)(force * 63.f), 0, 63)] : coefHold;
        else c = rapide ? coefFast : coefLent[v];
        x.env += c * (cible - x.env);
        if (x.env < 1e-5f) x.env = 0.f;

        // Dérive lente, quelques centièmes de demi-ton
        if (--x.tirage <= 0) {
            x.tirage = (int)(fsActuel * (0.6f + 0.4f * hasard()));
            x.cibleDerive = 0.0012f * hasard();
        }
        x.derive += 0.00002f * (x.cibleDerive - x.derive);

        const float hz = lire(TUNE + v) * lire(PITCH + v / 4);
        if (x.hz <= 0.f) x.hz = hz;
        x.hz += lissage * (hz - x.hz);
        x.sharp += lissage * (lire(SHARP + v / 2) - x.sharp);
        // L'enveloppe agit un peu sur la hauteur et sur le timbre
        const float f = x.hz * (1.f + x.derive + 0.012f * (x.env - 1.f));
        x.inc = std::clamp(f / (fsActuel * SURECH), 0.f, 0.1f);
        const float brillance = x.sharp * x.sharp * (0.35f + 0.65f * x.env);
        // Le flanc du carré dure toujours quelques échantillons : pas de repliement
        x.gain = std::max(0.9f, std::min(0.9f + 40.f * brillance, 0.125f / (x.inc + 1e-6f)));
        x.norme = 1.f / (sature(x.gain) * (1.f + 0.75f * x.sharp));
        const float amp = 0.24f * x.env * x.env;
        x.dAmp = (amp - x.amp) / SURECH;
    }

    float echantillon(int v) {
        Voix& x = voix[v];
        x.phase += x.inc;
        if (x.phase >= 1.f) x.phase -= 1.f;
        x.amp += x.dAmp;
        if (x.amp < 1e-9f) return 0.f;
        const float tri = 4.f * std::fabs(x.phase - 0.5f) - 1.f;
        return sature(x.gain * tri) * x.norme * x.amp;
    }

    std::atomic<float> params[NB], contact[VOIX], pic[VOIX], niveau[VOIX];
    std::atomic<bool> coupure{false};
    Voix voix[VOIX];
    float fsActuel = 0.f, lissage = 0.f, coefDoux = 0.f, coefContinu = 0.f;
    float coefFast = 0.f, coefHold = 0.f, coefCoupe = 0.f, coefLent[VOIX] = {}, coefAttaque[64] = {};
    float fir[TAPS] = {}, ligne[2 * TAPS] = {};
    float doux = 0.f, continu = 0.f, volume = 0.f;
    int pos = 0, resteCoupure = 0;
    uint32_t graine = 12345u;
};

}  // namespace lyra
