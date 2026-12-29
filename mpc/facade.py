#!/usr/bin/env python3
"""Façade unique du plugin MPC : toutes les commandes sur un écran, comme l'app Android.

Usage : facade.py <projet dans le SDK>, après une première construction. On y reprend les fenêtres de réglage
en grand (double tape) fabriquées par le SDK ; tout le reste est dessiné ici et écrit dans skins/.
"""
import glob, json, math, os, shutil, sys
from PIL import Image, ImageDraw, ImageFont

W, H, S = 1280, 628, 3  # écran, et suréchantillonnage des dessins
FOND, PANNEAU, TRAIT = (28, 27, 32), (42, 41, 48), (92, 89, 99)
CLAIR, GRIS, CORAIL, BLEU = (237, 234, 228), (196, 192, 201), (232, 131, 107), (143, 184, 222)
COULEURS = dict(corail=CORAIL, bleu=BLEU, clair=CLAIR)
IMAGES = 101  # positions d'un bouton rotatif

projet = sys.argv[1]
SDK = os.path.abspath(os.path.join(projet, "../.."))
skins = os.path.join(projet, "skins")
genere = [d for d in glob.glob(os.path.join(projet, "build/* - VST - */Plugin Skins"))][0]
params = json.load(open(os.path.join(projet, "build/params.json")))
params = params["params"] if isinstance(params, dict) else params
INDEX = {p["name"]: i for i, p in enumerate(params)}
shutil.rmtree(skins, ignore_errors=True)
os.makedirs(skins)


def police(taille, gras=False):
    f = [x for x in glob.glob(os.path.join(SDK, "tools/fonts/*.ttf")) if "Titillium" in x]
    choix = [x for x in f if ("SemiBold" if gras else "Regular") in x] or f
    return ImageFont.truetype(choix[0], int(taille * S))


def texte(d, x, y, t, taille, couleur, gras=False, ancre="mm"):
    d.text((x * S, y * S), t, font=police(taille, gras), fill=couleur, anchor=ancre)


def degrade_disque(d, cx, cy, r, haut, bas):
    n = int(r)
    for y in range(-n, n):
        w = math.sqrt(max(0, n * n - y * y))
        q = (y + n) / (2 * n)
        d.line([(cx - w, cy + y), (cx + w, cy + y)], fill=tuple(int(a + (b - a) * q) for a, b in zip(haut, bas)))


# --- Images ---------------------------------------------------------------------------------------------------------
def bande_bouton(nom, couleur, t=92):
    T = t * S
    bande = Image.new("RGBA", (t, t * IMAGES))
    for i in range(IMAGES):
        im = Image.new("RGBA", (T, T))
        d = ImageDraw.Draw(im)
        c, r, v = T / 2, T / 2 - S, i / (IMAGES - 1)

        def pt(x, k):
            a = math.radians(135 + 270 * x)
            return (c + r * k * math.cos(a), c + r * k * math.sin(a))

        for g in range(11):
            d.line([pt(g / 10, .86), pt(g / 10, .99)], fill=couleur if g / 10 <= v + .001 else TRAIT, width=int(2.4 * S))
        degrade_disque(d, c, c, r * .76, (76, 74, 82), (17, 16, 20))
        degrade_disque(d, c, c, r * .56, (247, 242, 232), (189, 181, 166))
        d.line([pt(v, .08), pt(v, .53)], fill=FOND, width=int(4 * S))
        d.line([pt(v, .58), pt(v, .74)], fill=CLAIR, width=int(4 * S))
        bande.paste(im.resize((t, t), Image.LANCZOS), (0, i * t))
    bande.save(os.path.join(skins, nom), optimize=True)


def bande_levier(nom, positions, couleur, w, h, haut_en_premier, repos):
    """Une image par valeur du paramètre. [positions] est écrit de haut en bas ; [repos] : position sans couleur."""
    n = len(positions)
    bande = Image.new("RGBA", (w, h * n))
    larg = max(police(19, True).getlength(t) for t in positions) / S
    corps, ecart = 26, 6
    x = (w - corps - ecart - larg) / 2 + corps / 2
    for valeur in range(n):
        k = valeur if haut_en_premier else n - 1 - valeur
        im = Image.new("RGBA", (w * S, h * S))
        d = ImageDraw.Draw(im)
        degrade_disque(d, x * S, h / 2 * S, corps / 2 * S, (201, 198, 206), (106, 103, 113))
        r = corps * .3
        d.ellipse([(x - r) * S, (h / 2 - r) * S, (x + r) * S, (h / 2 + r) * S], fill=(23, 22, 26))
        portee = min(h / 2 - 10, 34)
        y = h / 2 + (2 * k / (n - 1) - 1) * portee
        d.line([(x * S, h / 2 * S), (x * S, y * S)], fill=(155, 152, 163), width=8 * S)
        degrade_disque(d, x * S, y * S, 8.5 * S, (255, 255, 255), (166, 163, 173))
        for i, t in enumerate(positions):
            ty = h / 2 + (2 * i / (n - 1) - 1) * portee
            actif = i == k
            texte(d, x + corps / 2 + ecart, ty, t, 19, (CLAIR if i == repos else couleur) if actif else (150, 146, 156), actif, "lm")
        bande.paste(im.resize((w, h), Image.LANCZOS), (0, valeur * h))
    bande.save(os.path.join(skins, nom), optimize=True)


def bande_couper(nom, t=62):
    bande = Image.new("RGBA", (t, t * 2))
    for i in range(2):
        im = Image.new("RGBA", (t * S, t * S))
        d = ImageDraw.Draw(im)
        c = t * S / 2
        degrade_disque(d, c, c, c * .95, (76, 74, 82), (17, 16, 20))
        d.ellipse([c * .24, c * .24, c * 1.76, c * 1.76], fill=(230, 100, 75) if i else (181, 69, 47))
        u = c / 20
        d.polygon([(c + a * u, c + b * u) for a, b in [(-9, -3), (-5.5, -3), (-1, -7), (-1, 7), (-5.5, 3), (-9, 3)]], fill=CLAIR)
        for q in (1, -1):
            d.line([(c + 2 * u, c - 3.5 * u * q), (c + 9 * u, c + 3.5 * u * q)], fill=CLAIR, width=int(2 * u))
        bande.paste(im.resize((t, t), Image.LANCZOS), (0, i * t))
    bande.save(os.path.join(skins, nom), optimize=True)


# --- Briques du format d'écran de la MPC (docs/ui-reference.md du SDK) --------------------------------------------------
def rect(*r):
    return " ".join("%g" % v for v in r)


def entree(nom, type_, data, r, poignee=None, focus="No", visible="Always"):
    return {"version": 2, "componentData": {"version": 1, "name": nom, "type": type_, "data": data},
            "handle remapping": {"version": 1, "map": [{"key": "Data", "value": poignee}] if poignee else []},
            "bounds": {"version": 1, "acceptsHWFocus": focus, "showWhenDataModelInvalid": "Hide" if poignee else "Show",
                       "whenVisible": visible, "boundsType": "Absolute", "bounds": rect(*r)}}


def composant(actions, enfants, fond="00000000"):
    c = {"version": 1, "colour": fond, "image": ""}
    return {"version": 2, "actions": [{"version": 1, "onAction": a, "handler": h, "handleName": "Data", "additionalData": x} for a, h, x in actions],
            "backgroundData": {"version": 1, "focussed": c, "unfocussed": dict(c)}, "ignoreMousePresses": False,
            "disableCoarseDataWheel": False, "componentsData": enfants}


def valeur(taille=22.0):
    return {"version": 1, "textStyle": {"version": 1, "font": {"version": 1, "name": "Titillium Web", "style": "SemiBold", "height": taille},
                                        "colour": "ffedeae4", "justification": "horizontallyCentred verticallyCentred", "case": "Original"},
            "type": "Value", "handleName": "Data"}


def cadre_focus(w, h):
    return entree("focus", "Focus", {"version": 1, "backgroundColour": "14ffffff", "outlineColour": "ffedeae4", "backgroundInset": 1.0, "outlineThickness": 1.0},
                  (0, 0, w, h), visible="WhenFocussed")


Q = ("Mouse Down", "Q-Link", "")
definitions, sur_page, zones = {}, [], {}
fond = Image.new("RGB", (W * S, H * S))
df = ImageDraw.Draw(fond)
for y in range(H * S):
    q = y / (H * S)
    df.line([(0, y), (W * S, y)], fill=tuple(int(a + (b - a) * q) for a, b in zip(PANNEAU, FOND)))

ETIQ = 26  # hauteur du nom au-dessus d'une commande


def poser(param, type_, r):
    sur_page.append(entree(param, type_, {"version": 1, "handleName": "Data"}, r, "Parameter %d" % INDEX[param], focus="Yes"))
    zones[param] = r


def rotatif(param, titre, x, y, w, t, couleur, note=False, marge=0):
    x, y, w = int(x), int(y), int(w)
    """[note] : la valeur reste affichée dessous. Sinon elle remplace le nom tant que la commande est choisie."""
    h = ETIQ + 2 * marge + t + (28 if note else 0)
    type_ = "rot_%s_%d_%d_%d%s" % (couleur, w, t, marge, "_n" if note else "")
    if type_ not in definitions:
        e = [cadre_focus(w, h),
             entree("bouton", "Knob", {"version": 3, "knobType": "FilmStrip", "filmStrip": "bouton_%s.png" % couleur, "numFrames": IMAGES,
                                       "invert": False, "dragOrientation": "Vertical", "handleName": "Data"}, ((w - t) / 2, ETIQ + marge, t, t))]
        if note:
            e.append(entree("note", "Label", valeur(24.0), (0, ETIQ + t - 2, w, 30)))
        else:
            e.append(entree("cache", "Image", {"version": 2, "imageType": "Regular", "colour": "ff34323b", "image": "Invalid"}, (1, 1, w - 2, ETIQ - 2), visible="WhenFocussed"))
            e.append(entree("valeur", "Label", valeur(), (0, 0, w, ETIQ), visible="WhenFocussed"))
        definitions[type_] = composant([Q, ("Double Click", "Show Overlay", "knob overlay"), ("Enter Pressed", "Show Overlay", "knob overlay")], e)
    texte(df, x + w / 2, y + ETIQ / 2, titre, 21, GRIS)
    poser(param, type_, (x, y, w, h))


def levier(param, titre, positions, x, y, w, t, couleur, haut_en_premier=True, repos=-1):
    x, y, w = int(x), int(y), int(w)
    n = len(positions)
    cle = "%s_%s_%d_%d" % ("".join(c for c in "".join(positions).lower() if c.isalnum()), couleur, w, t)
    type_, img = "lev_" + cle, "levier_%s.png" % cle
    h = ETIQ + t
    if type_ not in definitions:
        bande_levier(img, positions, COULEURS[couleur], w, t, haut_en_premier, repos)
        dessin = entree("levier", "Image", {"version": 2, "imageType": "FilmStrip", "colour": "0", "image": img, "numFrames": n, "handleName": "Data"}, (0, ETIQ, w, t))
        touches = []
        for i in range(n if n > 2 else 0):  # deux positions : toute la commande bascule, voir l'action ci-dessous
            touches.append(entree("position %d" % i, "Button", {"version": 2, "onImage": "hit_area.png", "offImage": "hit_area.png", "buttonId": i,
                                                                "numButtonsInGroup": n, "handleName": "Data", "gestureBehaviour": "Instant"},
                                  (0, ETIQ + i * t / n, w, t / n)))
        actions = [Q] + ([("Mouse Down", "Toggle Switch", "")] if n == 2 else []) + [("Enter Pressed", "Show Overlay", "knob overlay")]
        definitions[type_] = composant(actions, [cadre_focus(w, h), dessin] + touches)
    texte(df, x + w / 2, y + ETIQ / 2, titre, 21, GRIS)
    poser(param, type_, (x, y, w, h))


def section(x, y, w, h, couleur, titre=None):
    df.rounded_rectangle([x * S, y * S, (x + w) * S, (y + h) * S], 10 * S, outline=couleur, width=int(1.6 * S))
    if titre:
        texte(df, x + w / 2, y + 15, titre, 20, CLAIR, True)


# --- Disposition : la même que l'app ------------------------------------------------------------------------------------
for c in COULEURS:
    bande_bouton("bouton_%s.png" % c, COULEURS[c])
bande_couper("couper.png")
shutil.copy(os.path.join(genere, "hit_area.png"), skins)

ON = ["oui", "non"]
C, T1 = 77, 68  # largeur d'une colonne et taille des boutons du bandeau
section(6, 4, 4 * C + 4, 126, TRAIT, "HYPER LFO")
section(18 + 4 * C, 4, 8 * C + 4, 126, TRAIT, "MOD DELAY")
section(30 + 12 * C, 4, 4 * C + 4, 126, TRAIT, "DISTORTION")
colonne = lambda i: 8 + i * C + (0 if i < 4 else 12 if i < 12 else 24)
Y = 29
rotatif("FREQ A", "FREQ A", colonne(0), Y, C, T1, "clair")
rotatif("FREQ B", "FREQ B", colonne(1), Y, C, T1, "clair")
levier("LFO MODE", "MODE", ["AND", "OR"], colonne(2), Y, C, T1, "clair")
levier("LINK", "LINK", ON, colonne(3), Y, C, T1, "clair", False)
rotatif("TIME 1", "TIME 1", colonne(4), Y, C, T1, "clair")
rotatif("DELAY MOD 1", "MOD 1", colonne(5), Y, C, T1, "clair")
rotatif("TIME 2", "TIME 2", colonne(6), Y, C, T1, "clair")
rotatif("DELAY MOD 2", "MOD 2", colonne(7), Y, C, T1, "clair")
levier("DELAY SRC", "SOURCE", ["SELF", "LFO"], colonne(8), Y, C, T1, "clair")
levier("ONDE", "ONDE", ["TRI", "SQR"], colonne(9), Y, C, T1, "clair")
rotatif("FEEDBACK", "FB", colonne(10), Y, C, T1, "clair")
rotatif("DELAY MIX", "MIX", colonne(11), Y, C, T1, "clair")
rotatif("DRIVE", "DRIVE", colonne(12), Y, C, T1, "clair")
rotatif("DISTO MIX", "MIX", colonne(13), Y, C, T1, "clair")
rotatif("VOL", "VOL", colonne(14), Y, C, T1, "clair")
rotatif("ANALOG", "ANALOG", colonne(15), Y, C, T1, "clair")

LG, CENTRE = 560, 128  # largeur d'un groupe et de la colonne centrale
for g, (x0, coul) in enumerate([(6, "corail"), (W - 6 - LG, "bleu")]):
    section(x0, 138, LG, 484, tuple(int(v * .6) for v in COULEURS[coul]))
    c8, y1 = (LG - 8) / 8, 144
    rang = "5-8" if g else "1-4"
    for q in range(2):
        p = 2 * g + q
        paire = "%d-%d" % (2 * p + 1, 2 * p + 2)
        x = x0 + 4 + q * 5 * c8
        levier("SOURCE " + paire, "SRC", ["FM", "off", "LFO"], x, y1, c8, 144, coul, repos=1)
        rotatif("MOD " + paire, "MOD", x + c8, y1, c8, 67, coul, marge=38)
        rotatif("SHARP " + paire, "SHARP", x + 2 * c8, y1, c8, 67, coul, marge=38)
    rotatif("HOLD " + rang, "HOLD", x0 + 4 + 3 * c8, y1, c8, 67, coul, marge=38)
    rotatif("PITCH " + rang, "PITCH", x0 + 4 + 4 * c8, y1, c8, 67, coul, marge=38)
    c6, y2 = (LG - 8) / 6, 324
    for q in range(2):
        for k in range(2):
            v = 4 * g + 2 * q + k + 1
            x = x0 + 4 + (3 * q + 2 * k) * c6
            rotatif("TUNE %d" % v, "TUNE %d" % v, x, y2, c6, 92, coul, True)
            rotatif("FINE %d" % v, "FINE %d" % v, x, y2 + 160, c6, 60, coul, True)
        p = 2 * g + q
        paire = "%d-%d" % (2 * p + 1, 2 * p + 2)
        levier("FAST " + paire, "FAST " + paire, ["long", "court"], x0 + 4 + (3 * q + 1) * c6, y2, c6, 92, coul, repos=0)

xc = (W - CENTRE) / 2
levier("TOTAL FB", "TOTAL FB", ON, xc, 140, CENTRE, 56, "corail", False, 1)
levier("STRUCTURE", "34>56  78>12", ["1 boucle", "2 boucles"], xc, 224, CENTRE, 56, "corail", repos=1)
levier("VIBRATO", "VIBRATO", ON, xc, 308, CENTRE, 56, "corail", False, 1)
definitions["couper"] = composant([("Mouse Down", "Toggle Switch", "")], [
    cadre_focus(CENTRE, ETIQ + 62),
    entree("poussoir", "Image", {"version": 2, "imageType": "FilmStrip", "colour": "0", "image": "couper.png", "numFrames": 2, "handleName": "Data"}, ((CENTRE - 62) / 2, ETIQ, 62, 62))])
texte(df, W / 2, 392 + ETIQ / 2, "COUPER", 21, GRIS)
poser("COUPER", "couper", (xc, 392, CENTRE, ETIQ + 62))
levier("PADS LED", "LED", ON, xc, 484, CENTRE / 2, 56, "clair", False)
levier("LEARN PADS", "LEARN", ["off", "1-8"], xc + CENTRE / 2, 484, CENTRE / 2, 56, "clair", repos=0)
texte(df, W / 2, 586, "LEARN : frapper", 19, GRIS)
texte(df, W / 2, 606, "les pads 1 à 8", 19, GRIS)

fond.resize((W, H), Image.LANCZOS).save(os.path.join(skins, "facade.png"), optimize=True)


# --- Trois touches F, une seule façade : seule change la zone suivie par les Q-Links ---------------------------------------
def voix(r, a, b, d):
    return [["TUNE %d" % (d + i) for i in range(4)], ["FINE %d" % (d + i) for i in range(4)],
            ["SOURCE " + a, "MOD " + a, "SHARP " + a, "HOLD " + r], ["PITCH " + r, "SOURCE " + b, "MOD " + b, "SHARP " + b]]


onglets = [("VOIX 1-4", voix("1-4", "1-2", "3-4", 1)), ("VOIX 5-8", voix("5-8", "5-6", "7-8", 5)),
           ("EFFETS", [["FREQ A", "FREQ B", "LFO MODE", "LINK"], ["TIME 1", "DELAY MOD 1", "TIME 2", "DELAY MOD 2"],
                       ["DELAY SRC", "ONDE", "FEEDBACK", "DELAY MIX"], ["DRIVE", "DISTO MIX", "VOL", "ANALOG"]])]


def englober(noms):
    r = [zones[n] for n in noms]
    x, y = min(a[0] for a in r), min(a[1] for a in r)
    return rect(x, y, max(a[0] + a[2] for a in r) - x, max(a[1] + a[3] for a in r) - y)


class Paires(list):
    """Objet JSON gardé tel quel : les fenêtres du SDK ont une clé « version » en double, voulue par la MPC."""


def ecrire(o):
    if isinstance(o, Paires):
        return "{" + ",".join(json.dumps(k) + ":" + ecrire(v) for k, v in o) + "}"
    if isinstance(o, dict):
        return "{" + ",".join(json.dumps(k) + ":" + ecrire(v) for k, v in o.items()) + "}"
    if isinstance(o, list):
        return "[" + ",".join(map(ecrire, o)) + "]"
    return json.dumps(o, ensure_ascii=False)


brut = dict(json.load(open(os.path.join(genere, "TUI.json"), encoding="utf8"), object_pairs_hook=Paires))
page = dict(brut["pageData"])
fenetres = [d for d in dict(page["componentDefinitions"])["localComponentDefinitions"] if "overlay" in dict(d)["key"]]
assert any(dict(d)["key"] == "knob overlay" for d in fenetres)
image_fond = entree("facade", "Image", {"version": 2, "imageType": "Regular", "colour": "ff1c1b20", "image": "facade.png"}, (0, 0, W, H))
tabs = [{"version": 1, "tabName": n, "fnKeyIndex": i, "fnKeySubIndex": 0,
         "componentDefinition": composant([], [image_fond] + sur_page, "ff1c1b20"),
         "qlinkBoundsData": [englober(c) for c in cols]} for i, (n, cols) in enumerate(onglets)]
sortie = ecrire({"pageData": {"version": 1,
                              "componentDefinitions": {"version": 2, "importFiles": [],
                                                       "localComponentDefinitions": fenetres + [{"key": k, "value": v} for k, v in definitions.items()]},
                              "replacementStrings": page["replacementStrings"], "info": page["info"], "tabs": tabs}})
open(os.path.join(skins, "TUI.json"), "w", encoding="utf8").write(sortie)
for f in os.listdir(genere):  # images dont se servent les fenêtres reprises
    if f.endswith(".png") and '"%s"' % f in sortie:
        shutil.copy(os.path.join(genere, f), skins)

ql = lambda cols: {"Q-Link %d" % (13 + c - 4 * r): INDEX[cols[c][r]] for c in range(4) for r in range(4)}
ordre = lambda m: {k: m[k] for k in ("Q-Link %d" % i for i in range(1, 17))}
json.dump({"version": 4, "info": {"version": 1, "type": "CompleteDescription"},
           "Screen Mode Q-Links": {"version": 4, "map": [{"Tab": i + 1, "SubTab": 1, "Bank Direction": "Column", "Q-Links": ordre(ql(c))}
                                                         for i, (_, c) in enumerate(onglets)]},
           "Program Mode Q-Links": ordre(ql([["HOLD 1-4", "HOLD 5-8", "PITCH 1-4", "PITCH 5-8"], ["MOD " + p for p in ("1-2", "3-4", "5-6", "7-8")],
                                            ["TIME 1", "TIME 2", "FEEDBACK", "DELAY MIX"], ["DRIVE", "DISTO MIX", "VOL", "ANALOG"]]))},
          open(os.path.join(skins, "Q-Links.json"), "w"), indent=1)
manque = set(INDEX) - set(zones)
assert not manque, "absents de la façade : %s" % manque
print("façade : %d commandes, %d composants" % (len(zones), len(definitions)))
