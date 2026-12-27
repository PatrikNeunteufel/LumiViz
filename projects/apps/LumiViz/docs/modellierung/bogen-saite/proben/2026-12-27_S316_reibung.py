# S316: das thermische Reibgesetz (BO6 a) unveraendert aus dem Pruefstand von S312 herausziehen: <ziel.inc>
import pathlib
import sys

z = (pathlib.Path(__file__).parent / "2026-12-26_S312_pruefstand.cpp").read_text(encoding="utf-8").splitlines()


def ab(anfang):
    treffer = [i for i, s in enumerate(z) if s.startswith(anfang)]
    assert len(treffer) == 1, (anfang, treffer)
    return treffer[0]


ende = [i for i, s in enumerate(z) if s.startswith("// ---") and s.endswith("- Aufbau")]
assert len(ende) == 1
teile = z[ab("struct Zaehler"):ab("// Reibkurve mit Friedlander")] + z[ab("struct ThermParam"):ende[0]]
kopf = ["#include <algorithm>", "#include <cmath>", "#include <cstdint>", "#include <vector>", "namespace {",
        "const double kPi = 3.14159265358979323846;"]
pathlib.Path(sys.argv[1]).write_text("\n".join(kopf + teile + ["}"]) + "\n", encoding="utf-8")
