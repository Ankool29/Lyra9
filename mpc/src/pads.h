// Lumière des pads. Le SDK d'Akai ne prévoit rien pour cela : on envoie à la surface de contrôle interne le même
// message que la MPC, F0 47 7F <modèle> 65 00 04 <pad> <r> <v> <b> F7, sur son port MIDI « Private » ouvert en partage.
// Idée et méthode d'ouverture du port : Molette (White Ritual, licence MIT). Identifiants des modèles et ordre des pads :
// MPCLiveXplore (TheKikGen). Rien n'est modifié sur la machine ; si le port est absent, il ne se passe rien.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#if defined(__linux__)
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif

/** Octet de modèle d'après /proc/device-tree/compatible, 0 si inconnu. Les noms longs passent avant leurs préfixes. */
inline uint8_t modeleMpc(const char* compatible) {
    static const struct { const char* nom; uint8_t id; } T[] = {
        {"acva2", 0x56},  // One+
        {"acv5s", 0x52},  // X SE
        {"acva", 0x46},   // One
        {"acvb", 0x47},   // Live II
        {"acv8", 0x3B},   // Live
        {"acv5", 0x3A},   // X
        {"acvm", 0x4B},   // Key 61
    };
    for (const auto& t : T)
        if (std::strstr(compatible, t.nom)) return t.id;
    return 0;
}

class LumierePads {
public:
    ~LumierePads() { fermer(); }

    bool ouvrir() {
#if defined(__linux__) && (defined(__arm__) || defined(__aarch64__))
        if (fd >= 0) return true;
        char c[256] = {};
        FILE* f = std::fopen("/proc/device-tree/compatible", "r");
        if (!f) return false;
        const size_t n = std::fread(c, 1, sizeof c - 1, f);
        std::fclose(f);
        for (size_t i = 0; i < n; ++i)
            if (!c[i]) c[i] = ' ';  // liste de chaînes terminées par zéro
        modele = modeleMpc(c);
        if (!modele) return false;
        for (int carte = 0; carte < 4; ++carte)
            for (int appareil = 0; appareil < 4; ++appareil)
                if (ouvrirPrive(carte, appareil)) return true;
#endif
        return false;
    }

    void fermer() {
#if defined(__linux__)
        if (fd >= 0) ::close(fd);
#endif
        fd = -1;
        reste = 0;
    }

    /** Pads 0 à 15, 0 = pad 1 en bas à gauche. Couleurs 0 à 127. Faux si le port ne prend plus rien pour l'instant. */
    bool poser(int pad, uint8_t r, uint8_t v, uint8_t b) {
        message[0] = 0xF0; message[1] = 0x47; message[2] = 0x7F; message[3] = modele;
        message[4] = 0x65; message[5] = 0; message[6] = 4; message[7] = (uint8_t)(pad & 15);
        message[8] = r & 0x7F; message[9] = v & 0x7F; message[10] = b & 0x7F; message[11] = 0xF7;
        reste = 12;
        return finir();
    }
    /** Un message entamé est toujours terminé avant le suivant. */
    bool finir() {
#if defined(__linux__)
        while (reste > 0 && fd >= 0) {
            const ssize_t k = ::write(fd, message + 12 - reste, (size_t)reste);
            if (k <= 0) return false;
            reste -= (int)k;
        }
#endif
        return true;
    }

private:
#if defined(__linux__)
    struct Info {  // struct snd_rawmidi_info du noyau
        unsigned device, subdevice;
        int stream, card;
        unsigned flags;
        unsigned char id[64], name[80], subname[32];
        unsigned count, avail;
        unsigned char reserve[64];
    };
    bool ouvrirPrive(int carte, int appareil) {
        char chemin[48];
        std::snprintf(chemin, sizeof chemin, "/dev/snd/controlC%d", carte);
        const int ctl = ::open(chemin, O_RDWR | O_CLOEXEC);
        if (ctl < 0) return false;
        int nombre = 1;
        for (int s = 0; s < nombre && s < 8 && fd < 0; ++s) {
            Info i;
            std::memset(&i, 0, sizeof i);
            i.device = (unsigned)appareil;
            i.subdevice = (unsigned)s;
            if (::ioctl(ctl, _IOWR('U', 0x41, Info), &i) < 0) break;
            nombre = (int)i.count;
            i.subname[sizeof i.subname - 1] = 0;
            if (!std::strstr((const char*)i.subname, "Private")) continue;
            int voulu = s;
            if (::ioctl(ctl, _IOW('U', 0x42, int), &voulu) < 0) break;
            std::snprintf(chemin, sizeof chemin, "/dev/snd/midiC%dD%d", carte, appareil);
            const int m = ::open(chemin, O_WRONLY | O_APPEND | O_NONBLOCK | O_CLOEXEC);
            if (m < 0) continue;
            // On vérifie qu'on a bien reçu le port demandé
            Info j;
            std::memset(&j, 0, sizeof j);
            if (::ioctl(m, _IOR('W', 0x01, Info), &j) < 0 || (int)j.subdevice != s) ::close(m);
            else fd = m;
        }
        ::close(ctl);
        return fd >= 0;
    }
#endif
    int fd = -1, reste = 0;
    uint8_t modele = 0, message[12] = {};
};
