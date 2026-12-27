// S314 (36-4): die gestrichene Saite als Summe ihrer Moden, eingesetzt in den Pruefstand S312 (bauart=modal).
// Quermoden sin(n pi x / L), Masse m L / 2; Torsion ebenso mit ZT / (4 fT1). Kraft stueckweise linear (wie die Stegmoden).
// Koerper: y = w + y_s (1 - x / L): Moden der festen Saite, dazu der Antrieb -m L / (n pi) y_s''.

bool gModal = false;
double gModalBis = 20000.0;

struct ModenSatz {
    int n = 0;
    std::vector<double> pR, pI, b0R, b0I, b1R, b1I, zR, zI, e, dR, dI, kR, kI;   // d: Beitrag zur Stegkraft Re(d z); k: Antrieb je Aenderung der Stegschnelle
    void dazu(double hz, double sigma, double masse, double form, double fs, double stegFaktor, double stoss)
    {
        const double dt = 1.0 / fs, w0 = 2.0 * kPi * hz, wd = std::sqrt(std::max(1e-12, w0 * w0 - sigma * sigma));
        const cd lam(-sigma, wd), c = lam / cd(0.0, wd), pol = std::exp(lam * dt), x = lam * dt;
        const cd b0 = c * (pol - 1.0 - x) / (lam * x), b1 = c * (pol * (x - 1.0) + 1.0) / (lam * x);
        const double f = 1.0 / std::sqrt(masse);
        pR.push_back(pol.real()); pI.push_back(pol.imag());
        b0R.push_back(b0.real()); b0I.push_back(b0.imag());
        b1R.push_back(b1.real()); b1I.push_back(b1.imag());
        zR.push_back(0.0); zI.push_back(0.0);
        e.push_back(form * f);
        const cd d = stegFaktor * f / lam;
        dR.push_back(d.real()); dI.push_back(d.imag());
        const cd kk = stoss * f * (pol - 1.0) / x;
        kR.push_back(kk.real()); kI.push_back(kk.imag());
        ++n;
    }
    double durchgriff() const { double s = 0; for (int i = 0; i < n; ++i) s += e[i] * e[i] * b0R[i]; return s; }
    // einen Takt drehen, alte Kraft dazu; Schnelle am Bogenpunkt
    double vor(double fAlt)
    {
#pragma clang fp reassociate(on) contract(fast)
        double s = 0.0;
        for (int i = 0; i < n; ++i) {
            const double fe = fAlt * e[i];
            const double r = pR[i] * zR[i] - pI[i] * zI[i] + b1R[i] * fe;
            zI[i] = pR[i] * zI[i] + pI[i] * zR[i] + b1I[i] * fe;
            zR[i] = r;
            s += e[i] * r;
        }
        return s;
    }
    void nach(double f)
    {
        for (int i = 0; i < n; ++i) { zR[i] += b0R[i] * e[i] * f; zI[i] += b0I[i] * e[i] * f; }
    }
    double steg() const
    {
#pragma clang fp reassociate(on) contract(fast)
        double s = 0.0;
        for (int i = 0; i < n; ++i) s += dR[i] * zR[i] - dI[i] * zI[i];
        return s;
    }
    void stosse(double dv) { for (int i = 0; i < n; ++i) { zR[i] -= kR[i] * dv; zI[i] -= kI[i] * dv; } }
    double kappa() const { double s = 0; for (int i = 0; i < n; ++i) s += dR[i] * kR[i] - dI[i] * kI[i]; return s; }
};

LaufAus laufeModal(Aufbau& a, const LaufEin& ein, bool allesAblegen)
{
    const Saite& s = a.s;
    const double fs = a.fs, dt = 1.0 / fs;
    const int nGes = int(std::lround(ein.dauer * fs));
    const int nFen = std::min(nGes, int(std::lround(ein.fenster * fs)));
    ModenSatz q, t;
    const double M = 0.5 * s.m * s.L;
    const double bis = std::min(gModalBis, 0.45 * fs);
    const double om1 = 2.0 * kPi * s.modeHz(1);
    for (int n = 1; s.modeHz(n) < bis; ++n) {
        const double f = s.modeHz(n), om = 2.0 * kPi * f, k = n * kPi / s.L;
        q.dazu(f, s.sigma(om), M, std::sin(n * kPi * a.beta), fs, s.m * om * om / k, s.m * s.L / (n * kPi));
        if (ein.helmholtzStart && ein.gesetz != "frei") {
            const double C = -2.0 * ein.bogen.vZiel / (om1 * a.beta * kPi);
            q.zR.back() = std::sqrt(M) * C * om1 / n * (n % 2 ? -1.0 : 1.0);
        }
    }
    if (a.torsion)
        for (int n = 1; n * s.fT1 < bis; ++n) {
            const double f = n * s.fT1;
            t.dazu(f, kPi * f / s.QT, s.ZT / (4.0 * s.fT1), std::sin(n * kPi * a.beta), fs, 0.0, 0.0);
        }
    const double G = q.durchgriff() + t.durchgriff();

    KurvenLoeser kl;
    ThermLoeser tl;
    const bool kurve = ein.gesetz == "klassisch" || ein.gesetz == "rekonstruiert";
    const bool therm = ein.gesetz == "thermisch";
    if (kurve) kl.richte(kurveVon(ein.gesetz), G * ein.kraft);
    if (therm) tl.richte(ein.therm, ein.kraft, G, fs);

    LaufAus aus;
    double fAlt = 0.0, fStegAlt = 0.0, veAlt = 0.0, ys = 0.0;
    const double kap = q.kappa(), cs = s.T / s.L;
    const auto t0 = std::chrono::steady_clock::now();
    for (int n = 0; n < nGes; ++n) {
        const double vh = q.vor(fAlt) + t.vor(fAlt);
        const double vb = ein.bogen.bei(double(n) * dt);
        double f = 0.0, vRel = 0.0;
        if (kurve) f = ein.kraft * kl.loese(vb - vh, vRel, aus.z);
        else if (therm) f = tl.loese(vb, vh, vRel, aus.z);
        else if (n == 0) f = ein.stoss;
        ++aus.z.takte;
        q.nach(f);
        t.nach(f);
        fAlt = f;
        double F = q.steg();
        if (a.mitKoerper) {
            double vfp = 0.0;
            for (const auto& mo : a.koerper.moden) vfp += (mo.gew * mo.pol * (mo.z + 0.5 * mo.b * fStegAlt)).real();
            const double D = a.koerper.durchgriff, h = kap + 0.5 * dt * cs;
            F = (F + kap * veAlt - cs * (ys + 0.5 * dt * veAlt) - h * vfp) / (1.0 + h * D);
            const double ve = vfp + D * F;
            ys += 0.5 * dt * (ve + veAlt);
            a.koerper.schritt(F, fStegAlt);
            fStegAlt = F;
            q.stosse(ve - veAlt);
            veAlt = ve;
        }
        if (allesAblegen) {
            aus.ganz.push_back(float(F));
            aus.punkt.push_back(float(vh + f * G));
        }
        if (n >= nGes - nFen) {
            aus.steg.push_back(float(F));
            aus.vrel.push_back(float(vRel));
            aus.reib.push_back(float(f));
            if (therm) aus.temp.push_back(float(tl.tau));
        }
    }
    aus.sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return aus;
}

LaufAus laufe(Aufbau& a, const LaufEin& ein, bool allesAblegen)
{
    return gModal ? laufeModal(a, ein, allesAblegen) : laufeWelle(a, ein, allesAblegen);
}

