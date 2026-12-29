# Lyra9

Synthé de drones Android inspiré du Lyra-8 de SOMA, pour l'usage personnel de l'utilisateur.
Il n'a que son téléphone (Samsung Galaxy S25 Ultra) : tout est construit par GitHub Actions.

## Technique
- Moteur C++ dans `app/src/main/cpp/moteur.h` (voix, FM) et `effets.h` (LFO, delay, distorsion), sans dépendance ; sortie Oboe et JNI dans `jni.cpp`.
  Fil audio : aucun verrou, aucune allocation. Suréchantillonnage x4.
- Interface Kotlin + Compose, en paysage : `ui/Instrument.kt` (façade), `ui/Commandes.kt` (boutons), `ui/Capteurs.kt`.
- `ui/Barre.kt` (presets, REC, COUPER et leurs panneaux), `Presets.kt`, `Enregistreur.kt`, `modele/Wav.kt`.
- `modele/Reglages.kt` : réglages 0..1, conversions et numéros, identiques à l'enum Param de `moteur.h`.
- Tests : `tests-moteur/lancer.sh` (g++), `ReglagesTest`, `CaptureTest` (dessine l'écran dans `app/build/captures/ecran.png`, artefact « rapports-tests »).
- APK : https://github.com/Ankool29/Lyra9/releases/download/latest/lyra9.apk
- Ne jamais changer `app/debug.keystore`.
- Plugin MPC dans `mpc/` (SDK officiel d'Akai, `mpc/construire.sh`, sortie `lyra9-mpc.zip`) :
  https://github.com/Ankool29/Lyra9/releases/download/latest/lyra9-mpc.zip
  Il partage `moteur.h`, `effets.h` et les presets de `Presets.kt`. Ne jamais changer son `uid`, l'ordre ni les identifiants des paramètres : ajouter à la fin.
  Le moteur doit rester léger (MPC One+ : Cortex-A17 32 bits) : réglages par blocs de 16, vecteurs, pas de fonction lente par échantillon.

## Règles
- Textes et commentaires en français ; noms des commandes comme sur l'instrument (TUNE, SHARP, HOLD…).
- Dessins originaux, sans logo ni nom de marque.
- Dire à l'utilisateur que rien n'est testé sur un vrai téléphone par Claude.
- Étapes et faits techniques sur l'original : `PLAN.md`.
