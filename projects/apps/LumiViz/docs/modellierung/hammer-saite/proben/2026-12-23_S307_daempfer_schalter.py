"""an: Probe-Schalter in den Kern (NUR zum Messen), aus: genau zuruecknehmen."""
import sys
sys.path.insert(0, 'C:/Users/patri/.claude/tools')
from patchlib import patch
R = 'C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/projects/'
K = R + 'libs/InstrumentModels/src/hammer/HammerTon.cpp'
T = R + 'apps/LumiViz/tests/reference/ReferenceTests/test_InstrumentModelsHammerPedal.cpp'
paare = [
    ('    return beruehrung ? zu : std::pow(zu, kDaempferExponent);\n',
     '    static const double nD = std::getenv("P_N") ? std::atof(std::getenv("P_N")) : 2.5, nB = std::getenv("P_B") ? std::atof(std::getenv("P_B")) : 1.0;  // PROBE\n'
     '    return std::pow(zu, beruehrung ? nB : nD);\n'),
    ('    return std::max(1.0, mittel(teilton) / kleinstes);\n',
     '    static const double gG = std::getenv("P_G") ? std::atof(std::getenv("P_G")) : 1.0;  // PROBE\n'
     '    return std::pow(std::max(1.0, mittel(teilton) / kleinstes), gG);\n'),
]
test = [('    double vorige = 0.0;\n    for (const int stufe : {0, 4, 8, 12, 16})\n',
         '    double vorige = 0.0;\n    for (const int stufe : {0, 2, 5, 7, 10, 12, 15})  // PROBE\n')]
if sys.argv[1] == 'an':
    patch(K, paare); patch(T, test)
else:
    patch(K, [(b, a) for a, b in paare]); patch(T, [(b, a) for a, b in test])
