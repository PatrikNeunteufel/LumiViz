"""Halbes Pedal an G3: Fehler gegen Lehtonen Abb. 3 fuer Exponent danach (P_N), bei Beruehrung (P_B), Gewicht (P_G)."""
import math, os, re, subprocess
from concurrent.futures import ThreadPoolExecutor
REPO = 'C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz'
EXE = REPO + '/out/build/windows-ninja-release-clang/exec/LumiViz.ReferenceTests/bin/Release/LumiViz.ReferenceTests.exe'
# Stufe: (Beruehrung, danach); die Schritte 0, 2, 4, 6, 8, 10, 12 von 13 auf 16 Stufen gerundet
ZIEL = {0: (.32, .38), 2: (.38, .47), 5: (.56, .88), 7: (.68, 1.71), 10: (.85, 3.18), 12: (1.12, 6.47), 15: (1.97, 10.65)}


def lauf(p):
    env = dict(os.environ, P_N=str(p[0]), P_B=str(p[1]), P_G=str(p[2]), LUMIVIZ_REF_BILDSCHIRM='DISPLAY2')
    aus = subprocess.run([EXE, '--test-case=*S306 halbes Pedal an G3*'], cwd=REPO, env=env, capture_output=True).stdout.decode('utf-8', 'replace')
    return p, {int(a): (float(b), float(c)) for a, b, c in re.findall(r'Stufe (\d+): Beruehrung ([\d.]+) s, danach ([\d.]+) s', aus)}


faelle = [(2.5, 1, 0), (2.5, 1, 1), (3, 1, 1), (3.5, 1, 1), (4, 1, 1), (3.5, 1.5, 1), (4, 1.5, 1), (4, 2, 1), (3, 1, .5), (3.5, 1.5, .5)]
with ThreadPoolExecutor(3) as ex:
    for p, w in ex.map(lauf, faelle):
        f = [[abs(math.log(w[s][i] / z[i])) for s, z in ZIEL.items() if s in w] for i in (0, 1)]
        print('N %.1f B %.1f G %.1f' % p, '| Faktor im Mittel Beruehrung %.2f danach %.2f, groesster %.2f / %.2f |' % (
            *(math.exp(sum(x) / len(x)) for x in f), *(math.exp(max(x)) for x in f)), ' '.join('%d:%.2f/%.2f' % (s, *w[s]) for s in w))
print('Ziel', ' '.join('%d:%.2f/%.2f' % (s, *z) for s, z in ZIEL.items()))
