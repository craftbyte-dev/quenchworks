#pragma once

#include <string>
#include <vector>

#include "quenchworks/composition.hpp"
#include "quenchworks/grades.hpp"

namespace qw {

/// A point of a hardenability band: the distance from the quenched end, metres, and the least
/// and most hardness a heat of the grade shows there, HRC.
struct BandPoint {
    double distance;
    double low;
    double high;
};

/// The spread of hardenability a grade allows, as an H band: every heat of it falls between the
/// curve of its leanest chemistry at a fine grain and the curve of its richest at a coarse one.
struct Band {
    /// The ideal critical diameter of the leanest and the richest heat, metres.
    double di_low;
    double di_high;
    /// The grain sizes the two ends are taken at.
    double grain_fine;
    double grain_coarse;
    std::vector<BandPoint> points;
};

/// The grade's band from the quenched end to `to`, every `step`. The leanest heat is taken a grain
/// size finer than the grade is made to and the richest two coarser, which is the spread a fine
/// grained practice allows.
Band band(const Grade& g, double to = 0.050, double step = 0.0025);

/// What in a heat's analysis lies outside its grade's range, one line for each element, as
/// "Cr 1.15% is over the 1.10% the grade allows". Empty when the heat is within its grade.
std::vector<std::string> outside(const Grade& g, const Composition& heat);

/// Where a heat sits within its grade's band at a distance, from 0 at the low curve to 1 at the
/// high; below 0 or over 1 when it falls outside the band.
double place_in_band(const Grade& g, const Composition& heat, double distance);

}  // namespace qw
