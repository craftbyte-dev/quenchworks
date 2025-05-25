#pragma once

#include <vector>

#include "quenchworks/csv.hpp"

namespace qw::traverse {

/// One microhardness reading of a traverse: how deep below the surface, metres, and the hardness
/// there, HV.
struct Reading {
    double depth;
    double hv;
};

/// What a traverse shows.
struct Result {
    std::vector<Reading> readings;
    /// The first reading and the mean of the last three.
    double surface;
    double core;
    /// The depth the hardness falls to the threshold, metres, by interpolating between readings;
    /// 0 when not even the first reading is that hard.
    double effective;
    /// The depth the hardness comes within 20 HV of the core, where the case ends.
    double total;
    /// The readings that stand more than 60 HV off the mean of their neighbours, which a heat
    /// treater looks at again before trusting them.
    std::vector<Reading> doubtful;
};

/// Reads a traverse table with columns `depth` and `hv`, the depth in metres, sorted by depth.
std::vector<Reading> readings(const csv::Table& t, double metres_per_unit);

/// Judges a traverse against an effective case threshold, 550 HV by ISO 2639 unless given. Throws
/// InputError for fewer than four readings, or depths that do not rise.
Result evaluate(const std::vector<Reading>& readings, double threshold = 550);

}  // namespace qw::traverse
