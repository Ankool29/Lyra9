#!/usr/bin/env python3
"""Fabrique ce que le plugin partage avec l'app : presets (depuis Presets.kt), écrans (ui.json) et bouton ivoire."""
import json, math, os, re, sys, unicodedata
from PIL import Image, ImageDraw

ICI = os.path.dirname(os.path.abspath(__file__))
KT = os.path.join(ICI, "../app/src/main/java/com/ankool29/lyra9/Presets.kt")

IDS = dict(TUNE=0, SHARP=8, FAST=12, PITCH=16, HOLD=18, MOD=21, SOURCE=25, STRUCTURE=29, VIBRATO=30, TOTALFB=31, FREQA=32,
           FREQB=33, ET=34, LINK=35, TIME=36, DMOD=38, SELF=40, TRIANGLE=41, DFB=42, DMIX=43, DRIVE=44, XMIX=45, ANALOG=46)


def tune(v, midi):
    b, h = (-4, 93) if v < 2 else (8, 109) if v < 6 else (20, 117)
    return min(1, max(0, (midi - b) / (h - b))) ** (1 / 0.6)


def presets(sortie):
    depart = [tune(v, m) for v, m in enumerate([38, 45, 50, 53, 57, 60, 64, 69])]
    depart += [.25] * 4 + [0] * 4 + [.8] * 2 + [0] * 2 + [.8] + [.35] * 4 + [0] * 4 + [0, 0, 0, .35, .45, 0, 0, .55, .7, .1, .1, 0, 1, .35, .3, .3, 0, .5]
    assert len(depart) == 47
    lignes = []
    for nom, texte in re.findall(r'usine\("([^"]+)", "([^"]*)"\)', open(KT, encoding="utf8").read()):
        v = list(depart)
        for mot in texte.split():
            cle, liste = mot.split("=")
            for k, x in enumerate(liste.split(",")):
                v[IDS[cle] + k] = tune(k, float(x)) if cle == "TUNE" else float(x)
        nom = unicodedata.normalize("NFD", nom).encode("ascii", "ignore").decode()  # sans accents : écran de la MPC
        lignes.append('    {"%s", {%s}},' % (nom, ", ".join("%.6ff" % x for x in v)))
    assert len(lignes) >= 8
    with open(os.path.join(sortie, "src/presets.inc"), "w", encoding="utf8") as f:
        f.write("// Fabriqué par preparer.py depuis Presets.kt\nstatic const PresetUsine presetsUsine[] = {\n" + "\n".join(lignes) + "\n};\n")


def bouton(sortie, images=101, t=108):
    """Même potentiomètre que l'app : graduations, jupe sombre, capuchon ivoire."""
    s = 3
    T = t * s
    bande = Image.new("RGBA", (t, t * images))
    for i in range(images):
        im = Image.new("RGBA", (T, T))
        d = ImageDraw.Draw(im)
        c, r, v = T / 2, T / 2 - s, i / (images - 1)

        def pt(x, k):
            a = math.radians(135 + 270 * x)
            return (c + r * k * math.cos(a), c + r * k * math.sin(a))

        for g in range(11):
            d.line([pt(g / 10, .85), pt(g / 10, .99)], fill=(232, 131, 107) if g / 10 <= v + .001 else (92, 89, 99), width=int(2.6 * s))

        def disque(k, haut, bas, dy=0):
            n = int(r * k)
            for y in range(-n, n):
                q = (y + n) / (2 * n)
                w = math.sqrt(max(0, n * n - y * y))
                d.line([(c - w, c + y + dy), (c + w, c + y + dy)], fill=tuple(int(a + (b - a) * q) for a, b in zip(haut, bas)))

        disque(.75, (76, 74, 82), (17, 16, 20))
        disque(.55, (247, 242, 232), (189, 181, 166))
        d.line([pt(v, .08), pt(v, .52)], fill=(28, 27, 32), width=int(4.5 * s))
        d.line([pt(v, .57), pt(v, .73)], fill=(237, 234, 228), width=int(4.5 * s))
        bande.paste(im.resize((t, t), Image.LANCZOS), (0, i * t))
    os.makedirs(os.path.join(sortie, "assets"), exist_ok=True)
    bande.save(os.path.join(sortie, "assets/bouton.png"), optimize=True)
    return images


def ecrans(sortie, images):
    P = ["1-2", "3-4", "5-6", "7-8"]
    k = lambda n, **o: dict(param=n, widget="knob", **o)
    s = lambda n: dict(param=n, widget="switch")
    pages = {  # chaque colonne est un groupe de Q-Links
        "VOIX": [[k("TUNE %d" % (i + 1)) for i in range(4)], [k("TUNE %d" % (i + 5)) for i in range(4)],
                 [k("FINE %d" % (i + 1), polarity="bipolar") for i in range(4)], [k("FINE %d" % (i + 5), polarity="bipolar") for i in range(4)]],
        "TIMBRE": [[k("SHARP " + p) for p in P], [s("FAST " + p) for p in P],
                   [k("HOLD 1-4"), k("PITCH 1-4"), k("HOLD 5-8"), k("PITCH 5-8")], [k("VOL"), k("ANALOG"), s("VIBRATO"), s("COUPER")]],
        "FM": [[k("MOD " + p) for p in P], [s("SOURCE " + p) for p in P],
               [s("TOTAL FB"), s("STRUCTURE"), "empty", "empty"], [k("FREQ A"), k("FREQ B"), s("LFO MODE"), s("LINK")]],
        "EFFETS": [[k("TIME 1"), k("DELAY MOD 1"), k("TIME 2"), k("DELAY MOD 2")], [k("FEEDBACK"), k("DELAY MIX"), s("DELAY SRC"), s("ONDE")],
                   [k("DRIVE"), k("DISTO MIX"), "empty", "empty"], [s("PADS LED"), s("LEARN PADS"), "empty", "empty"]],
    }
    ui = dict(kit=dict(theme="amber", accent="ffe8836b"), qlinkGroups="columns", knobImage="bouton.png", knobFrames=images,
              style=dict(background="ff1c1b20", accent="ffe8836b", text="ffedeae4", muted="ffb9b5be"),
              pages=[dict(name=n, controls=[c[r] for r in range(4) for c in cols]) for n, cols in pages.items()])
    json.dump(ui, open(os.path.join(sortie, "ui.json"), "w"), indent=1)


if __name__ == "__main__":
    d = sys.argv[1]
    presets(d)
    ecrans(d, bouton(d))
