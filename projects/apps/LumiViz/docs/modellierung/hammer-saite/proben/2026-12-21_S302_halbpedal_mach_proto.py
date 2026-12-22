"""Kopie des neuen HammerTon.cpp mit dem Prototyp des halben Pedals (nur fuer die Probe)."""
import sys
quelle, ziel = sys.argv[1:3]
t = open(quelle, encoding='utf-8', newline='').read().replace('\r\n', '\n')

def ersetze(alt, neu):
    global t
    assert t.count(alt) == 1, (t.count(alt), alt)
    t = t.replace(alt, neu)

ersetze('namespace lumi::kern::hammer\n{\n\nnamespace', 'int g_art = 0;\ndouble g_wert = 0.0;\nnamespace lumi::kern::hammer\n{\n\nnamespace')
ersetze('m_an = m_teiltoene > 0 && m_gewicht > 0.0;', 'm_an = false;')
# a: die Abklingrate logarithmisch zwischen gedaempft und frei
ersetze('mode.polDaempfer = std::exp(gedaempft * dt);',
        'mode.polDaempfer = std::exp(gedaempft * dt);\n'
        '            if (g_art == 1) mode.polDaempfer = std::exp(Komplex(-std::exp(std::log(-gedaempft.real()) * (1 - g_wert) + std::log(-m.lambda.real()) * g_wert), m.lambda.imag()) * dt);\n'
        '            if (g_art >= 2) mode.polDaempfer = mode.pol;')
# c: der Daempfer begrenzt die Auslenkung (Stulov u. a. 2012): oertliche Kraft an 0,17 L, Feder und Reibung ueber H
ersetze('    // --- frei: je Mode ein abklingender Zeiger;',
        '''    if (g_art >= 2)
    {
        // von der Laengskraft abgesehen (sie ist beim Loslassen klein): alle Moden gemeinsam, U-fach feiner
        const int U = 8;
        const double h = dt / U;
        std::vector<double> sx;
        std::vector<Komplex> pf;
        for (const Mode& m : moden)
        {
            const double x1 = 113.0 / 878.0, x2 = 184.0 / 878.0, kp = m.teilton * pi;
            sx.push_back((std::cos(kp * x1) - std::cos(kp * x2)) / (kp * (x2 - x1)));
            pf.push_back(std::exp(std::log(m.pol) / static_cast<double>(U)));
        }
        std::vector<Komplex> ein;
        for (std::size_t j = 0; j < moden.size(); ++j) ein.push_back(moden[j].eingang / std::sin(moden[j].teilton * pi * w.stelle) * sx[j]);
        // pol ueber einen Takt hat die Phase mod 2pi: der feine Pol aus der Frequenz des Teiltons
        for (std::size_t j = 0; j < moden.size(); ++j) pf[j] = moden[j].polFein;
        const int uf = anschlag.ueberabtastung;
        const double hf = dt / uf;
        (void)U; (void)h;
        double vor = 0.0;
        for (; n < frames; ++n)
        {
            double aus = 0.0;
            for (const Mode& m : moden) aus += m.steg * m.zustand.imag();
            summe[static_cast<std::size_t>(n)] = aus;
            if (g_art == 3 && n >= anschlag.halten)
            {
                double q = 0.0;
                for (std::size_t j = 0; j < moden.size(); ++j) q += std::norm(sx[j] / w.chor * moden[j].zustand);
                if (std::sqrt(q) > g_wert * 1e-3) for (Mode& m : moden) m.zustand *= std::min(1.0, std::exp(-w.sigmaDaempfer * dt) / std::abs(m.pol));
            }
            for (int u = 0; u < uf; ++u)
            {
                double y = 0.0;
                for (std::size_t j = 0; j < moden.size(); ++j) y += sx[j] / w.chor * moden[j].zustand.imag();
                double kraft = 0.0;
                if (g_art == 2 && n >= anschlag.halten && y > g_wert * 1e-3)
                    kraft = -(2.0e4 * (y - g_wert * 1e-3) + 3.0 * std::max(0.0, (y - vor) / hf)) * w.chor;
                vor = y;
                for (std::size_t j = 0; j < moden.size(); ++j) moden[j].zustand = pf[j] * (moden[j].zustand + ein[j] * (kraft * hf));
            }
        }
    }

    // --- frei: je Mode ein abklingender Zeiger;''')
open(ziel, 'w', encoding='utf-8', newline='\n').write(t)
