/**
 * @file Strings.cpp
 * @brief InstrumentModels, family 3: the strings of the four bowed instruments (sources see header)
 */
#include "InstrumentModels/bow/Strings.hpp"

namespace lumi::core_models::bow
{

namespace
{

constexpr Torsion kSynthetic{5.14, 3.27, 45.0};  // Loach & Woodhouse after Mansour 2016 p. 70 (cello D3, nylon)
constexpr Torsion kSolidSteel{7.0, 3.5, 34.0};   // computed for solid steel, quality of the steel cello string
constexpr Torsion kBassSteel{10.0, 5.5, 15.0};   // Wollman et al. 2010 (Flexocor E1, 16 / 13.5), impedance computed: 5 to 6

/// T, m, EI, η_F, η_B, η_A
roundtrip::StringValues values(double tension, double mass, double stiffness, double inner, double bending, double air)
{
    roundtrip::StringValues s;
    s.tension = tension, s.mass = mass, s.bendingStiffness = stiffness;
    s.lossInner = inner, s.lossBending = bending, s.lossAir = air;
    return s;
}

const InstrumentString kViolin[4] = {
    {55, 24, 0.329, values(44.57, 0.0026797162947095224, 3.861551007940439e-05, 0.000187, 0.055, 0.127), kSynthetic},
    {62, 24, 0.329, values(43.72, 0.0011709131265185489, 2.157668481388122e-05, 0.000187, 0.097, 0.191), kSynthetic},
    {69, 24, 0.329, values(56.25, 0.0006710662333615658, 0.00013016584216974316, 0.000187, 0.021, 0.286), kSynthetic},
    {76, 29, 0.329, values(72.56, 0.0003856012847714134, 5.490835277857593e-05, 0.000187, 0.038, 0.429), kSolidSteel},
};
const InstrumentString kViola[4] = {
    {48, 24, 0.37, values(48.05, 0.005127782364519799, 0.00018328620899945447, 0.000187, 0.016, 0.085), kSynthetic},
    {55, 24, 0.37, values(47.07, 0.0022375808116315106, 9.924108162753624e-05, 0.000187, 0.029, 0.127), kSynthetic},
    {62, 24, 0.37, values(49.03, 0.0010382328415167114, 6.664869829305374e-05, 0.000187, 0.045, 0.191), kSynthetic},
    {69, 27, 0.37, values(58.84, 0.0005550139149647749, 6.366063546889994e-05, 0.000187, 0.056, 0.286), kSynthetic},
};
const InstrumentString kCello[4] = {
    {36, 24, 0.69, values(131.5, 0.016140879793992688, 0.0006203875070538972, 0.00012, 0.047, 0.07), kSynthetic},
    {43, 24, 0.69, values(135.5, 0.0074086500969809494, 0.00018759429555207326, 0.0002, 0.13, 0.04), kSynthetic},
    {50, 24, 0.69, values(135.9, 0.0033099206614443932, 0.00024846035578987715, 0.00023, 0.125, 0.11), kSynthetic},
    {57, 27, 0.69, values(171.0, 0.0018552078613944918, 0.0003258304304116843, 0.00022, 0.114, 0.12), kSynthetic},
};
const InstrumentString kBass[4] = {
    {28, 24, 1.06, values(323.6, 0.04241014348658146, 0.011936184091329662, 0.000187, 0.014, 0.027), kBassSteel},
    {33, 24, 1.06, values(313.8, 0.023081064700534584, 0.006501840514794815, 0.000187, 0.024, 0.036), kBassSteel},
    {38, 24, 1.06, values(304.0, 0.012549261033971732, 0.006021917716726314, 0.000187, 0.025, 0.048), kBassSteel},
    {43, 29, 1.06, values(299.1, 0.00692951202494705, 0.003507241108486513, 0.000187, 0.043, 0.064), kBassSteel},
};

}  // namespace

std::span<const InstrumentString> stringsOf(Instrument instrument)
{
    switch (instrument)
    {
        case Instrument::Violin: return kViolin;
        case Instrument::Viola: return kViola;
        case Instrument::Cello: return kCello;
        case Instrument::Bass: break;
    }
    return kBass;
}

}  // namespace lumi::core_models::bow
