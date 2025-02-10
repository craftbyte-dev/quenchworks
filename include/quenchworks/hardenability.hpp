#pragma once

#include <string>
#include <utility>
#include <vector>

#include "quenchworks/composition.hpp"

namespace qw {

/// How deep a steel hardens, as Grossmann's ideal critical diameter: the largest round bar whose
/// centre turns to half martensite in a quench that takes the heat from its surface at once.
struct Hardenability {
    /// The diameter carbon alone gives at the grain size, metres.
    double base;
    /// Each alloying element present and the factor it multiplies the diameter by.
    std::vector<std::pair<Element, double>> factors;
    /// What effective boron multiplies it by; 1 without boron.
    double boron;
    /// What the grain size multiplies it by, against ASTM 7.
    double grain;
    /// The ideal critical diameter, metres.
    double di;
    /// What lies outside the ranges the method was fitted over.
    std::vector<std::string> notes;
};

/// The ideal critical diameter by ASTM A255: the carbon base diameter at grain size 7, multiplied
/// by a factor for each of manganese, silicon, nickel, chromium, molybdenum, copper and vanadium,
/// then by the boron factor 1 + 1.5 (0.9 - C) when the steel holds 5 ppm of boron or more, and by
/// Grossmann's grain size correction. An amount past the method's range is taken at the end of the
/// range and noted.
Hardenability ideal_diameter(const Composition& k, double grain_size = 7);

/// The factor one element multiplies the diameter by at an amount, by A255's straight lines.
double multiplying_factor(Element e, double percent);

/// The carbon base diameter at ASTM grain size 7, metres.
double carbon_base(double carbon);

/// The least boron, percent, that does any good: 5 parts a million.
inline constexpr double effective_boron = 0.0005;

}  // namespace qw
