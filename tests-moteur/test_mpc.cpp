// Pads du plugin MPC : quelle note touche quel capteur, et identifiant de chaque modèle.
#include <cstdio>
#include <initializer_list>

#include "../mpc/src/capteurs.h"
#include "../mpc/src/pads.h"

static int echecs = 0;
static void verifier(bool ok, const char* nom) {
    std::printf("%s %s\n", ok ? "ok   " : "ÉCHEC", nom);
    if (!ok) ++echecs;
}

int main() {
    for (int depart : {36, 0, 60}) {
        CarteCapteurs c;
        bool ok = true;
        for (int i = 0; i < 16; ++i) ok &= c.capteur(depart + i) == (i < 8 ? i : -1);
        for (int i = 0; i < 16; ++i) ok &= c.capteur(depart + 16 + i) == (i < 8 ? i : -1);  // banque suivante
        verifier(ok, "pads 1 à 8 seulement, deux banques");
    }
    {
        CarteCapteurs c;
        c.capteur(48);  // premier appui sur le pad 13, puis sur le pad 1
        c.capteur(36);
        verifier(c.capteur(36) == 0 && c.capteur(43) == 7 && c.capteur(48) == -1, "premier appui sur un autre pad");
    }
    {
        CarteCapteurs c, d;
        const int gamme[8] = {72, 74, 76, 77, 79, 81, 83, 84};
        c.commencer();
        bool fini = false;
        for (int n : gamme) {
            fini = c.apprendre(n);
            c.apprendre(n);  // double frappe sans effet
        }
        (void)fini;
        bool ok = c.attendu() < 0;
        uint8_t o[10];
        c.ecrire(o);
        d.lire(o);
        for (int i = 0; i < 8; ++i) ok &= d.capteur(gamme[i]) == i;
        verifier(ok && d.capteur(73) == -1, "LEARN, puis projet rechargé");
    }
    verifier(modeleMpc("inmusic,acva2 rockchip,rk3288") == 0x56, "MPC One+");
    verifier(modeleMpc("inmusic,acva rockchip,rk3288") == 0x46 && modeleMpc("inmusic,acv5s x") == 0x52 && modeleMpc("pc") == 0, "autres modèles");
    return echecs ? 1 : 0;
}
