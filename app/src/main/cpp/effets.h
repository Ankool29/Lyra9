// Hyper LFO, double delay à réinjection croisée et distorsion.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace lyra {

/** Valeur lissée : la cible est suivie bloc par bloc, avec une rampe droite à l'intérieur du bloc. */
struct Rampe {
    float v = 0.f, d = 0.f;
    void vers(float cible, float coef, float inverseN) { d = coef * (cible - v) * inverseN; }
    float suivant() { return v += d; }
};

/** 2^x, à 0,002 % près, bien plus rapide que la bibliothèque sur ARM. */
inline float puissance2(float x) {
    int e = (int)x;
    if ((float)e > x) --e;
    const float f = x - (float)e;
    const float m = 1.f + f * (0.693147f + f * (0.240227f + f * (0.0555041f + f * (0.0096181f + f * 0.0015f))));
    return e >= 0 ? m * (float)(1 << std::min(e, 30)) : m / (float)(1 << std::min(-e, 30));
}

/** Deux LFO carrés combinés : OU les additionne, ET ne garde que leurs moments communs. */
struct HyperLfo {
    double a = 0, b = 0;
    float voix = 0.f, carre = 0.f, triangle = 0.f;
    float douceur = 0.1f, inverseFs = 1.f / 48000.f;

    void preparer(float fs) {
        inverseFs = 1.f / fs;
        douceur = 1.f - std::exp(-2.f * (float)M_PI * 600.f / fs);  // fronts adoucis : pas de clic
    }
    void avancer(float hzA, float hzB, bool et, bool lien) {
        const float cibleA = a < 0.5 ? 1.f : -1.f;
        // LINK : FM douce, A pousse la vitesse de B
        const float vb = lien ? hzB * (1.f + 0.6f * cibleA) : hzB;
        a += hzA * inverseFs;
        if (a >= 1.0) a -= 1.0;
        b += vb * inverseFs;
        if (b >= 1.0) b -= 1.0;
        const float cibleB = b < 0.5 ? 1.f : -1.f;
        const float logique = cibleA > 0.f && cibleB > 0.f ? 1.f : -1.f;
        carre += douceur * (logique - carre);
        voix += douceur * ((et ? logique : 0.5f * (cibleA + cibleB)) - voix);
        triangle = 0.5f * (tri(a) + tri(b));
    }

private:
    static float tri(double p) { return 4.f * std::fabs((float)p - 0.5f) - 1.f; }
};

/**
 * Ligne à retard à horloge variable, comme une puce d'écho : la mémoire est fixe et l'horloge change.
 * Chaque échantillon est rangé avec la phase de l'horloge ; il ressort quand l'horloge a avancé d'un tour de mémoire.
 * Bouger le temps change donc la hauteur, comme une bande.
 */
class Ligne {
public:
    /** [vitesse] : tours de mémoire par seconde, donc 1 / durée du retard. */
    float lire(float vitesse, float inverseFs) {
        tours = std::clamp(vitesse, 0.25f, 500.f);
        horloge += (double)(tours * inverseFs);
        const double cible = horloge - 1.0;
        if (e - l > TAILLE - 4) l = e - TAILLE + 4;
        while (l + 1 < e && phase[(l + 1) & MASQUE] <= cible) ++l;
        const double p0 = phase[l & MASQUE];
        if (l < marque || l + 1 >= e || p0 > cible) return 0.f;
        const float pas = (float)(phase[(l + 1) & MASQUE] - p0);
        const float f = pas > 0.f ? (float)(cible - p0) / pas : 0.f;
        return son[l & MASQUE] + f * (son[(l + 1) & MASQUE] - son[l & MASQUE]);
    }
    void ecrire(float x) {
        son[e & MASQUE] = x;
        phase[e & MASQUE] = horloge;
        ++e;
    }
    void vider() {
        marque = e;
        f1 = f2 = grave = 0.f;
    }
    /** Une fois par bloc. Plus le retard est long, plus l'horloge est lente et le son sombre. */
    void reglerFiltre(float fs) {
        const float fc = 5200.f * std::min(1.f, std::pow(0.12f * tours, 0.4f));
        coef = 1.f - std::exp(-2.f * (float)M_PI * fc / fs);
        coefGrave = 2.f * (float)M_PI * 25.f / fs;
    }
    float filtrer(float x) {
        f1 += coef * (x - f1);
        f2 += coef * (f1 - f2);
        grave += coefGrave * (f2 - grave);
        return f2 - grave;
    }
    float sortie = 0.f;

private:
    static constexpr int64_t TAILLE = 1 << 18, MASQUE = TAILLE - 1;
    float son[TAILLE] = {};
    double phase[TAILLE] = {};
    double horloge = 0;
    int64_t e = 0, l = 0, marque = 0;
    float tours = 10.f, coef = 0.3f, coefGrave = 0.003f, f1 = 0.f, f2 = 0.f, grave = 0.f;
};

/** Saturation asymétrique, calculée par primitive (ADAA) pour éviter le repliement. */
struct Distorsion {
    double x0 = 0;
    float continu = 0.f;

    /** [active] faux : on suit juste l'entrée, pour repartir sans clic. */
    float traiter(float x, float drive, float inverseFs, bool active) {
        const double x1 = std::clamp((1.f + 70.f * drive * drive) * x + 0.25f * drive, -200.f, 200.f);
        if (!active) {
            x0 = x1;
            return 0.f;
        }
        const double d = x1 - x0;
        const float y = (float)(std::fabs(d) > 1e-4 ? (primitive(x1) - primitive(x0)) / d : std::tanh(0.5 * (x0 + x1)));
        x0 = x1;
        continu += (2.f * (float)M_PI * 12.f * inverseFs) * (y - continu);
        return (y - continu) * (1.f - 0.3f * drive);
    }

private:
    static double primitive(double x) {
        const double m = std::fabs(x);
        return m > 20.0 ? m : m + std::log1p(std::exp(-2.0 * m));
    }
};

}  // namespace lyra
