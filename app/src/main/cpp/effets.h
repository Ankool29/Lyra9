// Hyper LFO, double delay à réinjection croisée et distorsion.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace lyra {

/** Deux LFO carrés combinés : OU les additionne, ET ne garde que leurs moments communs. */
struct HyperLfo {
    double a = 0, b = 0;
    float voix = 0.f, carre = 0.f, triangle = 0.f;

    void avancer(float hzA, float hzB, bool et, bool lien, float fs) {
        const float cibleA = a < 0.5 ? 1.f : -1.f;
        // LINK : FM douce, A pousse la vitesse de B
        const float vb = lien ? hzB * (1.f + 0.6f * cibleA) : hzB;
        a += hzA / fs;
        a -= std::floor(a);
        b += vb / fs;
        b -= std::floor(b);
        const float cibleB = b < 0.5 ? 1.f : -1.f;
        const float logique = cibleA > 0.f && cibleB > 0.f ? 1.f : -1.f;
        // Fronts adoucis : pas de clic
        const float c = 1.f - std::exp(-2.f * (float)M_PI * 600.f / fs);
        carre += c * (logique - carre);
        voix += c * ((et ? logique : 0.5f * (cibleA + cibleB)) - voix);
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
    float lire(float secondes, float fs) {
        T = std::clamp(secondes, 0.002f, 4.f);
        horloge += 1.0 / ((double)T * fs);
        const double cible = horloge - 1.0;
        if (e - l > TAILLE - 4) l = e - TAILLE + 4;
        while (l + 1 < e && phase[(l + 1) & MASQUE] <= cible) ++l;
        if (l < marque || l + 1 >= e || phase[l & MASQUE] > cible) return 0.f;
        const double p0 = phase[l & MASQUE], p1 = phase[(l + 1) & MASQUE];
        const float f = p1 > p0 ? (float)((cible - p0) / (p1 - p0)) : 0.f;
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
    /** Plus le retard est long, plus l'horloge est lente et le son sombre. */
    float filtrer(float x, float fs) {
        const float fc = 5200.f * std::min(1.f, std::pow(0.12f / T, 0.4f));
        const float c = 1.f - std::exp(-2.f * (float)M_PI * fc / fs);
        f1 += c * (x - f1);
        f2 += c * (f1 - f2);
        grave += (2.f * (float)M_PI * 25.f / fs) * (f2 - grave);
        return f2 - grave;
    }
    float sortie = 0.f;

private:
    static constexpr int64_t TAILLE = 1 << 18, MASQUE = TAILLE - 1;
    float son[TAILLE] = {};
    double phase[TAILLE] = {};
    double horloge = 0;
    int64_t e = 0, l = 0, marque = 0;
    float T = 0.1f, f1 = 0.f, f2 = 0.f, grave = 0.f;
};

/** Saturation asymétrique, calculée par primitive (ADAA) pour éviter le repliement. */
struct Distorsion {
    double x0 = 0;
    float continu = 0.f;

    float traiter(float x, float drive, float fs) {
        const double gain = 1.0 + 70.0 * drive * drive;
        const double x1 = std::clamp(gain * x + 0.25 * drive, -200.0, 200.0);
        const double d = x1 - x0;
        const float y = (float)(std::fabs(d) > 1e-4 ? (primitive(x1) - primitive(x0)) / d : std::tanh(0.5 * (x0 + x1)));
        x0 = x1;
        continu += (2.f * (float)M_PI * 12.f / fs) * (y - continu);
        return (y - continu) * (1.f - 0.3f * drive);
    }

private:
    static double primitive(double x) {
        const double m = std::fabs(x);
        return m + std::log1p(std::exp(-2.0 * m));
    }
};

}  // namespace lyra
