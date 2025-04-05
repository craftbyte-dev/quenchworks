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

/// What austenite turns into on its way down: the share of each, adding to one.
struct Phases {
    double ferrite = 0;
    double pearlite = 0;
    double bainite = 0;
    double martensite = 0;
    double austenite = 0;
};

/// The phases a steel ends with after following a cooling path, `celsius` at each of `seconds`,
/// from austenite. By the additivity rule each reaction's progress is the sum of each step's time
/// over the time it would take held there. Ferrite grows below Ae3 towards the share the lever rule
/// gives it at the eutectoid, pearlite takes the rest of the austenite below Ae1 and stops the
/// ferrite once it has started, bainite takes what is left below Bs and stops the pearlite, and
/// what remains at the end turns to martensite by Koistinen and Marburger.
Phases transform(const Composition& k, double grain, const std::vector<double>& seconds,
                 const std::vector<double>& celsius);

/// The phases after cooling at a steady rate, kelvin a second, from `from` to `to`.
Phases at_rate(const Composition& k, double grain, double rate, double from = 850, double to = 25);

/// The Vickers hardness of each phase cooled at a rate, kelvin a second at 700 C, by Maynier,
/// Jungmann and Dollet (1978), whose formulas take the rate in degrees an hour:
///   martensite      127 + 949 C + 27 Si + 11 Mn + 8 Ni + 16 Cr + 21 log Vr
///   bainite         -323 + 185 C + 330 Si + 153 Mn + 65 Ni + 144 Cr + 191 Mo
///                   + (89 + 53 C - 55 Si - 22 Mn - 10 Ni - 20 Cr - 33 Mo) log Vr
///   ferrite pearlite 42 + 223 C + 53 Si + 30 Mn + 12.6 Ni + 7 Cr + 19 Mo
///                   + (10 - 19 Si + 4 Ni + 8 Cr + 130 V) log Vr
struct PhaseHardness {
    double martensite;
    double bainite;
    double ferrite_pearlite;
};

PhaseHardness phase_hardness(const Composition& k, double rate_at_700);

/// The hardness of a mix of phases, HV: each phase's share of its own hardness, retained
/// austenite counted at 250 HV.
double hardness(const Composition& k, const Phases& p, double rate_at_700);

/// A reaction counts as started once it has made this share of what it can.
inline constexpr double started = 0.01;

}  // namespace qw::kinetics
