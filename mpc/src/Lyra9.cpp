// Lyra9 pour MPC : huit voix de drone, jouées par les huit premiers pads.
//
// Trajet du son : 8 voix (triangle > carré, FM croisée entre paires) > double delay > distorsion > volume.
// Le moteur (moteur.h, effets.h) est celui de l'app Android ; mpc/construire.sh le copie ici.
// Les pads n'ont pas de note : chacun est un capteur, accordé par TUNE. La frappe et la pression donnent la force du contact.
#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

#include "../../../framework/mpc_plugin.h"
#include "capteurs.h"
#include "moteur.h"
#include "pads.h"

namespace {

// Même étendue que l'app (modele/Reglages.kt), en notes MIDI
float bas(int v) { return v < 2 ? -4.f : v < 6 ? 8.f : 20.f; }
float haut(int v) { return v < 2 ? 93.f : v < 6 ? 109.f : 117.f; }
float hauteur(int v, float tune) { return bas(v) + (haut(v) - bas(v)) * std::pow(tune, 0.6f); }

struct PresetUsine {
    const char* nom;
    float v[lyra::NB];  // valeurs 0..1, dans l'ordre de lyra::Param
};
#include "presets.inc"

std::atomic<const void*> proprietairePads{nullptr};  // la dernière piste Lyra9 jouée éclaire les pads

class Lyra9 : public mpc::Plugin {
public:
    // VOLUME d'abord (la MPC bouscule le paramètre 0 au chargement), puis l'ordre de lyra::Param sans lui.
    // Ne jamais changer l'ordre ni les identifiants : les projets enregistrés en dépendent. Ajouter à la fin.
    int idx[lyra::NB] = {}, fin[8] = {}, pCouper, pLumiere, pLearn;

    static mpc::PluginInfo description() {
        mpc::PluginInfo i;
        i.name = "Lyra9";
        i.vendor = "Ankool29";
        i.uniqueId = MPC_FOURCC('A', 'k', 'L', '9');
        i.version = 1000;
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        return i;
    }

    Lyra9() : mpc::Plugin(description()) {
        using namespace lyra;
        using namespace mpc;
        const float* d = presetsUsine[0].v;
        static const char* paires[4] = {"1-2", "3-4", "5-6", "7-8"};
        auto nom = [](const char* a, const char* b) { return std::string(a) + " " + b; };
        auto bouton = [&](int p, const std::string& id, const std::string& n) { idx[p] = addParam(floatParam(id.c_str(), n.c_str(), 0.f, 1.f, d[p])); };
        auto choix = [&](int p, const std::string& id, const std::string& n, std::vector<std::string> c, int def) { idx[p] = addParam(choiceParam(id.c_str(), n.c_str(), std::move(c), def)); };
        auto inter = [&](int p, const char* id, const char* n) { idx[p] = addParam(boolParam(id, n, d[p] > 0.5f)); };

        bouton(VOLUME, "vol", "VOL");
        for (int v = 0; v < 8; ++v) bouton(TUNE + v, "tune" + std::to_string(v + 1), nom("TUNE", std::to_string(v + 1).c_str()));
        for (int v = 0; v < 8; ++v)  // absent de la vraie machine : un cran de Q-Link est trop grand pour accorder finement
            fin[v] = addParam(floatParam(("fine" + std::to_string(v + 1)).c_str(), nom("FINE", std::to_string(v + 1).c_str()).c_str(), -100.f, 100.f, 0.f, "ct", 0));
        for (int p = 0; p < 4; ++p) bouton(SHARP + p, "sharp" + std::to_string(p + 1), nom("SHARP", paires[p]));
        for (int p = 0; p < 4; ++p) choix(FAST + p, "fast" + std::to_string(p + 1), nom("FAST", paires[p]), {"long", "court"}, 0);
        for (int g = 0; g < 2; ++g) bouton(PITCH + g, "pitch" + std::to_string(g + 1), nom("PITCH", g ? "5-8" : "1-4"));
        for (int g = 0; g < 2; ++g) bouton(HOLD + g, "hold" + std::to_string(g + 1), nom("HOLD", g ? "5-8" : "1-4"));
        for (int p = 0; p < 4; ++p) bouton(MOD + p, "mod" + std::to_string(p + 1), nom("MOD", paires[p]));
        for (int p = 0; p < 4; ++p) choix(SOURCE + p, "source" + std::to_string(p + 1), nom("SOURCE", paires[p]), {"FM", "off", "LFO"}, 1);
        choix(STRUCTURE, "structure", "STRUCTURE", {"1 boucle", "2 boucles"}, 1);
        inter(VIBRATO, "vibrato", "VIBRATO");
        inter(TOTAL_FB, "totalfb", "TOTAL FB");
        bouton(FREQ_A, "freqa", "FREQ A");
        bouton(FREQ_B, "freqb", "FREQ B");
        choix(ET, "lfomode", "LFO MODE", {"AND", "OR"}, 1);
        inter(LINK, "link", "LINK");
        for (int k = 0; k < 2; ++k) bouton(TIME + k, "time" + std::to_string(k + 1), nom("TIME", k ? "2" : "1"));
        for (int k = 0; k < 2; ++k) bouton(DMOD + k, "dmod" + std::to_string(k + 1), nom("DELAY MOD", k ? "2" : "1"));
        choix(SELF, "dsource", "DELAY SRC", {"SELF", "LFO"}, 1);
        choix(TRIANGLE, "donde", "ONDE", {"TRI", "SQR"}, 0);
        bouton(DFB, "dfb", "FEEDBACK");
        bouton(DMIX, "dmix", "DELAY MIX");
        bouton(DRIVE, "drive", "DRIVE");
        bouton(XMIX, "xmix", "DISTO MIX");
        bouton(ANALOG, "analog", "ANALOG");
        pCouper = addParam(boolParam("couper", "COUPER", false));
        const int horsPreset = numParams();
        // Après les réglages de son : un preset n'y touche pas
        pLumiere = addParam(boolParam("lumiere", "PADS LED", true));
        pLearn = addParam(choiceParam("learn", "LEARN PADS", {"off", "pads 1-8"}));

        for (const PresetUsine& p : presetsUsine) {
            std::vector<float> v((size_t)horsPreset, 0.f);
            for (int i = 0; i < NB; ++i) v[(size_t)idx[i]] = versPlugin(i, p.v[i]);
            addProgram(p.nom, v);
        }
        toucher();
    }

    ~Lyra9() override {
        fini.store(true);
        if (fil.joinable()) fil.join();
        const void* moi = this;
        proprietairePads.compare_exchange_strong(moi, nullptr);
    }

    void prepare(double, int) override {
        if (!fil.joinable()) fil = std::thread([this] { eclairer(); });
    }

    void reset() override {
        for (int v = 0; v < 8; ++v) relacher(v);
        aEnvoyer.store(true);
    }

    void parameterChanged(int i, float) override {
        aEnvoyer.store(true, std::memory_order_release);
        if (i != 0) toucher();  // 0 : bousculé par la MPC à chaque chargement
    }

    bool formatValue(int i, float x, std::string& s) override {
        using namespace lyra;
        char t[32] = {};
        auto est = [&](int p, int n) { return i >= idx[p] && i < idx[p] + n; };
        if (est(TUNE, 8)) {
            const int v = i - idx[TUNE];
            const float m = hauteur(v, x) + get(fin[v]) * 0.01f + (get(idx[PITCH + v / 4]) - 0.8f) * 60.f;
            const float hz = mpc::noteToHz(m);
            if (hz < 20.f) std::snprintf(t, sizeof t, "%.1f Hz", (double)hz);
            else {
                static const char* notes[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
                const int n = (int)std::lround(m), ct = (int)std::lround((m - (float)n) * 100.f);
                if (ct) std::snprintf(t, sizeof t, "%s%d %+d", notes[((n % 12) + 12) % 12], n / 12 - 1, ct);
                else std::snprintf(t, sizeof t, "%s%d", notes[((n % 12) + 12) % 12], n / 12 - 1);
            }
        } else if (est(PITCH, 2)) std::snprintf(t, sizeof t, "%+.1f", (double)((x - 0.8f) * 60.f));
        else if (est(FREQ_A, 2)) {
            const float hz = lfoHz(x);
            std::snprintf(t, sizeof t, hz < 10.f ? "%.2f Hz" : "%.0f Hz", (double)hz);
        } else if (est(TIME, 2)) std::snprintf(t, sizeof t, "%.0f ms", (double)(secondes(x) * 1000.f));
        else if (param(i).kind == mpc::Param::Kind::Float && param(i).max == 1.f) std::snprintf(t, sizeof t, "%.0f %%", (double)(x * 100.f));
        else return false;
        s = t;
        return true;
    }

    void saveExtraState(std::vector<uint8_t>& o) override {
        o.resize(11);
        o[0] = 1;  // version
        carte.ecrire(&o[1]);
    }
    void loadExtraState(const uint8_t* d, size_t n) override {
        if (n >= 11 && d[0] == 1) carte.lire(d + 1);
    }

    void process(mpc::ProcessContext& c) override {
        if (aEnvoyer.exchange(false, std::memory_order_acquire)) envoyer();
        const float fs = (float)c.sampleRate;
        float* g = c.outputs[0];
        int fait = 0;
        for (int k = 0; k < c.numMidiEvents; ++k) {
            const mpc::MidiEvent& e = c.midi[k];
            // Placé au bloc de 16 échantillons près (0,4 ms), le pas de calcul du moteur
            const int ici = std::min(e.sampleOffset / lyra::BLOC * lyra::BLOC, c.numFrames);
            if (ici > fait) {
                moteur->rendreMono(g + fait, ici - fait, fs);
                fait = ici;
            }
            evenement(e, c.transport.playing);
        }
        if (fait < c.numFrames) moteur->rendreMono(g + fait, c.numFrames - fait, fs);
        for (int o = 1; o < c.numOutputs; ++o) std::memcpy(c.outputs[o], g, sizeof(float) * (size_t)c.numFrames);
        for (int v = 0; v < 8; ++v) niveaux[v].store(moteur->niveauVoix(v), std::memory_order_relaxed);
    }

private:
    static float lfoHz(float x) { return 0.1f * std::pow(1600.f, x); }
    static float secondes(float x) { return 0.008f * std::pow(2.f, 7.5f * x); }
    static bool inverse(int p) { return p == lyra::STRUCTURE || p == lyra::ET || p == lyra::SELF || p == lyra::TRIANGLE; }

    /** Valeur 0..1 d'un preset vers la valeur du paramètre. Les leviers listent leur position haute (1) en premier. */
    static float versPlugin(int p, float x) {
        if (p >= lyra::SOURCE && p < lyra::STRUCTURE) return x > 0.75f ? 2.f : x > 0.25f ? 0.f : 1.f;
        return inverse(p) ? 1.f - x : x;
    }

    void envoyer() {
        using namespace lyra;
        if (getBool(pCouper)) {
            moteur->couper();
            for (int g = 0; g < 2; ++g) changer(idx[HOLD + g], 0.f);
            if (get(idx[DFB]) > 0.45f) changer(idx[DFB], 0.45f);  // au-delà, le delay sonne tout seul
            changer(pCouper, 0.f);
        }
        const bool learn = getBool(pLearn);
        if (learn != apprentissage) {
            apprentissage = learn;
            if (learn) carte.commencer(); else carte.annuler();
        }
        for (int i = 0; i < NB; ++i) {
            const float x = get(idx[i]);
            float m = x;
            if (i < SHARP) m = mpc::noteToHz(hauteur(i, x) + get(fin[i]) * 0.01f);
            else if (i == PITCH || i == PITCH + 1) m = std::pow(2.f, (x - 0.8f) * 5.f);
            else if (i == VOLUME) m = x * x;
            else if (i >= SOURCE && i < STRUCTURE) m = x < 0.5f ? 0.5f : x < 1.5f ? 0.f : 1.f;
            else if (i == FREQ_A || i == FREQ_B) m = lfoHz(x);
            else if (i == TIME || i == TIME + 1) m = secondes(x);
            else if (inverse(i)) m = 1.f - x;
            moteur->param(i, m);
        }
    }

    void changer(int i, float x) {
        set(i, x);
        notifyHostParameterChanged(i);
    }

    void evenement(const mpc::MidiEvent& e, bool lecture) {
        if (e.isNoteOn()) {
            // En lecture, les notes du séquenceur ne doivent pas prendre la main sur les lumières :
            // celles jouées aux doigts arrivent toujours au début du bloc.
            const bool direct = !lecture || (e.sampleOffset == 0 && precedenteAuDebut);
            precedenteAuDebut = e.sampleOffset == 0;
            if (direct) toucher();
            if (carte.attendu() >= 0) {
                if (carte.apprendre(e.note())) {
                    apprentissage = false;
                    changer(pLearn, 0.f);
                }
                return;
            }
            const int v = carte.capteur(e.note());
            if (v < 0) return;
            frappe[v] = 0.12f + 0.88f * std::pow((float)e.velocity() / 127.f, 0.8f);
            note[v] = e.note();
            moteur->capteur(v, frappe[v]);
        } else if (e.isNoteOff()) {
            for (int v = 0; v < 8; ++v)
                if (note[v] == e.note()) relacher(v);
        } else if (e.status() == 0xA0 && e.size == 3) {
            for (int v = 0; v < 8; ++v)
                if (note[v] == e.data[1]) presser(v, e.data[2]);
        } else if (e.isAftertouch()) {
            for (int v = 0; v < 8; ++v)
                if (note[v] >= 0) presser(v, e.data[1]);
        } else if (e.isAllNotesOff()) {
            for (int v = 0; v < 8; ++v) relacher(v);
        }
    }
    /** Appuyer plus fort après la frappe ouvre davantage la voix. */
    void presser(int v, int p) { moteur->capteur(v, std::max(frappe[v], 0.12f + 0.88f * (float)p / 127.f)); }
    void relacher(int v) {
        note[v] = -1;
        moteur->capteur(v, 0.f);
    }

    static int64_t maintenant() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    void toucher() {
        dernierGeste.store(maintenant(), std::memory_order_relaxed);
        proprietairePads.store(this, std::memory_order_relaxed);
    }

    /**
     * Fil des lumières : pads 1-4 corail, 5-8 bleus, plus vifs quand la voix sonne ; 9-16 éteints.
     * Rien ne dit au plugin quelle piste est à l'écran : il n'éclaire donc que 30 s après le dernier geste sur lui.
     * Ensuite il se tait, et la MPC reprend ses couleurs dès qu'elle redessine ses pads.
     */
    void eclairer() {
        LumierePads led;
        uint8_t vu[16][3];
        int64_t complet = 0, essai = 0;
        while (!fini.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(40));
            const int64_t t = maintenant();
            if (!getBool(pLumiere) || proprietairePads.load() != this || t - dernierGeste.load() > 30000) {
                complet = 0;
                continue;
            }
            if (essai && t < essai) continue;
            if (!led.ouvrir()) {
                essai = t + 5000;
                continue;
            }
            essai = 0;
            if (!led.finir()) continue;
            // La MPC redessine parfois par-dessus : tout est renvoyé deux fois par seconde
            const bool tout = t - complet > 500;
            if (tout) complet = t;
            const int attendu = carte.attendu();
            for (int p = 0; p < 16; ++p) {
                float k = p < 8 ? 0.16f + 0.84f * niveaux[p].load(std::memory_order_relaxed) : 0.f;
                float r = p < 4 ? 127.f : 14.f, v = p < 4 ? 38.f : 62.f, b = p < 4 ? 16.f : 127.f;
                if (attendu >= 0) {  // LEARN : le pad à frapper clignote en blanc, les suivants attendent dans le noir
                    r = v = b = 127.f;
                    k = p == attendu ? (t / 250 % 2 ? 1.f : 0.25f) : p < attendu ? 0.12f : 0.f;
                }
                const uint8_t c[3] = {(uint8_t)(r * k), (uint8_t)(v * k), (uint8_t)(b * k)};
                if (!tout && !std::memcmp(c, vu[p], 3)) continue;
                std::memcpy(vu[p], c, 3);
                if (!led.poser(p, c[0], c[1], c[2])) break;
            }
        }
    }

    std::unique_ptr<lyra::Moteur> moteur{new lyra::Moteur};
    CarteCapteurs carte;
    std::atomic<bool> aEnvoyer{true}, fini{false};
    std::atomic<int64_t> dernierGeste{0};
    std::atomic<float> niveaux[8] = {};
    float frappe[8] = {};
    int note[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
    bool apprentissage = false, precedenteAuDebut = false;
    std::thread fil;
};

}  // namespace

MPC_PLUGIN_ENTRY(Lyra9)
