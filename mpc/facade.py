#!/usr/bin/env python3
"""Écrans du plugin MPC : quatre façades dessinées, avec les commandes et les couleurs de l'app Android.

Usage : facade.py <projet dans le SDK>, après une première construction. On y reprend les fenêtres de réglage
en grand (double tape) fabriquées par le SDK ; tout le reste est dessiné ici et écrit dans skins/.
"""
import glob, json, math, os, shutil, sys
from PIL import Image, ImageDraw, ImageFont

W, H, S = 1280, 628, 3  # écran, et suréchantillonnage des dessins
FOND, PANNEAU, TRAIT = (28, 27, 32), (42, 41, 48), (92, 89, 99)
CLAIR, GRIS, CORAIL, BLEU = (237, 234, 228), (196, 192, 201), (232, 131, 107), (143, 184, 222)
COULEURS = dict(corail=CORAIL, bleu=BLEU, clair=CLAIR)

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
def bande_bouton(nom_couleur, t):
    """Dessinée à la taille exacte : la vraie MPC ne met pas les bandes à l'échelle (vu sur une One+), elle les coupe."""
    nom, couleur, T = "bouton_%s_%d.png" % (nom_couleur, t), COULEURS[nom_couleur], t * S
    IMAGES = min(101, 9200 // t)  # hauteur de bande vérifiée sur la machine
    if os.path.exists(os.path.join(skins, nom)):
        return nom, IMAGES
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
    return nom, IMAGES


def bande_levier(nom, positions, couleur, w, h, haut_en_premier, repos):
    """Une image par valeur du paramètre. [positions] est écrit de haut en bas ; [repos] : position sans couleur."""
    n = len(positions)
    bande = Image.new("RGBA", (w, h * n))
    larg = max(police(25, True).getlength(t) for t in positions) / S
    corps, ecart = 36, 8
    x = (w - corps - ecart - larg) / 2 + corps / 2
    for valeur in range(n):
        k = valeur if haut_en_premier else n - 1 - valeur
        im = Image.new("RGBA", (w * S, h * S))
        d = ImageDraw.Draw(im)
        degrade_disque(d, x * S, h / 2 * S, corps / 2 * S, (201, 198, 206), (106, 103, 113))
        r = corps * .3
        d.ellipse([(x - r) * S, (h / 2 - r) * S, (x + r) * S, (h / 2 + r) * S], fill=(23, 22, 26))
        portee = min(h / 2 - 16, 26 * (n - 1) + 14)
        y = h / 2 + (2 * k / (n - 1) - 1) * portee
        d.line([(x * S, h / 2 * S), (x * S, y * S)], fill=(155, 152, 163), width=11 * S)
        degrade_disque(d, x * S, y * S, 12 * S, (255, 255, 255), (166, 163, 173))
        for i, t in enumerate(positions):
            ty = h / 2 + (2 * i / (n - 1) - 1) * portee
            actif = i == k
            texte(d, x + corps / 2 + ecart, ty, t, 25, (CLAIR if i == repos else couleur) if actif else (150, 146, 156), actif, "lm")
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


def valeur(taille=26.0):
    return {"version": 1, "textStyle": {"version": 1, "font": {"version": 1, "name": "Titillium Web", "style": "SemiBold", "height": taille},
                                        "colour": "ffedeae4", "justification": "horizontallyCentred verticallyCentred", "case": "Original"},
            "type": "Value", "handleName": "Data"}


def cadre_focus(w, h):
    return entree("focus", "Focus", {"version": 1, "backgroundColour": "14ffffff", "outlineColour": "ffedeae4", "backgroundInset": 1.0, "outlineThickness": 1.0},
                  (0, 0, w, h), visible="WhenFocussed")


Q = ("Mouse Down", "Q-Link", "")
definitions, ecrans = {}, []
ETIQ = 34  # hauteur du nom au-dessus d'une commande


def nouvel_ecran(nom, qlinks):
    """Ouvre un écran : les commandes posées ensuite y vont. [qlinks] : colonnes de quatre commandes, None = vide."""
    global df, sur_page, zones
    fond = Image.new("RGB", (W * S, H * S))
    df, sur_page, zones = ImageDraw.Draw(fond), [], {}
    for y in range(H * S):
        q = y / (H * S)
        df.line([(0, y), (W * S, y)], fill=tuple(int(a + (b - a) * q) for a, b in zip(PANNEAU, FOND)))
    ecrans.append(dict(nom=nom, qlinks=qlinks, fond=fond, entrees=sur_page, zones=zones))


def poser(param, type_, r):
    sur_page.append(entree(param, type_, {"version": 1, "handleName": "Data"}, r, "Parameter %d" % INDEX[param], focus="Yes"))
    zones[param] = r


def rotatif(param, titre, x, y, w, t, couleur, marge=0):
    """La valeur reste affichée sous le bouton. [marge] centre le bouton en face des leviers plus hauts."""
    h = ETIQ + marge + t + max(marge, 34)
    type_ = "rot_%s_%d_%d_%d" % (couleur, w, t, marge)
    if type_ not in definitions:
        image, n = bande_bouton(couleur, t)
        definitions[type_] = composant([Q, ("Double Click", "Show Overlay", "knob overlay"), ("Enter Pressed", "Show Overlay", "knob overlay")], [
            cadre_focus(w, h),
            entree("bouton", "Knob", {"version": 3, "knobType": "FilmStrip", "filmStrip": image, "numFrames": n,
                                      "invert": False, "dragOrientation": "Vertical", "handleName": "Data"}, ((w - t) // 2, ETIQ + marge, t, t)),
            entree("valeur", "Label", valeur(), (0, ETIQ + marge + t, w, 34))])
    texte(df, x + w / 2, y + ETIQ / 2, titre, 25, GRIS)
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
    texte(df, x + w / 2, y + ETIQ / 2, titre, 25, GRIS)
    poser(param, type_, (x, y, w, h))


def section(x, y, w, h, couleur, titre=None):
    df.rounded_rectangle([x * S, y * S, (x + w) * S, (y + h) * S], 10 * S, outline=couleur, width=int(1.6 * S))
    if titre:
        texte(df, x + w / 2, y + 24, titre, 24, CLAIR, True)


# --- Écrans ---------------------------------------------------------------------------------------------------------------
shutil.copy(os.path.join(genere, "hit_area.png"), skins)
bande_couper("couper.png", 104)
ON = ["oui", "non"]


def couper(x, y, w):
    h = ETIQ + 104
    definitions["couper_%d" % w] = composant([("Mouse Down", "Toggle Switch", "")], [
        cadre_focus(w, h),
        entree("poussoir", "Image", {"version": 2, "imageType": "FilmStrip", "colour": "0", "image": "couper.png", "numFrames": 2, "handleName": "Data"}, ((w - 104) // 2, ETIQ, 104, 104))])
    texte(df, x + w / 2, y + ETIQ / 2, "COUPER", 25, GRIS)
    poser("COUPER", "couper_%d" % w, (x, y, w, h))


# Deux écrans de voix. Colonnes de Q-Links : voix 1 et 2, voix 3 et 4, MOD-SHARP-HOLD-PITCH, MOD-SHARP
for g, coul in enumerate(("corail", "bleu")):
    v0, rang = 4 * g + 1, "5-8" if g else "1-4"
    a, b = ("5-6", "7-8") if g else ("1-2", "3-4")
    nouvel_ecran("VOIX " + rang, [["TUNE %d" % v0, "FINE %d" % v0, "TUNE %d" % (v0 + 1), "FINE %d" % (v0 + 1)],
                                  ["TUNE %d" % (v0 + 2), "FINE %d" % (v0 + 2), "TUNE %d" % (v0 + 3), "FINE %d" % (v0 + 3)],
                                  ["MOD " + a, "SHARP " + a, "HOLD " + rang, "PITCH " + rang], ["MOD " + b, "SHARP " + b, None, None]])
    sombre = tuple(int(v * .6) for v in COULEURS[coul])
    for k in range(4):
        x = 8 + k * 284
        section(x, 12, 276, 248, sombre)
        rotatif("TUNE %d" % (v0 + k), "TUNE %d" % (v0 + k), x + 4, 26, 156, 144, coul)
        rotatif("FINE %d" % (v0 + k), "FINE %d" % (v0 + k), x + 162, 26, 110, 104, coul, 20)
    couper(1148, 60, 124)
    c, y = 124, 328
    section(8, 276, 4 * c + 8, 336, sombre, "VOIX " + a)
    section(520, 276, 240, 336, sombre, "VOIX " + rang)
    section(768, 276, 4 * c + 8, 336, sombre, "VOIX " + b)
    for x, paire, ordre_ in ((12, a, (0, 1, 2, 3)), (772, b, (2, 3, 0, 1))):
        levier("SOURCE " + paire, "SOURCE", ["FM", "off", "LFO"], x + ordre_[0] * c, y, c, 180, coul, repos=1)
        levier("FAST " + paire, "FAST", ["long", "court"], x + ordre_[1] * c, y, c, 180, coul, repos=0)
        rotatif("MOD " + paire, "MOD", x + ordre_[2] * c, y, c, 104, coul, 38)
        rotatif("SHARP " + paire, "SHARP", x + ordre_[3] * c, y, c, 104, coul, 38)
    rotatif("HOLD " + rang, "HOLD", 524, y, 116, 104, coul, 38)
    rotatif("PITCH " + rang, "PITCH", 640, y, 116, 104, coul, 38)

nouvel_ecran("LFO FM", [["FREQ A", "FREQ B", "LFO MODE", "LINK"], ["TOTAL FB", "STRUCTURE", "VIBRATO", None]])
c = 204
section(8, 12, 4 * c + 8, 292, TRAIT, "HYPER LFO")
rotatif("FREQ A", "FREQ A", 12, 62, c, 120, "clair", 20)
rotatif("FREQ B", "FREQ B", 12 + c, 62, c, 120, "clair", 20)
levier("LFO MODE", "MODE", ["AND", "OR"], 12 + 2 * c, 62, c, 160, "clair")
levier("LINK", "LINK", ON, 12 + 3 * c, 62, c, 160, "corail", False, 1)
section(8, 320, 4 * c + 8, 292, TRAIT, "MODULATION FM")
levier("TOTAL FB", "TOTAL FB", ON, 12, 370, c, 160, "corail", False, 1)
levier("STRUCTURE", "34>56  78>12", ["1 boucle", "2 boucles"], 12 + c, 370, c, 160, "corail", repos=1)
levier("VIBRATO", "VIBRATO", ON, 12 + 2 * c, 370, c, 160, "corail", False, 1)
couper(12 + 3 * c, 398, c)
section(840, 12, 432, 600, TRAIT, "PADS")
levier("PADS LED", "LUMIÈRE", ON, 852, 62, c, 160, "corail", False, 1)
levier("LEARN PADS", "LEARN", ["off", "pads 1-8"], 852 + c, 62, c, 160, "corail", repos=0)
for k, t in enumerate(["LEARN sert si les mauvais pads", "répondent : mettre sur « pads 1-8 »,", "puis frapper les pads 1 à 8", "dans l'ordre."]):
    texte(df, 1056, 330 + 34 * k, t, 24, GRIS)

nouvel_ecran("EFFETS", [["TIME 1", "DELAY MOD 1", "TIME 2", "DELAY MOD 2"], ["DELAY SRC", "ONDE", "FEEDBACK", "DELAY MIX"], ["DRIVE", "DISTO MIX", "VOL", "ANALOG"]])
c = 157
section(8, 12, 1264, 292, TRAIT, "MOD DELAY")
for k, (n, t) in enumerate([("TIME 1", "TIME 1"), ("DELAY MOD 1", "MOD 1"), ("TIME 2", "TIME 2"), ("DELAY MOD 2", "MOD 2"),
                            ("DELAY SRC", ["SELF", "LFO"]), ("ONDE", ["TRI", "SQR"]), ("FEEDBACK", "FEEDBACK"), ("DELAY MIX", "MIX")]):
    if isinstance(t, list):
        levier(n, "SOURCE" if n == "DELAY SRC" else n, t, 12 + k * c, 62, c, 160, "clair")
    else:
        rotatif(n, t, 12 + k * c, 62, c, 120, "clair", 20)
section(8, 320, 2 * c + 8, 292, TRAIT, "DISTORTION")
rotatif("DRIVE", "DRIVE", 12, 370, c, 120, "clair", 20)
rotatif("DISTO MIX", "MIX", 12 + c, 370, c, 120, "clair", 20)
section(338, 320, 3 * c + 8, 292, TRAIT, "SORTIE")
rotatif("VOL", "VOL", 342, 370, c, 120, "clair", 20)
rotatif("ANALOG", "ANALOG", 342 + c, 370, c, 120, "clair", 20)
couper(342 + 2 * c, 398, c)


def englober(zones, noms):
    r = [zones[n] for n in noms if n]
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
tabs = []
for i, e in enumerate(ecrans):
    image = "ecran%d.png" % (i + 1)
    e["fond"].resize((W, H), Image.LANCZOS).save(os.path.join(skins, image), optimize=True)
    image_fond = entree("fond", "Image", {"version": 2, "imageType": "Regular", "colour": "ff1c1b20", "image": image}, (0, 0, W, H))
    tabs.append({"version": 1, "tabName": e["nom"], "fnKeyIndex": i, "fnKeySubIndex": 0,
                 "componentDefinition": composant([], [image_fond] + e["entrees"], "ff1c1b20"),
                 "qlinkBoundsData": [englober(e["zones"], c) for c in e["qlinks"]]})
sortie = ecrire({"pageData": {"version": 1,
                              "componentDefinitions": {"version": 2, "importFiles": [],
                                                       "localComponentDefinitions": fenetres + [{"key": k, "value": v} for k, v in definitions.items()]},
                              "replacementStrings": page["replacementStrings"], "info": page["info"], "tabs": tabs}})
open(os.path.join(skins, "TUI.json"), "w", encoding="utf8").write(sortie)
for f in os.listdir(genere):  # images dont se servent les fenêtres reprises
    if f.endswith(".png") and '"%s"' % f in sortie:
        shutil.copy(os.path.join(genere, f), skins)

ql = lambda cols: {"Q-Link %d" % (13 + c - 4 * r): INDEX[cols[c][r]] if c < len(cols) and cols[c][r] else -1 for c in range(4) for r in range(4)}
ordre = lambda m: {k: m[k] for k in ("Q-Link %d" % i for i in range(1, 17))}
json.dump({"version": 4, "info": {"version": 1, "type": "CompleteDescription"},
           "Screen Mode Q-Links": {"version": 4, "map": [{"Tab": i + 1, "SubTab": 1, "Bank Direction": "Column", "Q-Links": ordre(ql(e["qlinks"]))}
                                                         for i, e in enumerate(ecrans)]},
           "Program Mode Q-Links": ordre(ql([["HOLD 1-4", "HOLD 5-8", "PITCH 1-4", "PITCH 5-8"], ["MOD " + p for p in ("1-2", "3-4", "5-6", "7-8")],
                                            ["TIME 1", "TIME 2", "FEEDBACK", "DELAY MIX"], ["DRIVE", "DISTO MIX", "VOL", "ANALOG"]]))},
          open(os.path.join(skins, "Q-Links.json"), "w"), indent=1)
manque = set(INDEX) - {n for e in ecrans for n in e["zones"]}
assert not manque, "absents des écrans : %s" % manque
print("%d écrans, %d composants" % (len(ecrans), len(definitions)))
