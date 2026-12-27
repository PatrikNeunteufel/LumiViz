# modal.inc in eine Kopie des Pruefstands S312 einsetzen: einsetzen.py <ziel.cpp>
import pathlib
import sys

h = pathlib.Path(__file__).parent
q = h / "../2026-12-26_S312_pruefstand.cpp"
t = q.read_text(encoding="utf-8").replace("\r\n", "\n")


def eins(alt, neu):
    global t
    assert t.count(alt) == 1, (t.count(alt), alt)
    t = t.replace(alt, neu)


eins("LaufAus laufe(Aufbau& a, const LaufEin& ein, bool allesAblegen)\n{", "LaufAus laufeWelle(Aufbau& a, const LaufEin& ein, bool allesAblegen)\n{")
eins("// Datei: je Zeile  f_Hz  Q  Masse_kg\n", '#include "modal.inc"\n// Datei: je Zeile  f_Hz  Q  Masse_kg\n')
eins("    const std::string modus = argv[1];\n",
     '    const std::string modus = argv[1];\n    gModal = text(ar, "bauart", "welle") == "modal";\n    gModalBis = zahl(ar, "bis", 20000.0);\n')
pathlib.Path(sys.argv[1]).write_text(t, encoding="utf-8")
