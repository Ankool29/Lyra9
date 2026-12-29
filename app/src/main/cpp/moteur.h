// Moteur de Lyra9 : 8 voix triangle → carré, enveloppes liées à la hauteur et au timbre.
// Le fil d'interface écrit des valeurs atomiques ; le fil audio les lit, sans verrou ni allocation.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

#include "effets.h"

namespace lyra {

constexpr int VOIX = 8;
constexpr int SURECH = 4;    // suréchantillonnage (la FM de l'étape 2 en aura besoin)
constexpr int TAPS = 64;

// Numéros de réglages, identiques dans modele/Reglages.kt
enum Param { TUNE = 0, SHARP = 8, FAST = 12, PITCH = 16, HOLD = 18, VOLUME = 20,
             MOD = 21, SOURCE = 25, STRUCTURE = 29, VIBRATO = 30, TOTAL_FB = 31,
             FREQ_A = 32, FREQ_B = 33, ET = 34, LINK = 35,  // Hz ; ET : 1 = AND, 0 = OR
             TIME = 36, DMOD = 38, SELF = 40, TRIANGLE = 41, DFB = 42, DMIX = 43,  // TIME en secondes
             DRIVE = 44, XMIX = 45,
             ANALOG = 46, NB = 47 };  // ANALOG : dose des imperfections, 0 = aucune
// SOURCE : 0 = arrêt, 0,5 = FM (une autre paire), 1 = LFO, remplacé par la sortie si TOTAL FB est levé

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
    /** Enregistrement : le fil audio remplit une file, l'interface la vide régulièrement. */
    void enregistrer(bool oui) {
        if (oui) lu.store(ecrit.load());
        debordement.store(false);
        enregistre.store(oui);
    }
    bool aDeborde() const { return debordement.load(); }
    int lireEnregistrement(float* t, int n) {
        const uint32_t l = lu.load(std::memory_order_relaxed), e = ecrit.load(std::memory_order_acquire);
        const int k = (int)std::min<uint32_t>(e - l, (uint32_t)n);
        for (int i = 0; i < k; ++i) t[i] = file[(l + i) & (FILE_REC - 1)];
        lu.store(l + k, std::memory_order_release);
        return k;
    }

    float niveauLfo() const { return vueLfo.load(std::memory_order_relaxed); }
    float niveauVoix(int v) const { return niveau[v].load(std::memory_order_relaxed); }

    void rendre(float* out, int n, float fs) {
        if (fs != fsActuel) preparer(fs);
        if (coupure.exchange(false)) resteCoupure = (int)(0.15f * fs);

        const bool rec = enregistre.load();
        uint32_t e = ecrit.load(std::memory_order_relaxed);
        float force[VOIX];
        for (int v = 0; v < VOIX; ++v) {
            const float p = pic[v].exchange(0.f);
            force[v] = std::max(contact[v].load(), p);
        }
        for (int i = 0; i < n; ++i) {
            const bool coupe = resteCoupure > 0;
            if (coupe && --resteCoupure == 0)
                for (Ligne& d : lignes) d.vider();
            gainCoupe += (coupe ? coefCoupe : lissage) * ((coupe ? 0.f : 1.f) - gainCoupe);
            lfo.avancer(lire(FREQ_A), lire(FREQ_B), lire(ET) > 0.5f, lire(LINK) > 0.5f, fs);
            volume += lissage * (lire(VOLUME) - volume);
            // ANALOG : souffle, fuites, diaphonie, dérive. COUPER fait taire le fond jusqu'au prochain jeu.
            const float a = lire(ANALOG);
            analog += lissage * (a * a - analog);
            if (coupe) sourdine = true;
            fond += lissage * ((sourdine ? 0.f : analog) - fond);
            float total = 0.f;
            for (int v = 0; v < VOIX; ++v) total += voix[v].env;
            charge += lissage * (total / VOIX - charge);
            for (int v = 0; v < VOIX; ++v) reglerVoix(v, force[v], coupe);
            for (int p = 0; p < VOIX / 2; ++p) reglerPaire(p);
            for (int k = 0; k < SURECH; ++k) {
                // Modulation de chaque paire, à partir de l'échantillon précédent des autres
                float deltaInc[VOIX / 2];
                for (int p = 0; p < VOIX / 2; ++p) {
                    const Paire& q = paires[p];
                    deltaInc[p] = q.boucle * paires[p ^ 1].filtre + q.grande * paires[(p + 3) & 3].filtre + q.retour * sortie + q.lfo * lfo.voix;
                }
                // Diaphonie : l'alimentation commune laisse passer un peu de tout dans tout
                const float fuite = analog * 14.f / (fsActuel * SURECH) * melange;
                float s = 0.f;
                for (int p = 0; p < VOIX / 2; ++p) {
                    const float deux = echantillon(2 * p, deltaInc[p] + fuite) + echantillon(2 * p + 1, deltaInc[p] + fuite);
                    // Liaison sans composante continue : deux voix ne peuvent pas se bloquer l'une l'autre
                    Paire& q = paires[p];
                    q.brut += coefMod * (deux / 0.48f - q.brut);
                    q.continu += coefLiaison * (q.brut - q.continu);
                    q.filtre = q.brut - q.continu;
                    s += deux;
                }
                melange = s / 0.48f;
                ligne[pos] = ligne[pos + TAPS] = s;
                pos = (pos + 1) % TAPS;
            }
            float y = 0.f;
            for (int k = 0; k < TAPS; ++k) y += fir[k] * ligne[pos + k];
            // Aigus adoucis et continu supprimé, comme sur l'original
            doux += coefDoux * (y - doux);
            const float h = doux - continu;
            continu += coefContinu * h;
            const float z = distordre(retarder(h * 1.4f + souffler(fs), fs) * gainCoupe, fs);
            sortie = sature(z);  // TOTAL FB : pris avant VOLUME, pour que VOLUME ne change pas le timbre
            const float s = sature(z * volume);
            out[2 * i] = out[2 * i + 1] = s;
            if (rec) {
                if (e - lu.load(std::memory_order_acquire) < FILE_REC) file[e++ & (FILE_REC - 1)] = s;
                else debordement.store(true);
            }
        }
        for (int v = 0; v < VOIX; ++v) niveau[v].store(voix[v].env, std::memory_order_relaxed);
        ecrit.store(e, std::memory_order_release);
        vueLfo.store(lfo.voix, std::memory_order_relaxed);
    }

private:
    struct Voix {
        float phase = 0.f, env = 0.f, hz = 0.f, sharp = 0.f;
        float inc = 0.f, gain = 1.f, norme = 1.f, amp = 0.f, dAmp = 0.f;
        float derive = 0.f, cibleDerive = 0.f;
        int tirage = 0;
        float phaseVib = 0.f;
        float monte = 0.5f, pMonte = 2.f, pDescend = 2.f;  // triangle un peu penché
    };
    // Une paire de voix, comme source et comme cible de modulation
    struct Paire {
        float brut = 0.f, continu = 0.f;
        float filtre = 0.f;                             // son de la paire, environ -1..1
        float boucle = 0.f, grande = 0.f, retour = 0.f, lfo = 0.f;  // profondeurs, en pas de phase
    };

    float lire(int i) const { return params[i].load(std::memory_order_relaxed); }

    float hasard() {  // -1..1
        graine = graine * 1664525u + 1013904223u;
        return (float)(int32_t)graine / 2147483648.f;
    }

    static float coef(float secondes, float fs) { return 1.f - std::exp(-1.f / (secondes * fs)); }

    float retarder(float sec, float fs) {
        for (int k = 0; k < 2; ++k) {
            const float t = std::max(lire(TIME + k), 0.002f);
            if (temps[k] <= 0.f) temps[k] = t;
            temps[k] += 0.25f * lissage * (t - temps[k]);
            const float m = lire(DMOD + k);
            const float source = lire(SELF) > 0.5f ? 1.5f * sature(5.f * lignes[k].sortie) : lire(TRIANGLE) > 0.5f ? lfo.triangle : lfo.carre;
            modDelay[k] += lissage * (2.f * m * m - modDelay[k]);
            const float brut = lignes[k].lire(temps[k] * std::exp2(-modDelay[k] * std::clamp(source, -1.5f, 1.5f)), fs);
            lignes[k].sortie = lignes[k].filtrer(brut, fs);
        }
        retourDelay += lissage * (1.95f * lire(DFB) - retourDelay);
        mixDelay += lissage * (lire(DMIX) - mixDelay);
        // Chaque ligne nourrit l'autre. Un souffle infime permet à la boucle de démarrer seule.
        for (int k = 0; k < 2; ++k)
        {
            const float x = sec + retourDelay * lignes[1 - k].sortie;
            // Mémoire lo-fi : du grain qui suit le son, et plus de souffle quand le temps s'allonge
            const float grain = fond * std::sqrt(temps[k] / 0.1f) * (0.0025f + 0.03f * std::fabs(x));
            lignes[k].ecrire(gainCoupe * sature(x + (1e-4f + grain) * hasard()));
        }
        return sec * (1.f - mixDelay) + 0.7f * (lignes[0].sortie + lignes[1].sortie) * mixDelay;
    }

    float souffler(float fs) {
        souffle += (1.f - std::exp(-2.f * (float)M_PI * 3500.f / fs)) * (hasard() - souffle);
        return fond * 0.006f * souffle;
    }

    float distordre(float x, float fs) {
        drive += lissage * (lire(DRIVE) - drive);
        mixDisto += lissage * (lire(XMIX) - mixDisto);
        const float y = disto.traiter(x, drive, fs);
        return x + mixDisto * (y - x);
    }

    void preparer(float fs) {
        fsActuel = fs;
        lissage = coef(0.015f, fs);
        coefDoux = 1.f - std::exp(-2.f * (float)M_PI * 11000.f / fs);
        coefContinu = 1.f - std::exp(-2.f * (float)M_PI * 12.f / fs);
        coefFast = coef(0.18f, fs);
        coefHold = coef(0.25f, fs);
        coefCoupe = coef(0.02f, fs);
        coefLiaison = 1.f - std::exp(-2.f * (float)M_PI * 8.f / (fs * SURECH));
        coefMod = 1.f - std::exp(-2.f * (float)M_PI * 7000.f / (fs * SURECH));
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

    /**
     * Structure 0 : deux boucles séparées (1-2 <> 3-4 et 5-6 <> 7-8).
     * Structure 1 : une boucle des huit voix (3-4 > 5-6 et 7-8 > 1-2 remplacent la source de 5-6 et 1-2).
     */
    void reglerPaire(int p) {
        Paire& q = paires[p];
        const float m = lire(MOD + p), source = lire(SOURCE + p);
        // FM linéaire en Hz : les voix graves y sont les plus sensibles
        const float prof = 4000.f * m * m * m / (fsActuel * SURECH);
        const bool fm = source > 0.25f && source < 0.75f;
        const bool grande = lire(STRUCTURE) > 0.5f && (p & 1) == 0;
        q.boucle += lissage * ((fm && !grande ? prof : 0.f) - q.boucle);
        q.grande += lissage * ((fm && grande ? prof : 0.f) - q.grande);
        q.lfo += lissage * ((source >= 0.75f && lire(TOTAL_FB) <= 0.5f ? prof : 0.f) - q.lfo);
        q.retour += lissage * ((source >= 0.75f && lire(TOTAL_FB) > 0.5f ? prof : 0.f) - q.retour);
    }

    void reglerVoix(int v, float force, bool coupe) {
        Voix& x = voix[v];
        const bool rapide = lire(FAST + v / 2) > 0.5f;
        // HOLD : plancher de l'enveloppe. Les voix en FAST demandent un HOLD plus haut.
        const float h = lire(HOLD + v / 4);
        const float seuil = rapide ? 0.55f : 0.03f;
        const float plancher = h <= seuil ? 0.f : std::pow((h - seuil) / (1.f - seuil), 0.7f);
        // FAST rend aussi les capteurs moins sensibles
        if (rapide) force *= 0.5f + 0.5f * force;
        const float cible = coupe ? 0.f : std::max(force, plancher);
        if (cible > 0.f) sourdine = false;
        float c;
        if (coupe) c = coefCoupe;
        else if (cible > x.env) c = force >= plancher ? coefAttaque[std::clamp((int)(force * 63.f), 0, 63)] : coefHold;
        else c = rapide ? coefFast : coefLent[v];
        x.env += c * (cible - x.env);
        if (x.env < 1e-5f) x.env = 0.f;

        // Dérive lente, quelques centièmes de demi-ton
        if (--x.tirage <= 0) {
            x.tirage = (int)(fsActuel * (0.6f + 0.4f * hasard()));
            x.cibleDerive = (0.0008f + 0.007f * analog) * hasard();
        }
        x.derive += 0.00002f * (x.cibleDerive - x.derive);

        const float hz = lire(TUNE + v) * lire(PITCH + v / 4);
        if (x.hz <= 0.f) x.hz = hz;
        x.hz += lissage * (hz - x.hz);
        x.sharp += lissage * (lire(SHARP + v / 2) - x.sharp);
        // L'enveloppe agit un peu sur la hauteur et sur le timbre
        // VIBRATO : un oscillateur par voix, chacun à sa vitesse
        if (v == 0) vibrato += lissage * 0.1f * ((lire(VIBRATO) > 0.5f ? 0.009f : 0.f) - vibrato);
        static constexpr float vitesses[VOIX] = {3.1f, 4.3f, 2.7f, 5.1f, 3.7f, 4.7f, 2.3f, 5.6f};
        x.phaseVib += vitesses[v] / fsActuel;
        if (x.phaseVib >= 1.f) x.phaseVib -= 1.f;
        const float vib = vibrato > 1e-6f ? vibrato * std::sin(2.f * (float)M_PI * x.phaseVib) : 0.f;
        const float f = x.hz * (1.f + x.derive + vib - 0.006f * analog * charge + 0.012f * (x.env - 1.f));
        x.inc = std::clamp(f / (fsActuel * SURECH), 0.f, 0.1f);
        const float brillance = x.sharp * x.sharp * (0.35f + 0.65f * x.env);
        x.gain = 0.9f + 40.f * brillance;
        x.norme = 1.f / (1.f + 0.75f * x.sharp);
        // Chaque voix a son caractère : niveau et symétrie. Une voix muette fuit un peu, surtout dans l'aigu.
        static constexpr float ecartNiveau[VOIX] = {0.9f, -0.6f, 0.4f, -1.f, 0.7f, -0.3f, 1.f, -0.8f};
        static constexpr float ecartForme[VOIX] = {-0.5f, 0.8f, 1.f, -0.7f, 0.4f, -1.f, 0.6f, -0.4f};
        x.monte = 0.5f + 0.09f * analog * ecartForme[v];
        x.pMonte = 1.f / x.monte;
        x.pDescend = 1.f / (1.f - x.monte);
        const float fuite = 0.005f * fond * (1.f + 2.f * charge) * std::clamp(std::sqrt(x.hz / 300.f), 0.5f, 2.5f);
        const float amp = 0.24f * (x.env * x.env * (1.f + 0.3f * analog * ecartNiveau[v]) + fuite);
        x.dAmp = (amp - x.amp) / SURECH;
    }

    float echantillon(int v, float delta) {
        Voix& x = voix[v];
        // Comme un oscillateur analogique : la fréquence peut presque s'arrêter, jamais s'inverser
        const float inc = std::clamp(x.inc + delta, 0.04f * x.inc, 0.1f);
        x.phase += inc;
        if (x.phase >= 1.f) x.phase -= 1.f;
        x.amp += x.dAmp;
        if (x.amp < 1e-9f) return 0.f;
        const float tri = 1.f - 2.f * (x.phase < x.monte ? x.phase * x.pMonte : (1.f - x.phase) * x.pDescend);
        // Le flanc du carré dure toujours quelques échantillons : pas de repliement
        const float g = std::max(0.9f, std::min(x.gain, 0.125f / (inc + 1e-6f)));
        return sature(g * tri) / sature(g) * x.norme * x.amp;
    }

    std::atomic<float> params[NB], contact[VOIX], pic[VOIX], niveau[VOIX];
    std::atomic<bool> coupure{false};
    static constexpr uint32_t FILE_REC = 1u << 18;  // plus de 5 s de marge
    float file[FILE_REC] = {};
    std::atomic<uint32_t> ecrit{0}, lu{0};
    std::atomic<bool> enregistre{false}, debordement{false};
    Voix voix[VOIX];
    HyperLfo lfo;
    float analog = 0.f, fond = 0.f, charge = 0.f, melange = 0.f, souffle = 0.f;
    bool sourdine = false;
    Ligne lignes[2];
    Distorsion disto;
    float temps[2] = {}, modDelay[2] = {}, retourDelay = 0.f, mixDelay = 0.f, drive = 0.f, mixDisto = 0.f, gainCoupe = 1.f;
    std::atomic<float> vueLfo{0.f};
    Paire paires[VOIX / 2];
    float coefMod = 0.f, coefLiaison = 0.f, vibrato = 0.f, sortie = 0.f;
    float fsActuel = 0.f, lissage = 0.f, coefDoux = 0.f, coefContinu = 0.f;
    float coefFast = 0.f, coefHold = 0.f, coefCoupe = 0.f, coefLent[VOIX] = {}, coefAttaque[64] = {};
    float fir[TAPS] = {}, ligne[2 * TAPS] = {};
    float doux = 0.f, continu = 0.f, volume = 0.f;
    int pos = 0, resteCoupure = 0;
    uint32_t graine = 12345u;
};

}  // namespace lyra
