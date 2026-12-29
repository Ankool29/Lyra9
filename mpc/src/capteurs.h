// Quelle note MIDI touche quel capteur. Les notes n'ont pas de hauteur ici : elles désignent seulement un pad.
#pragma once
#include <atomic>
#include <cstdint>

class CarteCapteurs {
public:
    /** Capteur 0 à 7, ou -1. La première note reçue fixe le do du pad 1 ; ensuite, seuls les 8 premiers pads de chaque banque jouent. */
    int capteur(int note) {
        if (apprise.load(std::memory_order_relaxed)) {
            for (int i = 0; i < 8; ++i)
                if (notes[i].load(std::memory_order_relaxed) == note) return i;
            return -1;
        }
        const int b = base.load(std::memory_order_relaxed);
        if (b < 0 || note < b) base.store(note / 12 * 12, std::memory_order_relaxed);
        const int pad = (note - base.load(std::memory_order_relaxed)) % 16;
        return pad < 8 ? pad : -1;
    }

    // LEARN : on frappe les pads 1 à 8 dans l'ordre, quelle que soit leur note
    void commencer() { rang = 0; }
    void annuler() { rang = -1; }
    int attendu() const { return rang; }
    /** Vrai quand les huit pads sont appris. */
    bool apprendre(int note) {
        for (int i = 0; i < rang; ++i)
            if (provisoire[i] == note) return false;  // rebond ou pad déjà donné
        if (rang < 0) return false;
        provisoire[rang++] = (uint8_t)note;
        if (rang < 8) return false;
        for (int i = 0; i < 8; ++i) notes[i].store(provisoire[i], std::memory_order_relaxed);
        apprise.store(true);
        rang = -1;
        return true;
    }

    void ecrire(uint8_t* o) const {  // 10 octets
        o[0] = apprise.load() ? 1 : 0;
        o[1] = (uint8_t)(base.load() + 1);
        for (int i = 0; i < 8; ++i) o[2 + i] = notes[i].load();
    }
    void lire(const uint8_t* o) {
        for (int i = 0; i < 8; ++i) notes[i].store(o[2 + i] & 127);
        base.store((int)o[1] - 1);
        apprise.store(o[0] == 1);
    }

private:
    std::atomic<bool> apprise{false};
    std::atomic<int> base{-1};
    std::atomic<uint8_t> notes[8] = {};
    uint8_t provisoire[8] = {};
    std::atomic<int> rang{-1};
};
