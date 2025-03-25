#pragma once

#include "quenchworks/composition.hpp"

namespace qw::martensite {

/// The share of austenite that has turned to martensite on cooling to `celsius`, by Koistinen and
/// Marburger (1959): 1 - exp(-0.011 (Ms - T)) below Ms, and none above it.
double fraction(double ms, double celsius);

/// The temperature a share of martensite is reached at.
double temperature_for(double ms, double fraction);

/// The carbon dissolved in the austenite at an austenitizing temperature, percent. A steel under
/// its eutectoid dissolves all its carbon above Ac3; one over it holds no more than the Acm line
/// allows at that temperature, the rest left as carbide. Below Ac1 there is no austenite and the
/// answer is zero.
double dissolved_carbon(const Composition& k, double austenitize);

/// The composition the austenite has at an austenitizing temperature: the steel's own, with only
/// the carbon it dissolves there. Its Ms is the one the quench meets.
Composition austenite(const Composition& k, double austenitize);

/// The temperature a part ends at once out of its quench, degrees Celsius: the shop's.
inline constexpr double room = 25;

/// Where a quench in a bath at `bath` leaves the part: the bath, or the room it cools to after
/// when the bath is warmer. A hot oil or salt bath only holds the part for a while.
inline double settles_at(double bath) {
    return bath < room ? bath : room;
}

/// What a quench and a cold treatment leave.
struct Outcome {
    /// Ms of the austenite as it is, degrees Celsius.
    double ms;
    /// The share that is martensite after the quench, and after the cold treatment.
    double quenched;
    double after_cold;
    /// The share still austenite after each, which is one less the martensite.
    double retained() const { return 1 - quenched; }
    double retained_after_cold() const { return 1 - after_cold; }
};

/// The martensite a steel austenitized at `austenitize` holds after quenching to `quench_to`, then
/// after a cold treatment at `cold`, which only does anything when colder than the quench.
Outcome transform(const Composition& k, double austenitize, double quench_to, double cold);

}  // namespace qw::martensite
