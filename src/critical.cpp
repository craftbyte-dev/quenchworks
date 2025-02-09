#include "quenchworks/critical.hpp"

#include <algorithm>
#include <cmath>

namespace qw {
namespace {

using E = Element;

double ac1_of(const Composition& k) {
    return 723 - 10.7 * k[E::Mn] - 16.9 * k[E::Ni] + 29.1 * k[E::Si] + 16.9 * k[E::Cr] +
           6.38 * k[E::W];
}

double ac3_of(const Composition& k) {
    return 910 - 203 * std::sqrt(k[E::C]) - 15.2 * k[E::Ni] + 44.7 * k[E::Si] + 104 * k[E::V] +
           31.5 * k[E::Mo] + 13.1 * k[E::W] -
           (30 * k[E::Mn] + 11 * k[E::Cr] + 20 * k[E::Cu] - 700 * k[E::P] - 400 * k[E::Al] -
            400 * k[E::Ti]);
}

double ms_of(const Composition& k) {
    return 539 - 423 * k[E::C] - 30.4 * k[E::Mn] - 17.7 * k[E::Ni] - 12.1 * k[E::Cr] -
           7.5 * k[E::Mo] + 10 * k[E::Co] - 7.5 * k[E::Si];
}

double bs_of(const Composition& k) {
    return 830 - 270 * k[E::C] - 90 * k[E::Mn] - 37 * k[E::Ni] - 70 * k[E::Cr] - 83 * k[E::Mo];
}

// Alloying moves the eutectoid to less carbon; these are the slopes read from Bain's diagrams of
// the eutectoid carbon against each element, taken as straight lines over the amounts a low
// alloy steel holds.
double eutectoid_of(const Composition& k) {
    double e = 0.77 - 0.07 * k[E::Mn] - 0.05 * k[E::Si] - 0.05 * k[E::Ni] - 0.06 * k[E::Cr] -
               0.10 * k[E::Mo] - 0.10 * k[E::W] - 0.15 * k[E::V];
    return std::max(e, 0.3);
}

double round_up(double t, double step) {
    return std::ceil(t / step - 1e-9) * step;
}

}  // namespace

Critical critical(const Composition& k) {
    Critical c{};
    c.ac1 = ac1_of(k);
    c.ac3 = std::max(ac3_of(k), c.ac1);
    c.eutectoid = eutectoid_of(k);
    c.hypereutectoid = k.carbon() > c.eutectoid;
    if (c.hypereutectoid) {
        // the Acm line of iron and carbon, from the eutectoid to 2.11% carbon at 1148 C, moved
        // with the steel's Ac1
        double slope = (1148.0 - 727.0) / (2.11 - c.eutectoid);
        c.acm = c.ac1 + slope * (k.carbon() - c.eutectoid);
        c.ac3 = c.ac1;
    } else {
        c.acm = c.ac1;
    }
    c.ms = ms_of(k);
    // Koistinen and Marburger: 90% martensite when 1 - exp(-0.011 dT) = 0.9
    c.mf = c.ms - std::log(10.0) / 0.011;
    c.bs = bs_of(k);
    return c;
}

double Critical::austenitize_low() const {
    return round_up(hypereutectoid ? ac1 + 30 : ac3 + 25, 5);
}

double Critical::austenitize_high() const {
    return austenitize_low() + 30;
}

}  // namespace qw
