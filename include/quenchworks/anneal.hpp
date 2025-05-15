#pragma once

#include <string>
#include <string_view>

#include "quenchworks/composition.hpp"
#include "quenchworks/cooling.hpp"

namespace qw::anneal {

/// The softening and conditioning cycles a heat treater runs before machining or hardening.
enum class Cycle { normalize, full, spheroidize, subcritical };

std::string_view label(Cycle c);

/// The cycle a word names: normalize, full, spheroidize or subcritical.
Cycle cycle(std::string_view word);

/// How a cycle is run and what it leaves.
struct Plan {
    Cycle cycle;
    /// The temperature it is held at, degrees Celsius, and for how long.
    double celsius;
    double hold;
    /// How it is cooled, in words, and the rate through 700 C, kelvin a second.
    std::string cooling;
    double rate;
    /// The hardness it leaves, HV.
    double hv;
};

/// Plans a cycle for a section of a steel. Normalizing heats 55 degrees over Ac3, or over Acm in a
/// steel past its eutectoid, and cools in still air at the rate the section's centre gets. A full
/// anneal heats 30 over Ac3, or over Ac1 past the eutectoid, and cools in the furnace at 20 C an
/// hour. Spheroidizing holds 20 under Ac1 for a day's worth of hours scaled with the carbon; a
/// subcritical anneal holds 50 under Ac1. The hardness comes from the phases the kinetics give at
/// that rate and Maynier's hardness of them; spheroidized carbide is taken as a tenth softer than
/// pearlite.
Plan plan(const Composition& k, double grain, Cycle c, cooling::Shape shape, double size);

}  // namespace qw::anneal
