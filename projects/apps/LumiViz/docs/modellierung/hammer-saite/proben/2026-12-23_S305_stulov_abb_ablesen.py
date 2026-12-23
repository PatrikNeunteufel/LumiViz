"""S305 (HP7 a): die Huellkurven aus Stulov, Vaelimaeki, Lehtonen 2012, Abb. 2 und 3 (Seite 1232) ablesen.

Die Abbildungen sind Vektorgrafik; die Seite wird mit 600 dpi gerendert (pdftoppm -r 600 -f 5 -l 5 -png), hier werden
je Feld die farbigen Pixel je Spalte gesucht: oberster und unterster ergeben die Huelle (Spitze je Spalte, eine Spalte
sind rund 2,2 ms).

    python 2026-12-23_S305_stulov_abb_ablesen.py <seite-5.png> <ziel.tsv>

Ausgabe: je Feld (2a, 2b, 2c, 3a, 3b, 3c) Zeit und Huelle (Betrag, in Einheiten der Achse), dazu eine Zusammenfassung
in dB gegen 0,8-1,0 s mit derselben Messung, die die Probe auf das Modell anwendet (Spitze je 5 ms, dann Mittel der
Spitzen im Fenster).
"""
import sys
import numpy as np
from PIL import Image

bild = np.asarray(Image.open(sys.argv[1]).convert('RGB')).astype(int)
r, g, b = bild[..., 0], bild[..., 1], bild[..., 2]
masken = {
    'rot': (r > 150) & (g < 90) & (b < 90),
    'blau': (b > 150) & (r < 90) & (g < 90),
    'schwarz': (r < 70) & (g < 70) & (b < 70),
}


def bloecke(zaehler, schwelle, luecke):
    """Zusammenhaengende Bereiche, in denen der Zaehler ueber der Schwelle liegt (Luecken bis `luecke` geschlossen)."""
    an = np.where(zaehler > schwelle)[0]
    if an.size == 0:
        return []
    gruppen, start, vor = [], an[0], an[0]
    for i in an[1:]:
        if i - vor > luecke:
            gruppen.append((start, vor))
            start = i
        vor = i
    gruppen.append((start, vor))
    return gruppen


# die rechte Spalte der Seite: dort stehen die Abbildungen
halb = bild.shape[1] // 2
felder = {}
for farbe, namen in (('rot', ('2a', '3a')), ('blau', ('2b', '3b'))):
    m = masken[farbe][:, halb:]
    zeilen = bloecke(m.sum(axis=1), 3, 40)
    zeilen = [z for z in zeilen if z[1] - z[0] > 20]
    assert len(zeilen) == 2, (farbe, zeilen)
    for name, (o, u) in zip(namen, zeilen):
        felder[name] = (farbe, o, u)

# der Rahmen jedes Felds: die langen Linien um die Kurve
schwarz = ((r < 215) & (g < 215) & (b < 215))[:, halb:]   # der Rahmen ist duenn und grau


def rahmen(o, u):
    # senkrechte Rahmenlinien: Spalten, die ueber die Hoehe der Kurve fast durchgehend schwarz sind
    spalten = np.where(schwarz[o:u].mean(axis=0) > 0.9)[0]
    links, rechts = spalten.min(), spalten.max()
    # waagrechte Rahmenlinien: Zeilen, die zwischen links und rechts fast durchgehend schwarz sind
    lang = np.where(schwarz[:, links:rechts].mean(axis=1) > 0.9)[0]
    oben = lang[lang < o + 5].max()
    unten = lang[lang > u - 5].min()
    return links, rechts, oben, unten


aus = {}
for name, (farbe, o, u) in sorted(felder.items()):
    links, rechts, oben, unten = rahmen(o, u)
    mitte = 0.5 * (oben + unten)            # y = 0
    je_einheit = (unten - oben) / 1.0       # die Achse reicht von −0,5 bis 0,5
    m = masken[farbe][oben:unten, halb + links:halb + rechts]
    zeit, huelle = [], []
    for s in range(m.shape[1]):
        z = np.where(m[:, s])[0]
        if z.size == 0:
            continue
        hoch = (mitte - (oben + z.min())) / je_einheit
        tief = ((oben + z.max()) - mitte) / je_einheit
        zeit.append(2.0 * s / (m.shape[1] - 1))
        huelle.append(max(hoch, tief))
    aus[name] = (np.array(zeit), np.array(huelle), (links, rechts, oben, unten))

# die schwarzen Felder (c) liegen im selben Abstand darunter: nur die untere Haelfte der Kurve (oben steht „(c)“),
# ohne die Spalten der Marke bei 1 s und ohne den Rahmen
for name, a, bb in (('2c', '2a', '2b'), ('3c', '3a', '3b')):
    links, rechts, oben_a, unten_a = aus[a][2]
    oben_b, unten_b = aus[bb][2][2], aus[bb][2][3]
    oben, unten = 2 * oben_b - oben_a, 2 * unten_b - unten_a
    mitte = 0.5 * (oben + unten)
    je_einheit = (unten - oben) / 1.0
    m = masken['schwarz'][oben + 6:unten - 6, halb + links + 6:halb + rechts - 6]
    breite = rechts - links - 1
    zeit, huelle = [], []
    for s in range(m.shape[1]):
        t = 2.0 * (s + 6) / breite
        if abs(t - 1.0) < 0.012:
            continue
        z = np.where(m[:, s])[0]
        z = z[oben + 6 + z > mitte]
        if z.size == 0:
            continue
        zeit.append(t)
        huelle.append(((oben + 6 + z.max()) - mitte) / je_einheit)
    aus[name] = (np.array(zeit), np.array(huelle), (links, rechts, oben, unten))

with open(sys.argv[2], 'w', encoding='utf-8', newline='\n') as f:
    f.write('feld\tt_s\thuelle\n')
    for name, (t, h, _) in sorted(aus.items()):
        for a, c in zip(t, h):
            f.write(f'{name}\t{a:.4f}\t{c:.5f}\n')


def pegel(t, h, von, bis):
    """Spitze je 5 ms, dann das Mittel der Spitzen im Fenster, in dB."""
    werte = []
    x = von
    while x < bis - 1e-9:
        w = h[(t >= x) & (t < x + 0.005)]
        if w.size:
            werte.append(w.max())
        x += 0.005
    return 20 * np.log10(np.mean(werte)) if werte else float('nan')


fenster = [(0.0, 0.05), (0.4, 0.6), (0.8, 1.0), (1.05, 1.1), (1.1, 1.2), (1.2, 1.3), (1.4, 1.6), (1.7, 1.8), (1.9, 2.0)]
print('Rahmen (links, rechts, oben, unten) je Feld:', {k: tuple(int(x) for x in v[2]) for k, v in aus.items()})
print('| Feld | ' + ' | '.join(f'{a:g}-{b:g} s' for a, b in fenster) + ' | Strich (Linienbreite) |')
print('|---|' + '---|' * (len(fenster) + 1))
for name, (t, h, rr) in sorted(aus.items()):
    bezug = pegel(t, h, 0.8, 1.0)
    zeile = [f'{pegel(t, h, a, c) - bezug:+.1f}' for a, c in fenster]
    absolut = [f'{10 ** (pegel(t, h, a, c) / 20):.4f}' for a, c in fenster]
    print(f'| {name} dB gegen 0,8-1,0 | ' + ' | '.join(zeile) + f' | {0.5 * 5 / (rr[3] - rr[2]):.4f} |')
    print(f'| {name} Huelle | ' + ' | '.join(absolut) + ' | |')
