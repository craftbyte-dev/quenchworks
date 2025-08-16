#pragma once

#include <vector>

#include "quenchworks/composition.hpp"

namespace qw::carburize {

/// The diffusivity of carbon in austenite, m2/s, at a temperature and carbon content, by Tibbetts
/// (1980): 0.47 exp(-1.6 C) exp(-(37000 - 6600 C) / RT) cm2/s, with R in calories.
double diffusivity(double celsius, double carbon);

/// The most carbon austenite holds at a temperature before cementite forms, percent, along the
/// iron carbon diagram's Acm line from the eutectoid at 727 C to 2.11% at 1148 C.
double saturation(double celsius);

/// One stage of a carburizing cycle: the temperature, how long, and the carbon potential of the
/// atmosphere, percent. A potential of 0 or under holds no gas over the part, so carbon only
/// spreads inward, as in a vacuum diffuse.
struct Stage {
    double celsius;
    double seconds;
    double potential;
};

/// The carbon through a case, from the surface inward.
struct Profile {
    /// Depths below the surface, metres.
    std::vector<double> depths;
    /// The carbon at each, percent.
    std::vector<double> carbon;

    double surface() const { return carbon.front(); }

    /// The carbon at a depth, interpolated.
    double at(double depth) const;

    /// How deep the carbon is at least a level, metres; 0 when not even the surface is.
    double depth_to(double level) const;
};

/// How the atmosphere hands carbon to the surface.
struct Transfer {
    /// The mass transfer coefficient, m/s; the flux in is beta times the potential less the
    /// surface carbon. Infinite holds the surface at the potential.
    double beta;
};

/// The usual coefficient of an endothermic gas atmosphere, about 1.5e-7 m/s at 925 C.
inline constexpr double endothermic_beta = 1.5e-7;

/// Carburizes a part of a steel through each stage in turn, by an implicit finite volume method
/// over `depth` of the part below its surface in `nodes` points, the far end sealed, starting
/// from the steel's own carbon. The surface's potential is multiplied by Gunnarson's alloy factor,
/// which is how much more or less carbon the alloy holds at the same activity.
Profile run(const Composition& k, const std::vector<Stage>& stages, Transfer transfer,
            double depth = 0.004, int nodes = 161);

/// Gunnarson's (1963) alloy factor: log10 of it is 0.055 Si - 0.013 Mn - 0.040 Cr + 0.014 Ni -
/// 0.013 Mo, the elements in percent.
double alloy_factor(const Composition& k);

/// Harris's (1943) total case depth, metres, after carburizing for a time at a temperature with
/// the surface near saturation: 802.6 sqrt(t) / 10^(3720 / T) mm with t in hours and T in kelvin,
/// the metric form of his 31.6 sqrt(t) / 10^(6700 / T) inches with T in Rankine.
double harris_depth(double celsius, double seconds);

/// The time Harris's rule takes to reach a total case depth at a temperature, seconds.
double harris_time(double celsius, double depth);

/// A boost and diffuse cycle that gives a surface carbon and a case depth.
struct Cycle {
    /// The time at the boost potential, then at the diffuse potential, seconds.
    double boost;
    double diffuse;
    /// The diffuse potential, which is the surface carbon wanted taken back through the alloy
    /// factor.
    double diffuse_potential;
    Profile profile;

    std::vector<Stage> stages(double celsius, double boost_potential) const;
};

/// Plans a boost and diffuse cycle at one temperature: a boost at `boost_potential` and a diffuse
/// at the potential that holds the surface at `surface`, timed so the surface ends at `surface`
/// and the carbon falls to `level` at `depth`. The boost time is found for each total time by
/// bisection, and the total time by bisection over a bracket around Harris's rule. Throws
/// ProcessError when no such cycle exists: a boost no richer than the surface wanted, or a case
/// deeper than a day at temperature gives.
Cycle plan(const Composition& k, double celsius, double boost_potential, double surface,
           double depth, double level = 0.40, Transfer transfer = {endothermic_beta});

/// How deep a furnace atmosphere draws carbon out of a steel.
struct Decarburization {
    Profile carbon;
    /// Where the carbon comes back to 98% of the steel's, which is the depth affected, metres.
    double total;
    /// Where it comes back to 90%, which a hardness traverse sees, metres.
    double partial;
    /// How deep the carbon is under 0.02%, all ferrite, metres; 0 when nowhere is.
    double complete;
    /// The steel lost to scale, metres, when the atmosphere is air.
    double scale;
};

/// The skin of a steel after `seconds` at `celsius` in an atmosphere of carbon potential
/// `potential`, percent: air draws the surface to almost nothing and scales the steel, an
/// endothermic gas at a potential under the steel's carbon draws it to that. Scale grows by the
/// parabolic law x2 = k t, k = 2.2 exp(-166 kJ / RT) mm2/s, and only in air, given as a potential
/// of 0.
Decarburization decarburize(const Composition& k, double celsius, double seconds, double potential);

/// Plans a low pressure carburizing cycle at one temperature: a boost in which the gas cracks on
/// the work and holds its surface at what the austenite holds, less a twentieth of a percent, and
/// a diffuse with no gas at all, timed so the surface ends at `surface` and the carbon falls to
/// `level` at `depth`. The diffuse stage of the result has a potential of 0. Throws ProcessError
/// when no such cycle exists within a day.
Cycle plan_vacuum(const Composition& k, double celsius, double surface, double depth,
                  double level = 0.40);

/// The depth, metres, of the intergranular oxidation an endothermic gas leaves in a carburized
/// skin: the gas's own oxygen takes manganese, chromium and silicon along the grain boundaries,
/// growing as the root of the time spent under gas, faster hotter, and faster the more of those
/// elements the steel holds. Fitted to 17 um on 8620 after 8 h at 925 C. A stage with no gas, or
/// one held at saturation in vacuum, adds none.
double oxidation_depth(const Composition& k, const std::vector<Stage>& stages, bool vacuum = false);

/// The depth past which intergranular oxidation is taken to weaken a gear tooth's skin.
inline constexpr double oxidation_limit = 20e-6;

/// The nitrogen, percent, a carbonitriding gas holds at the surface: 0.06% for each percent of
/// ammonia at 870 C, more in a cooler furnace where less of it cracks, held at 0.5%.
double nitrogen_potential(double celsius, double ammonia);

/// The hardness through a carburized case as quenched.
struct CaseHardness {
    std::vector<double> depths;
    /// HV at each depth.
    std::vector<double> hv;
    /// The share of austenite retained at each depth.
    std::vector<double> retained;

    /// The effective case depth, metres: how deep the case is at least `hv`, 550 HV by ISO 2639
    /// unless given; 0 when not even the surface is.
    double effective(double threshold = 550) const;
};

/// The hardness through a case as quenched. By Lamont's method every depth of a thin case cools
/// as the part's surface does, at the rate a Jominy bar has at `jominy` metres; each depth then
/// shows the Jominy hardness of its own carbon there, less what its retained austenite takes away:
/// the austenite left on quenching to `quench_to`, by Koistinen and Marburger, counted at 250 HV.
CaseHardness harden(const Composition& k, double grain, const Profile& carbon, double jominy,
                    double quench_to);

/// The hardness retained austenite is counted at, HV.
inline constexpr double austenite_hv = 250;

}  // namespace qw::carburize
