# 37-8d: a local copy of the tuner in which a flow that falls with the strength costs something -> tuner_fluss.inc (namespace renamed), for klarinette_fluss.cpp
import re, os
R = 'C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/'
D = os.path.dirname(os.path.abspath(__file__)) + '/'
s = open(R + 'projects/libs/InstrumentMeasure/src/ReedPipeTuning.cpp', encoding='utf8').read().replace('\r\n', '\n')
h = open(R + 'projects/libs/InstrumentMeasure/include/InstrumentMeasure/ReedPipeTuning.hpp', encoding='utf8').read().replace('\r\n', '\n')

def once(t, a, b):
    assert t.count(a) == 1, (t.count(a), a)
    return t.replace(a, b)

h = once(h, '    double onsetMs = -1.0;', '    double flow = 0.0;\n    double onsetMs = -1.0;')
h = h.replace('namespace lumi::measure', 'namespace lumi::flowmeasure { using namespace lumi::measure; extern double g_price; }\nnamespace lumi::flowmeasure', 1).replace('}  // namespace lumi::measure', '}')
s = s.replace('#include "InstrumentMeasure/ReedPipeTuning.hpp"', '#include "tuner_fluss.hpp"').replace('namespace lumi::measure', 'namespace lumi::flowmeasure')
s = once(s, '    double hz = 0.0;\n    PipeTone o = endOf(tone, inner, keyHz(key), hz);\n',
         '    double hz = 0.0;\n    PipeTone o = endOf(tone, inner, keyHz(key), hz);\n'
         '    for (std::size_t i = inner.flowM3S.size() / 2; i < inner.flowM3S.size(); ++i) o.flow += 2000.0 * inner.flowM3S[i] / static_cast<double>(inner.flowM3S.size());\n')
s = once(s, '    // the correction runs linearly between pp, mf and ff\n',
         '    for (std::size_t q = 1; q < 5; ++q)\n'
         '        if (o.tones[q].inRegister && o.tones[q - 1].inRegister && o.tones[q].flow > 0.0)\n'
         '            o.cost += g_price * std::min(std::pow(std::max(0.0, std::log(1.05 * o.tones[q - 1].flow / o.tones[q].flow)) / 0.1, 2.0), 40.0);\n'
         '    if (o.cost > limit) return o;\n'
         '    // the correction runs linearly between pp, mf and ff\n')
i = s.index('Tuner reedPipeTuner()')
s = s[:i] + '}  // namespace\n'
open(D + 'tuner_fluss.hpp', 'w', encoding='utf8', newline='\n').write(h)
open(D + 'tuner_fluss.inc', 'w', encoding='utf8', newline='\n').write(s)
