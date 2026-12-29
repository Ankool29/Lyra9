# Lyra9 pour MPC

Synthé de drones à huit voix pour MPC autonome (MPC OS 3.10.1 ou plus récent), même moteur que l'app Android.
Tout tient sur une façade ; VOIX 1-4, VOIX 5-8 et EFFETS choisissent la zone suivie par les Q-Links.
Les 8 premiers pads sont les 8 capteurs : ils n'ont pas de note, c'est TUNE qui accorde chaque voix.

## Installation
1. Copier le dossier `Ankool29 - VST - Lyra9` dans un dossier `VST2 Plugins` à la racine d'une carte SD ou d'une clé USB.
2. Sur la MPC : Preferences > Enhancements (Beta), activer Enable Enhancements puis External Plugin Support.
3. Ajouter une piste Plugin et choisir Lyra9.

## À savoir
- LEARN (au centre) : frapper les pads 1 à 8 dans l'ordre, si les bons pads ne répondent pas.
- LED : lumière des pads. Akai ne documente pas cette fonction ; aucun fichier de la MPC n'est modifié.
- Le moteur vise une seule instance à la fois sur les MPC 32 bits.
- Plugin non officiel, inspiré du Lyra-8 de SOMA, sans lien avec SOMA ni Akai.

Lumière des pads : méthode de Molette (White Ritual, licence MIT) et tables de MPCLiveXplore (TheKikGen).
