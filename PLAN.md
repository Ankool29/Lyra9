# Plan de Lyra9

1. 8 voix, capteurs, TUNE, SHARP, FAST, PITCH, HOLD (testée et validée)
2. FM croisée, TOTAL FB, vibrato (validée)
3. Hyper LFO, double delay, distorsion (validée)
4. Imperfections analogiques (souffle, fuites entre voix, dérive), bouton ANALOG (validée)
5. Presets et enregistrement WAV (écrite, à tester sur le téléphone)
6. Plugin MPC One+ : 8 premiers pads comme capteurs, sans note, seuls éclairés (écrit, à tester sur la MPC)

Écran (demande de l'utilisateur, 29/12/2026) : paysage, une seule façade avec toutes les commandes de la machine, mêmes noms et mêmes sens de leviers.
En haut HYPER LFO, MOD DELAY, DISTORTION ; au milieu les voix ; en bas les 8 capteurs. Ajouts hors machine : une barre tout en haut (presets, REC, COUPER), ANALOG, note sous TUNE.
COUPER remet HOLD à zéro, vide le delay et ramène FB sous le seuil d'auto-oscillation.
Choix à valider à l'oreille : LFO 0,1 à 160 Hz, delay 8 ms à 1,45 s, auto-oscillation vers FB 51 %, LINK de A vers B.

## ANALOG (0 à 100 %, effet au carré ; 50 % = dosage visé)
Souffle, voix muettes qui fuient (plus dans l'aigu), diaphonie de hauteur par l'alimentation commune, dérive lente,
niveaux et symétries propres à chaque voix, grain et souffle du delay qui montent avec TIME. COUPER fait taire le fond jusqu'au prochain jeu.
Clics du LFO volontairement absents : le concepteur lui-même les regrette (FAQ).

## Presets et enregistrement
- Le son a été validé par l'utilisateur le 29/12/2026 : ne plus changer les dosages du moteur, ils modifieraient les presets.
- `Presets.kt` : presets d'usine en texte (TUNE en notes MIDI), presets de l'utilisateur dans `presets.txt` (une ligne chacun). Ajouter un réglage : seulement à la fin de `Reglages`.
- `Enregistreur.kt` : la sortie est écrite en float dans le cache, puis convertie (`modele/Wav.kt`) en WAV mono 24 bits 44,1 kHz dans Musique/Lyra9. 20 minutes maximum.

## Plugin MPC
- SDK d'Akai : aucun contrôle des pads. L'éclairage passe par le port MIDI interne « Private » (`mpc/src/pads.h`), identifiant One+ = 0x56.
- Le plugin ne sait pas si sa piste est affichée : il éclaire 30 s après le dernier geste, puis laisse la MPC reprendre ses couleurs.
- Notes : le premier pad frappé fixe le do de base ; LEARN PADS si la disposition des pads n'est pas chromatique.
- Écrans : quatre (VOIX 1-4, VOIX 5-8, LFO FM, EFFETS), dessinés par `mpc/facade.py`. La façade unique a été essayée sur la One+ puis abandonnée : trop serrée.
- Vu sur la One+ : une bande d'images de bouton n'est PAS mise à l'échelle, elle est coupée. La dessiner à la taille exacte de son cadre, même si l'aperçu du SDK l'étire.
- Dans TUI.json, ne jamais mettre `"image": ""` dans un widget Image : la MPC plante. `validate.py` le signale.
- Q-Links : un cran vaut 1/128 de la course, d'où les réglages FINE.

## Faits retenus (manuel V2.1, FAQ de SOMA, essai Sound On Sound)
- Oscillateurs : HEF4093 en trigger de Schmitt, sortie triangle ; SHARP va du triangle au carré.
- Voix 1-2 graves, 3-6 médiums, 7-8 environ deux fois plus haut. Étendue : du très grave (LFO) à plusieurs kHz.
- L'enveloppe agit aussi sur la hauteur et la forme d'onde. Pas de VCA final : jamais de silence total.
- FAST : relâchement court et capteurs moins sensibles, demande un HOLD plus haut. Sinon environ 20 s.
- FM : source par paire (FM / arrêt / LFO). Structure 34>56, 78>12 : deux boucles de 4 voix, ou une boucle des 8.
  En deux boucles, 12 et 34 se modulent l'une l'autre, comme 56 et 78.
- TOTAL FB : la sortie après distorsion remplace le LFO. VIBRATO : un par voix, vitesses différentes.
- Hyper LFO : A et B carrés, ET / OU, LINK = FM douce (sens A vers B selon le manuel, l'inverse selon Sound On Sound).
- Delay : 2 lignes à réinjection croisée (PT2399), modulées par elles-mêmes ou par le LFO (carré = ET, triangle = somme de deux triangles). Auto-oscillation un peu après la moitié de FEEDBACK.
- Ordre : voix, delay, distorsion (DRIVE, MIX), VOL.
- Valeurs de départ utiles : LIRA-8 de Mike Moreno (licence BSD, à citer si du code est repris). Pas de code repris à ce jour.
