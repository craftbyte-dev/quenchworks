#pragma once

#include <string_view>
#include <vector>

#include "quenchworks/composition.hpp"

namespace qw::kinetics {

/// The reactions austenite goes through on cooling slower than a quench.
enum class Phase { ferrite, pearlite, bainite };

/// The word for a phase, as "bainite".
std::string_view label(Phase p);

/// The temperatures each reaction starts below, degrees Celsius, by the formulas Li, Niebuhr,
/// Meekisho and Atteridge (1998) fitted their model with: Kirkaldy's Ae3 and Ae1, and their own
/// Bs and Ms.
struct Limits {
    double ae3;
    double ae1;
    double bs;
    double ms;
};

Limits limits(const Composition& k);

/// Kirkaldy's integral S(X) of dx / (x^(0.4(1 - x)) (1 - x)^(0.4 x)) from 0 to X, which carries
/// the time to a start of 0.1% to the time to any fraction.
double progress(double fraction);

/// The fraction whose progress is `s`, the inverse of progress(); 1 past the end.
double fraction_at(double s);

/// The seconds for a reaction to reach a fraction of what it can make, held at a temperature,
/// by the model of Li and others:
///   tau = F / (2^(a G) dT^n exp(-27500 / RT)) S(X)
/// with F an exponential in the composition fitted to each reaction, dT the undercooling below
/// Ae3 for ferrite, Ae1 for pearlite and Bs for bainite, n 3 for the first two and 2 for bainite,
/// a 0.41, 0.32 and 0.29, and R in calories. Infinite at or above the reaction's start.
double time_to(Phase p, const Composition& k, double grain, double celsius,
               double fraction = 0.001);

/// One temperature of a TTT diagram: the seconds to start and to finish each reaction.
struct Row {
    double celsius;
    double start[3];
    double finish[3];
};

/// The isothermal diagram from Ae3 down to Ms, every `step` degrees: start at 1%, finish at 99%.
std::vector<Row> diagram(const Composition& k, double grain, double step = 25);

}  // namespace qw::kinetics
