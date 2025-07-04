#pragma once

#include <optional>
#include <string>

#include "quenchworks/job.hpp"

namespace qw::planner {

/// A heat treatment chosen for a part: the job that does it and what it leaves.
struct Choice {
    Job job;
    /// The final hardness at the surface and the centre, HV.
    double surface;
    double centre;
};

/// Chooses how to harden and temper a grade's part to a surface hardness and, when asked, a
/// core hardness: austenitized 15 degrees into the steel's range, or the middle of a tool steel's,
/// soaked by the shop rule, quenched in the gentlest of oil, fast oil, polymer, water and brine at
/// rising agitation that brings the core where it is wanted without a high risk of cracking, and
/// tempered for two hours at the temperature that brings the surface to the middle of its range.
/// Empty when no quench in the list does it.
std::optional<Choice> choose(const std::string& grade, cooling::Shape shape, double size,
                             const Requirement& surface,
                             const std::optional<Requirement>& core = std::nullopt);

/// A job written out as the ini file read_job reads.
std::string write(const Job& job);

}  // namespace qw::planner
