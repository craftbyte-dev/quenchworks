#pragma once

#include <vector>

#include "quenchworks/composition.hpp"

namespace qw::grain {

/// The mean grain diameter, metres, an ASTM E112 grain size number stands for, by the mean lineal
/// intercept: G = -6.6457 log10(l / mm) - 3.298.
double diameter(double astm);

/// The ASTM grain size number of a mean grain diameter, metres.
double astm(double diameter);

/// Whether a steel is made to a fine grained practice: killed with aluminium, or treated with
/// niobium or titanium, whose nitrides and carbides pin the austenite grain boundaries.
bool fine_grained(const Composition& k);

/// The temperature, degrees Celsius, up to which a fine grained steel's grains stay pinned: 1000 C
/// for aluminium alone, raised by niobium and titanium, which hold out hotter.
double coarsening(const Composition& k);

/// The largest grain the pinning particles allow, metres, by Zener's limit for the usual
/// dispersion of aluminium nitride.
inline constexpr double pinned_limit = 30e-6;

/// One hold at temperature.
struct Hold {
    double celsius;
    double seconds;
};

/// The austenite grain after holding a grain of `start` metres through each hold in turn, by
/// Beck's parabolic law d2 = d02 + k t exp(-Q / RT), Q = 280 kJ/mol, k fitted so a grain of
/// 10 um grows to about 100 um in an hour at 1050 C. A fine grained steel's grains stop at the
/// pinned limit while a hold stays under its coarsening temperature. Holds under Ac1 grow nothing.
double grow(const Composition& k, double start, const std::vector<Hold>& holds);

}  // namespace qw::grain
