#pragma once

#include <optional>
#include <vector>

#include "quenchworks/composition.hpp"

namespace qw::jominy {

/// The as quenched hardness, HRC, of a structure that is all martensite but a thousandth, by the
/// A255 polynomial in carbon fitted to Hodge and Orehoski's data. Past 0.65% carbon the hardness
/// no longer rises, as austenite is left behind, so the curve is held there.
double martensite_hrc(double carbon);

/// The hardness, HRC, of half martensite, by the matching polynomial; this is the hardness the
/// ideal critical diameter is defined by.
double half_martensite_hrc(double carbon);

/// A point of an end quench curve: the distance from the quenched end, metres, and the hardness
/// there, HRC. A hardness under 20 is below where Rockwell C reads and is kept only to draw.
struct Point {
    double distance;
    double hrc;
};

/// The hardness at a distance from the quenched end of a Jominy bar, by Just's (1969) regression
/// in millimetres, HRC = 88 sqrt C - 0.0135 E2 sqrt C + 19 Cr + 6.3 Ni + 16 Mn + 35 Mo + 5 Si -
/// 0.82 G - 20 sqrt E + 2.11 E - 2, which holds from 6 mm on. Nearer the end the curve runs
/// straight from the martensite hardness at 1.5 mm. It is never above the martensite hardness and
/// never rises along the bar.
double hardness_at(const Composition& k, double grain, double distance);

/// The curve from 1.5 mm to `to`, every `step`.
std::vector<Point> curve(const Composition& k, double grain, double to = 0.050,
                         double step = 0.0025);

/// The distance at which the curve falls to a hardness, metres; empty when the whole bar is
/// harder, or when even the quenched end is not that hard.
std::optional<double> distance_to(const Composition& k, double grain, double hrc,
                                  double longest = 0.080);

/// How a heat's measured end quench readings stand against the prediction for its analysis.
struct Comparison {
    /// Each reading's distance, metres, measured and predicted hardness, HRC.
    std::vector<Point> measured;
    std::vector<double> predicted;
    /// The mean of measured less predicted, and the root mean square of it, HRC.
    double bias;
    double rms;
};

/// Compares measured readings with the curve predicted for a composition; an InputError for
/// fewer than three readings.
Comparison compare(const Composition& k, double grain, const std::vector<Point>& measured);

/// The distance of the quenched end's first reading.
inline constexpr double first = 0.0015;

}  // namespace qw::jominy
