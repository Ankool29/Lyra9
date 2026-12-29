#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>

#include "moteur.h"
using namespace lyra;

static int echecs = 0;
static void verifier(bool ok, const char* nom, double x) {
    std::printf("%s %s (%g)\n", ok ? "ok   " : "ÉCHEC", nom, x);
    if (!ok) ++echecs;
}
constexpr float FS = 48000.f;

static std::vector<float> rendre(Moteur& m, double s) {
    std::vector<float> mono, bloc(2 * 96);
    for (int i = 0; i < (int)(s * FS / 96); ++i) {
        m.rendre(bloc.data(), 96, FS);
        for (int k = 0; k < 96; ++k) mono.push_back(bloc[2 * k]);
    }
    return mono;
}
static double rms(const std::vector<float>& v) {
    double s = 0;
    for (float x : v) s += x * x;
    return std::sqrt(s / v.size());
}
static double energie(const std::vector<float>& v, double f) {  // amplitude à la fréquence f
    double re = 0, im = 0, w;
    for (size_t i = 0; i < v.size(); ++i) {
        w = 0.5 - 0.5 * std::cos(2 * M_PI * i / v.size());
        re += w * v[i] * std::cos(2 * M_PI * f * i / FS);
        im += w * v[i] * std::sin(2 * M_PI * f * i / FS);
    }
    return 4 * std::sqrt(re * re + im * im) / v.size();
}
static std::unique_ptr<Moteur> neuf() { return std::make_unique<Moteur>(); }

int main() {
    {
        auto m = neuf();
        verifier(rms(rendre(*m, 0.5)) == 0, "silence au repos", 0);
        m->param(TUNE, 220);
        m->capteur(0, 1.f);
        rendre(*m, 0.5);
        auto a = rendre(*m, 2);
        int passages = 0;
        for (size_t i = 1; i < a.size(); ++i) passages += a[i - 1] < 0 && a[i] >= 0;
        verifier(std::fabs(passages / 2.0 - 220) <= 1, "justesse à 220 Hz", passages / 2.0);
        const double plein = rms(a);
        m->capteur(0, 0.f);
        rendre(*m, 4);
        const double a5 = 20 * std::log10(rms(rendre(*m, 1)) / plein);
        verifier(a5 < -5 && a5 > -15, "relâchement long, dB à 4-5 s", a5);
        rendre(*m, 14);
        const double a20 = 20 * std::log10(rms(rendre(*m, 1)) / plein);
        verifier(a20 < -30 && a20 > -50, "relâchement long, dB à 19-20 s", a20);
        m->param(FAST, 1);
        rendre(*m, 1.5);
        verifier(rms(rendre(*m, 0.2)) < 1e-4, "relâchement court", 0);
    }
    {   // force du contact : niveau et vitesse d'attaque
        auto fort = neuf(), doux = neuf();
        fort->capteur(0, 1.f);
        doux->capteur(0, 0.3f);
        rendre(*fort, 0.1);
        rendre(*doux, 0.1);
        verifier(fort->niveauVoix(0) > 0.95f, "attaque franche en 0,1 s", fort->niveauVoix(0));
        verifier(doux->niveauVoix(0) < 0.12f, "attaque lente en touche légère", doux->niveauVoix(0));
        rendre(*doux, 4);
        verifier(std::fabs(doux->niveauVoix(0) - 0.3f) < 0.02f, "ouverture partielle", doux->niveauVoix(0));
    }
    {   // appui plus court qu'un bloc
        auto m = neuf();
        m->capteur(2, 1.f);
        m->capteur(2, 0.f);
        rendre(*m, 0.01);
        verifier(m->niveauVoix(2) > 0.1f, "appui très court entendu", m->niveauVoix(2));
    }
    {   // HOLD : les voix longues entrent avant les voix FAST, et seulement le bon groupe
        auto m = neuf();
        m->param(FAST + 1, 1);
        m->param(HOLD, 0.4f);
        rendre(*m, 3);
        verifier(m->niveauVoix(0) > 0.3f && m->niveauVoix(2) == 0.f, "HOLD moyen", m->niveauVoix(0));
        verifier(m->niveauVoix(4) == 0.f, "autre groupe muet", m->niveauVoix(4));
        m->param(HOLD, 1.f);
        rendre(*m, 3);
        verifier(m->niveauVoix(2) > 0.98f, "HOLD à fond, voix FAST", m->niveauVoix(2));
        m->param(HOLD, 0.f);
        m->couper();
        rendre(*m, 0.4);
        verifier(rms(rendre(*m, 0.2)) < 1e-4, "bouton Couper", 0);
    }
    {   // PITCH de groupe
        auto m = neuf();
        m->param(TUNE + 4, 440);
        m->param(PITCH + 1, 0.5f);
        m->param(HOLD + 1, 1);
        for (int v = 5; v < 8; ++v) m->param(TUNE + v, 440);
        rendre(*m, 2);
        auto a = rendre(*m, 1);
        double e = 0, faux = 0;
        for (double f = 216; f < 224; f += 1) e = std::max(e, energie(a, f));
        for (double f = 436; f < 444; f += 1) faux = std::max(faux, energie(a, f));
        verifier(e > 10 * faux, "PITCH transpose le groupe", e / (faux + 1e-9));
    }
    {   // SHARP : harmoniques impairs, puis repliement dans l'aigu
        auto m = neuf();
        m->param(TUNE, 200);
        m->capteur(0, 1);
        rendre(*m, 1);
        auto t = rendre(*m, 1);
        m->param(SHARP, 1);
        rendre(*m, 1);
        auto c = rendre(*m, 1);
        auto h = [](const std::vector<float>& x, double f) {
            double e = 0;
            for (double d = -4; d <= 4; d += 0.5) e = std::max(e, energie(x, f + d));
            return e;
        };
        const double ht = h(t, 1000) / h(t, 200), hc = h(c, 1000) / h(c, 200);
        verifier(ht < 0.09 && hc > 0.15 && hc < 0.24, "SHARP : triangle vers carré", hc);
        verifier(rms(c) / rms(t) > 0.8 && rms(c) / rms(t) < 1.5, "niveau stable avec SHARP", rms(c) / rms(t));
        m->param(TUNE, 4310);
        rendre(*m, 1);
        auto a = rendre(*m, 1);
        double pire = 0;
        for (double f = 300; f < 4000; f += 1) pire = std::max(pire, energie(a, f));
        verifier(20 * std::log10(pire / h(a, 4310)) < -60, "repliement à 4310 Hz, dB", 20 * std::log10(pire / h(a, 4310)));
    }
    {   // FM : routage des deux structures. On mesure ce que la paire cible change quand la source sonne.
        auto ecart = [](int cible, int source, float structure, float reglage, bool sonne) {
            // Différence entre la cible seule et la cible modulée, après retrait de la source
            auto m = neuf();
            m->param(TUNE + 2 * cible, 110);
            m->param(TUNE + 2 * source, 6000);  // hors de la bande mesurée
            m->param(SOURCE + cible, reglage);
            m->param(MOD + cible, 0.6f);
            m->param(STRUCTURE, structure);
            m->capteur(2 * cible, 1);
            if (sonne) m->capteur(2 * source, 1);
            rendre(*m, 1);
            auto a = rendre(*m, 1);
            double e = 0;
            for (double f = 108; f < 112; f += 0.5) e = std::max(e, energie(a, f));
            return e;
        };
        for (int s = 0; s < 2; ++s)
            for (int c = 0; c < 4; ++c)
                for (int o = 0; o < 4; ++o) {
                    if (o == c) continue;
                    const int attendue = (s == 1 && c % 2 == 0) ? (c + 3) % 4 : c ^ 1;
                    const double sans = ecart(c, o, (float)s, 0.f, true), avec = ecart(c, o, (float)s, 0.5f, true);
                    const double rapport = avec / sans;
                    const bool module = std::fabs(rapport - 1) > 0.03;
                    char nom[80];
                    std::snprintf(nom, sizeof nom, "structure %d : paire %d %s paire %d", s, o + 1, o == attendue ? "module" : "sans effet sur", c + 1);
                    verifier(module == (o == attendue), nom, rapport);
                }
        verifier(std::fabs(ecart(0, 1, 0, 0.5f, false) / ecart(0, 1, 0, 0.f, false) - 1) < 0.01, "une source muette ne module pas", 0);
    }
    {   // TOTAL FB et VIBRATO modifient bien le son ; Couper arrête aussi la boucle
        auto spectre = [](Moteur& m) {
            auto a = rendre(m, 1);
            double e = 0;
            for (double f = 196; f < 204; f += 0.5) e = std::max(e, energie(a, f));
            return e / rms(a);
        };
        auto m = neuf();
        m->param(TUNE, 200);
        m->param(MOD, 0.6f);
        m->capteur(0, 1);
        rendre(*m, 1);
        const double pur = spectre(*m);
        m->param(SOURCE, 1);
        rendre(*m, 0.5);
        verifier(std::fabs(spectre(*m) / pur - 1) < 0.01, "SOURCE LFO sans TOTAL FB : pas de retour", 0);
        m->param(TOTAL_FB, 1);
        rendre(*m, 0.5);
        const double retour = spectre(*m);
        verifier(retour < 0.95 * pur, "TOTAL FB change le timbre", retour / pur);
        m->param(SOURCE, 0);
        m->param(VIBRATO, 1);
        rendre(*m, 1);
        const double vib = spectre(*m);
        verifier(vib < 0.98 * pur, "VIBRATO", vib / pur);
        m->param(SOURCE, 1);
        m->capteur(0, 0);
        m->couper();
        rendre(*m, 0.4);
        verifier(rms(rendre(*m, 0.2)) < 1e-4, "Couper arrête la boucle", 0);
    }
    for (int cas = 0; cas < 24; ++cas) {  // modulation au maximum : le son reste borné et ne meurt pas
        auto m = neuf();
        for (int p = 0; p < 4; ++p) {
            m->param(MOD + p, 1);
            m->param(SHARP + p, cas & 1 ? 1.f : 0.f);
            m->param(SOURCE + p, cas & 2 ? 1.f : 0.5f);
        }
        m->param(STRUCTURE, cas & 1);
        m->param(TOTAL_FB, 1);
        m->param(HOLD, 1);
        m->param(HOLD + 1, 1);
        for (int v = 0; v < 8; ++v) m->param(TUNE + v, (20.f + 30.f * (cas / 4)) * (v + 1) * (cas & 4 ? 1.013f : 1.f));
        rendre(*m, 3);
        bool fini = true;
        double faible = 1;  // la demi-seconde la plus faible
        std::vector<float> a;
        for (int k = 0; k < 12; ++k) {
            auto b = rendre(*m, 0.5);
            faible = std::min(faible, rms(b));
            a.insert(a.end(), b.begin(), b.end());
        }
        for (float x : a) fini &= std::isfinite(x) && std::fabs(x) <= 1.f;
        verifier(fini && faible > 0.03, "MOD à fond : son borné et vivant", faible);
    }
    {   // tout à fond : ni saturation numérique, ni valeur folle, et coût
        auto m = neuf();
        for (int i = 0; i < 4; ++i) { m->param(SHARP + i, 1); m->param(MOD + i, 0.5f); m->param(SOURCE + i, i < 2 ? 0.5f : 1.f); }
        m->param(VIBRATO, 1);
        m->param(TOTAL_FB, 1);
        m->param(HOLD, 1);
        m->param(HOLD + 1, 1);
        m->param(VOLUME, 1);
        for (int v = 0; v < 8; ++v) m->param(TUNE + v, 60.f * (v + 1) * 1.01f);
        const auto t0 = std::chrono::steady_clock::now();
        auto a = rendre(*m, 10);
        const double ms = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        float mx = 0;
        bool fini = true;
        for (float x : a) { mx = std::max(mx, std::fabs(x)); fini &= std::isfinite(x); }
        verifier(fini && mx <= 1.f, "crête", mx);
        verifier(ms < 800, "charge du processeur, %", ms * 10);
    }
    return echecs ? 1 : 0;
}
