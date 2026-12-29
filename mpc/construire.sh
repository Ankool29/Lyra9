#!/bin/sh
# Construit le plugin avec le SDK officiel d'Akai (MIT) et écrit lyra9-mpc.zip à la racine.
# SDK : dossier donné par $SDK, sinon téléchargé dans mpc/.sdk à une version fixe.
set -e
cd "$(dirname "$0")/.."
REV=0e1866d2bb7d7527b4a1bde532aa754516bd0544
SDK=${SDK:-mpc/.sdk}
case "$SDK" in /*) ;; *) SDK="$PWD/$SDK" ;; esac
[ -d "$SDK" ] || { git clone -q https://github.com/inmusic-software/mpc-plugin-builder-sdk "$SDK"; git -C "$SDK" checkout -q $REV; }
P="$SDK/plugins/Lyra9"
FACADE="$PWD/mpc/facade.py"
rm -rf "$P"; mkdir -p "$P"
cp -r mpc/plugin.json mpc/README.md mpc/src "$P/"
cp app/src/main/cpp/moteur.h app/src/main/cpp/effets.h "$P/src/"
python3 mpc/preparer.py "$P"
cd "$SDK"
[ -f plugins/Lyra9/browser_images/soundsmode.png ] || python3 tools/make_tile.py plugins/Lyra9
# Premier passage : paramètres et fenêtres de réglage du SDK. Puis la façade, et la construction complète.
python3 tools/build.py plugins/Lyra9 --target native >/dev/null
[ -d "$(ls -d plugins/Lyra9/build/*/Plugin\ Skins 2>/dev/null | head -1)" ] || python3 tools/build.py plugins/Lyra9 >/dev/null
python3 "$FACADE" plugins/Lyra9
rm -rf plugins/Lyra9/assets  # images du premier passage
rm -f plugins/Lyra9/build/preview/*
python3 tools/build.py plugins/Lyra9
python3 tools/preview_ui.py plugins/Lyra9
.sdk-tools/host_sim plugins/Lyra9/build/native/lyra9.so test --wav plugins/Lyra9/build/test.wav
cd - >/dev/null
python3 - "$P/build" <<'PY'
import os, sys, zipfile
d = sys.argv[1]
nom = "Ankool29 - VST - Lyra9"
with zipfile.ZipFile("lyra9-mpc.zip", "w", zipfile.ZIP_DEFLATED) as z:
    for r, _, fichiers in os.walk(os.path.join(d, nom)):
        for f in fichiers:
            c = os.path.join(r, f)
            z.write(c, os.path.join("VST2 Plugins", nom, os.path.relpath(c, os.path.join(d, nom))))
PY
