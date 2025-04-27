#pragma once

#include <vector>

#include "quenchworks/cooling.hpp"
#include "quenchworks/grades.hpp"

namespace qw {

/// A grade weighed for a section and quench.
struct Candidate {
    const Grade* grade;
    /// Its nominal heat's hardness as quenched at the surface and the centre, HRC.
    double surface;
    double centre;
    /// Its nominal ideal critical diameter, metres.
    double di;
    /// Whether its leanest heat still brings the centre to the hardness wanted.
    bool meets;
    /// The centre's hardness from the leanest heat the grade allows, at a finer grain.
    double lean_centre = 0;
};

/// Every grade of the uses given, weighed for a section cooled as `run` was and a core hardness
/// wanted as quenched, cheapest first. A grade meets the need only when its leanest heat does,
/// since a buyer takes whatever heat the mill sends.
std::vector<Candidate> candidates(const cooling::Run& run, double core_hrc,
                                  const std::vector<Use>& uses);

/// The cheapest candidate that meets the need, or null when none does.
const Candidate* cheapest(const std::vector<Candidate>& list);

}  // namespace qw
