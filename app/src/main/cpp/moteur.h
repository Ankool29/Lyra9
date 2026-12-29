// Moteur de Lyra9 : 8 voix triangle → carré, enveloppes liées à la hauteur et au timbre, FM croisée, effets.
// Partagé par l'app Android et le plugin MPC (dossier mpc/).
// Le fil d'interface écrit des valeurs atomiques ; le fil audio les lit, sans verrou ni allocation.
//
// Les réglages lents (enveloppes, lissages, dérive) sont calculés tous les 16 échantillons, avec des rampes entre deux.
// Les oscillateurs et la FM tournent à 4 fois la fréquence audio, 4 voix à la fois (vecteurs GCC/Clang : NEON ou SSE).
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#if defined(__ARM_NEON)
#include <arm_neon.h>
#endif

#include "effets.h"

namespace lyra {

constexpr int VOIX = 8;
constexpr int SURECH = 4;  // suréchantillonnage, nécessaire à la FM
constexpr int TAPS = 64;
constexpr int BLOC = 16;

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

typedef float F4 __attribute__((vector_size(16)));
inline F4 quatre(float x) { return F4{x, x, x, x}; }
inline F4 mini(F4 a, F4 b) { return a < b ? a : b; }
inline F4 maxi(F4 a, F4 b) { return a > b ? a : b; }
inline F4 inverse(F4 x) {
#if defined(__ARM_NEON) && !defined(__aarch64__)
    // Pas de division vectorielle en ARM 32 bits : estimation et deux pas de Newton
    float32x4_t a, r;
    std::memcpy(&a, &x, 16);
    r = vrecpeq_f32(a);
    r = vmulq_f32(vrecpsq_f32(a, r), r);
    r = vmulq_f32(vrecpsq_f32(a, r), r);
    F4 y;
    std::memcpy(&y, &r, 16);
    return y;
#else
    return quatre(1.f) / x;
#endif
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

    /** Stéréo entrelacée (les deux canaux sont identiques). */
    void rendre(float* out, int n, float fs) {
        float mono[BLOC];
        const bool rec = enregistre.load();
        uint32_t e = ecrit.load(std::memory_order_relaxed);
        for (int i = 0; i < n;) {
            const int m = std::min(BLOC, n - i);
            rendreBloc(mono, m, fs, i == 0);
            for (int k = 0; k < m; ++k, ++i) {
                out[2 * i] = out[2 * i + 1] = mono[k];
                if (rec) {
                    if (e - lu.load(std::memory_order_acquire) < FILE_REC) file[e++ & (FILE_REC - 1)] = mono[k];
                    else debordement.store(true);
                }
            }
        }
        ecrit.store(e, std::memory_order_release);
        publier();
    }

    /** Mono, sans enregistrement : pour le plugin MPC. */
    void rendreMono(float* out, int n, float fs) {
        for (int i = 0; i < n; i += BLOC) rendreBloc(out + i, std::min(BLOC, n - i), fs, i == 0);
        publier();
    }

private:
    /** Lissage du premier ordre : coefficient par échantillon, et pour un bloc entier. */
    struct Coef {
        float un = 0.f, bloc = 0.f;
        void regler(float secondes, float fs) {
            un = 1.f - std::exp(-1.f / (secondes * fs));
            bloc = pour(BLOC, false);
        }
        float pour(int m, bool cache = true) const { return cache && m == BLOC ? bloc : 1.f - std::pow(1.f - un, (float)m); }
    };

    // Les voix sont rangées par rang dans la paire : [0] = voix 1, 3, 5, 7 et [1] = voix 2, 4, 6, 8.
    // Un vecteur porte donc une voix de chaque paire, et la modulation d'une paire s'applique telle quelle.
    struct Oscillateurs {
        F4 phase = {}, inc = {}, dInc = {}, amp = {}, dAmp = {}, gain = {}, dGain = {}, norme = {}, dNorme = {};
        F4 monte = {0.5f, 0.5f, 0.5f, 0.5f}, pMonte = {2.f, 2.f, 2.f, 2.f}, pDescend = {2.f, 2.f, 2.f, 2.f};
    };
    struct Voix {
        float env = 0.f, hz = 0.f, sharp = 0.f, derive = 0.f, cibleDerive = 0.f, phaseVib = 0.f;
        int tirage = 0;
    };

    float lire(int i) const { return params[i].load(std::memory_order_relaxed); }

    float hasard() {  // -1..1
        graine = graine * 1664525u + 1013904223u;
        return (float)(int32_t)graine * (1.f / 2147483648.f);
    }

    void publier() {
        for (int v = 0; v < VOIX; ++v) niveau[v].store(voix[v].env, std::memory_order_relaxed);
        vueLfo.store(lfo.voix, std::memory_order_relaxed);
    }

    void preparer(float fs) {
        fsActuel = fs;
        inverseFs = 1.f / fs;
        lissage.regler(0.015f, fs);
        lissageVib.regler(0.15f, fs);
        lissageTemps.regler(0.06f, fs);
        coefFast.regler(0.18f, fs);
        coefHold.regler(0.25f, fs);
        coefCoupe.regler(0.02f, fs);
        coefDerive.regler(50000.f / fs, fs);
        for (int v = 0; v < VOIX; ++v)  // environ 20 s de relâchement, un peu différent par voix
            coefLent[v].regler(9.f * (1.f + 0.07f * std::sin(2.3f * (float)v + 0.5f)), fs);
        for (int k = 0; k < 64; ++k) coefAttaque[k].regler(0.008f + 1.1f * std::pow(1.f - (float)k / 63.f, 2.2f), fs);
        auto passeBas = [&](float hz, float f) { return 1.f - std::exp(-2.f * (float)M_PI * hz / f); };
        coefDoux = passeBas(11000.f, fs);
        coefContinu = passeBas(12.f, fs);
        coefSouffle = passeBas(3500.f, fs);
        coefLiaison = passeBas(8.f, fs * SURECH);
        coefMod = passeBas(7000.f, fs * SURECH);
        lfo.preparer(fs);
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

    /** Au plus BLOC échantillons. [premier] : les appuis très courts ne comptent qu'une fois par rendu. */
    void rendreBloc(float* out, int m, float fs, bool premier) {
        if (fs != fsActuel) preparer(fs);
        if (coupure.exchange(false)) resteCoupure = (int)(0.15f * fs);
        if (premier)
            for (int v = 0; v < VOIX; ++v) force[v] = std::max(contact[v].load(), pic[v].exchange(0.f));

        const float k = lissage.pour(m), inverseM = 1.f / (float)m;
        const bool coupe = resteCoupure > 0;
        if (coupe && (resteCoupure -= m) <= 0)
            for (Ligne& d : lignes) d.vider();
        gainCoupe.vers(coupe ? 0.f : 1.f, coupe ? coefCoupe.pour(m) : k, inverseM);
        volume.vers(lire(VOLUME), k, inverseM);

        // ANALOG : souffle, fuites, diaphonie, dérive. COUPER fait taire le fond jusqu'au prochain jeu.
        const float a = lire(ANALOG);
        analog += k * (a * a - analog);
        if (coupe) sourdine = true;
        fond.vers(sourdine ? 0.f : analog, k, inverseM);
        float total = 0.f;
        for (const Voix& x : voix) total += x.env;
        charge += k * (total / VOIX - charge);
        vibrato += lissageVib.pour(m) * ((lire(VIBRATO) > 0.5f ? 0.009f : 0.f) - vibrato);
        for (int v = 0; v < VOIX; ++v) reglerVoix(v, force[v], coupe, m, k);
        for (int p = 0; p < VOIX / 2; ++p) reglerPaire(p, k);
        reglerEffets(m, k, inverseM);

        const float hzA = lire(FREQ_A), hzB = lire(FREQ_B);
        const bool et = lire(ET) > 0.5f, lien = lire(LINK) > 0.5f;
        const float gainFuite = analog * 14.f / (fsActuel * SURECH);
        for (int i = 0; i < m; ++i) {
            lfo.avancer(hzA, hzB, et, lien);
            oscillateurs(modRetour * quatre(sortie) + modLfo * quatre(lfo.voix), gainFuite);
            F4 acc = {};
            for (int j = 0; j < TAPS; j += 4) {
                F4 c, l;
                std::memcpy(&c, fir + j, 16);
                std::memcpy(&l, ligne + pos + j, 16);
                acc += c * l;
            }
            const float y = acc[0] + acc[1] + acc[2] + acc[3];
            // Aigus adoucis et continu supprimé, comme sur l'original
            doux += coefDoux * (y - doux);
            const float h = doux - continu;
            continu += coefContinu * h;
            fond.suivant();
            souffle += coefSouffle * (hasard() - souffle);
            const float z = distordre(retarder(h * 1.4f + fond.v * 0.006f * souffle) * gainCoupe.suivant());
            sortie = sature(z);  // TOTAL FB : pris avant VOLUME, pour que VOLUME ne change pas le timbre
            out[i] = sature(z * volume.suivant());
        }
    }

    /** SURECH pas des huit oscillateurs et de leur modulation croisée. */
    void oscillateurs(F4 commun, float gainFuite) {
        const F4 un = quatre(1.f), trois = quatre(3.f), v27 = quatre(27.f), neuf = quatre(9.f);
        for (int k = 0; k < SURECH; ++k) {
            // Modulation de chaque paire, à partir de l'échantillon précédent des autres
            const F4 delta = modBoucle * F4{filtre[1], filtre[0], filtre[3], filtre[2]} +
                             modGrande * F4{filtre[3], filtre[0], filtre[1], filtre[2]} + commun +
                             quatre(gainFuite * melange);  // diaphonie : l'alimentation commune laisse passer un peu de tout
            F4 deux = {};
            for (Oscillateurs& o : osc) {
                // Comme un oscillateur analogique : la fréquence peut presque s'arrêter, jamais s'inverser
                const F4 inc = mini(maxi(o.inc + delta, quatre(0.04f) * o.inc), quatre(0.1f));
                F4 p = o.phase + inc;
                p = p >= un ? p - un : p;
                o.phase = p;
                const F4 tri = un - quatre(2.f) * (p < o.monte ? p * o.pMonte : (un - p) * o.pDescend);
                // Le flanc du carré dure toujours quelques échantillons : pas de repliement
                const F4 g = maxi(quatre(0.9f), mini(o.gain, quatre(0.125f) * inverse(inc + quatre(1e-6f))));
                // sature(g * tri) / sature(g), avec une seule division
                const F4 y = mini(maxi(g * tri, -trois), trois), gc = mini(g, trois), y2 = y * y, g2 = gc * gc;
                const F4 forme = y * (v27 + y2) * (v27 + neuf * g2) * inverse((v27 + neuf * y2) * gc * (v27 + g2));
                deux += forme * o.norme * o.amp;
                o.inc += o.dInc;
                o.amp += o.dAmp;
                o.gain += o.dGain;
                o.norme += o.dNorme;
            }
            // Liaison sans composante continue : deux voix ne peuvent pas se bloquer l'une l'autre
            const F4 dosee = deux * quatre(1.f / 0.48f);
            modBrut += quatre(coefMod) * (dosee - modBrut);
            modContinu += quatre(coefLiaison) * (modBrut - modContinu);
            filtre = modBrut - modContinu;
            const float s = deux[0] + deux[1] + deux[2] + deux[3];
            melange = s * (1.f / 0.48f);
            ligne[pos] = ligne[pos + TAPS] = s;
            pos = (pos + 1) % TAPS;
        }
    }

    void reglerEffets(int m, float k, float inverseM) {
        for (int j = 0; j < 2; ++j) {
            const float t = std::max(lire(TIME + j), 0.002f);
            if (temps[j].v <= 0.f) temps[j].v = t;
            temps[j].vers(t, lissageTemps.pour(m), inverseM);
            modDelay[j].vers(2.f * lire(DMOD + j) * lire(DMOD + j), k, inverseM);
            grain[j] = std::sqrt(temps[j].v * 10.f);
            lignes[j].reglerFiltre(fsActuel);
        }
        retourDelay.vers(1.95f * lire(DFB), k, inverseM);
        mixDelay.vers(lire(DMIX), k, inverseM);
        drive.vers(lire(DRIVE), k, inverseM);
        mixDisto.vers(lire(XMIX), k, inverseM);
        delaySelf = lire(SELF) > 0.5f;
        delayTriangle = lire(TRIANGLE) > 0.5f;
    }

    float retarder(float sec) {
        for (int k = 0; k < 2; ++k) {
            const float source = delaySelf ? 1.5f * sature(5.f * lignes[k].sortie) : delayTriangle ? lfo.triangle : lfo.carre;
            const float t = temps[k].suivant(), m = modDelay[k].suivant();
            const float vitesse = (m > 1e-6f ? puissance2(m * source) : 1.f) / t;
            lignes[k].sortie = lignes[k].filtrer(lignes[k].lire(vitesse, inverseFs));
        }
        const float r = retourDelay.suivant(), mix = mixDelay.suivant();
        // Chaque ligne nourrit l'autre. Un souffle infime permet à la boucle de démarrer seule.
        for (int k = 0; k < 2; ++k) {
            const float x = sec + r * lignes[1 - k].sortie;
            // Mémoire lo-fi : du grain qui suit le son, et plus de souffle quand le temps s'allonge
            const float g = fond.v * grain[k] * (0.0025f + 0.03f * std::fabs(x));
            lignes[k].ecrire(gainCoupe.v * sature(x + (1e-4f + g) * hasard()));
        }
        return sec * (1.f - mix) + 0.7f * (lignes[0].sortie + lignes[1].sortie) * mix;
    }

    float distordre(float x) {
        const float d = drive.suivant(), mix = mixDisto.suivant();
        const bool active = mix > 1e-5f;
        const float y = disto.traiter(x, d, inverseFs, active);
        return active ? x + mix * (y - x) : x;
    }

    /**
     * Structure 0 : deux boucles séparées (1-2 <> 3-4 et 5-6 <> 7-8).
     * Structure 1 : une boucle des huit voix (3-4 > 5-6 et 7-8 > 1-2 remplacent la source de 5-6 et 1-2).
     */
    void reglerPaire(int p, float k) {
        const float m = lire(MOD + p), source = lire(SOURCE + p);
        // FM linéaire en Hz : les voix graves y sont les plus sensibles
        const float prof = 4000.f * m * m * m / (fsActuel * SURECH);
        const bool fm = source > 0.25f && source < 0.75f, ext = source >= 0.75f, fb = lire(TOTAL_FB) > 0.5f;
        const bool grande = lire(STRUCTURE) > 0.5f && (p & 1) == 0;
        modBoucle[p] += k * ((fm && !grande ? prof : 0.f) - modBoucle[p]);
        modGrande[p] += k * ((fm && grande ? prof : 0.f) - modGrande[p]);
        modLfo[p] += k * ((ext && !fb ? prof : 0.f) - modLfo[p]);
        modRetour[p] += k * ((ext && fb ? prof : 0.f) - modRetour[p]);
    }

    void reglerVoix(int v, float force, bool coupe, int m, float k) {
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
        const Coef* c;
        if (coupe) c = &coefCoupe;
        else if (cible > x.env) c = force >= plancher ? &coefAttaque[std::clamp((int)(force * 63.f), 0, 63)] : &coefHold;
        else c = rapide ? &coefFast : &coefLent[v];
        x.env += c->pour(m) * (cible - x.env);
        if (x.env < 1e-5f) x.env = 0.f;

        // Dérive lente, quelques centièmes de demi-ton
        if ((x.tirage -= m) <= 0) {
            x.tirage = (int)(fsActuel * (0.6f + 0.4f * hasard()));
            x.cibleDerive = (0.0008f + 0.007f * analog) * hasard();
        }
        x.derive += coefDerive.pour(m) * (x.cibleDerive - x.derive);

        const float hz = lire(TUNE + v) * lire(PITCH + v / 4);
        if (x.hz <= 0.f) x.hz = hz;
        x.hz += k * (hz - x.hz);
        x.sharp += k * (lire(SHARP + v / 2) - x.sharp);
        // VIBRATO : un oscillateur par voix, chacun à sa vitesse
        static constexpr float vitesses[VOIX] = {3.1f, 4.3f, 2.7f, 5.1f, 3.7f, 4.7f, 2.3f, 5.6f};
        x.phaseVib += vitesses[v] * (float)m * inverseFs;
        if (x.phaseVib >= 1.f) x.phaseVib -= 1.f;
        const float vib = vibrato > 1e-6f ? vibrato * std::sin(2.f * (float)M_PI * x.phaseVib) : 0.f;
        // L'enveloppe agit un peu sur la hauteur et sur le timbre
        const float f = x.hz * (1.f + x.derive + vib - 0.006f * analog * charge + 0.012f * (x.env - 1.f));
        const float brillance = x.sharp * x.sharp * (0.35f + 0.65f * x.env);
        // Chaque voix a son caractère : niveau et symétrie. Une voix muette fuit un peu, surtout dans l'aigu.
        static constexpr float ecartNiveau[VOIX] = {0.9f, -0.6f, 0.4f, -1.f, 0.7f, -0.3f, 1.f, -0.8f};
        static constexpr float ecartForme[VOIX] = {-0.5f, 0.8f, 1.f, -0.7f, 0.4f, -1.f, 0.6f, -0.4f};
        const float fuite = 0.005f * fond.v * (1.f + 2.f * charge) * std::clamp(std::sqrt(x.hz / 300.f), 0.5f, 2.5f);
        const float amp = 0.24f * (x.env * x.env * (1.f + 0.3f * analog * ecartNiveau[v]) + fuite);

        Oscillateurs& o = osc[v & 1];
        const int p = v / 2;
        const float pas = 1.f / (float)(m * SURECH);
        auto rampe = [&](F4& val, F4& d, float but) {
            if (neuf) val[p] = but;
            d[p] = (but - val[p]) * pas;
        };
        rampe(o.inc, o.dInc, std::clamp(f / (fsActuel * SURECH), 0.f, 0.1f));
        rampe(o.gain, o.dGain, 0.9f + 40.f * brillance);
        rampe(o.norme, o.dNorme, 1.f / (1.f + 0.75f * x.sharp));
        o.dAmp[p] = (amp - o.amp[p]) * pas;
        const float monte = 0.5f + 0.09f * analog * ecartForme[v];
        o.monte[p] = monte;
        o.pMonte[p] = 1.f / monte;
        o.pDescend[p] = 1.f / (1.f - monte);
        if (v == VOIX - 1) neuf = false;
    }

    std::atomic<float> params[NB], contact[VOIX], pic[VOIX], niveau[VOIX];
    std::atomic<bool> coupure{false};
    static constexpr uint32_t FILE_REC = 1u << 18;  // plus de 5 s de marge
    float file[FILE_REC] = {};
    std::atomic<uint32_t> ecrit{0}, lu{0};
    std::atomic<bool> enregistre{false}, debordement{false};
    std::atomic<float> vueLfo{0.f};

    Voix voix[VOIX];
    Oscillateurs osc[2];
    F4 filtre = {}, modBrut = {}, modContinu = {};                         // son de chaque paire, comme source
    F4 modBoucle = {}, modGrande = {}, modRetour = {}, modLfo = {};  // profondeurs, en pas de phase
    bool neuf = true, sourdine = false, delaySelf = false, delayTriangle = false;
    HyperLfo lfo;
    Ligne lignes[2];
    Distorsion disto;
    Rampe temps[2], modDelay[2], retourDelay, mixDelay, drive, mixDisto, volume, fond, gainCoupe{1.f, 0.f};
    float force[VOIX] = {}, grain[2] = {};
    float analog = 0.f, charge = 0.f, melange = 0.f, souffle = 0.f, vibrato = 0.f, sortie = 0.f;
    Coef lissage, lissageVib, lissageTemps, coefFast, coefHold, coefCoupe, coefDerive, coefLent[VOIX], coefAttaque[64];
    float coefDoux = 0.f, coefContinu = 0.f, coefSouffle = 0.f, coefLiaison = 0.f, coefMod = 0.f;
    float fsActuel = 0.f, inverseFs = 0.f, doux = 0.f, continu = 0.f;
    alignas(16) float fir[TAPS] = {};
    float ligne[2 * TAPS] = {};
    int pos = 0, resteCoupure = 0;
    uint32_t graine = 12345u;
};

}  // namespace lyra
