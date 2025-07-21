#pragma once

#include <optional>
#include <vector>

namespace qw::stats {

/// A sample of readings summed up.
struct Summary {
    std::size_t count;
    double mean;
    /// The sample standard deviation, n - 1 under the root.
    double deviation;
    double least;
    double most;
};

/// Sums up readings; an InputError for fewer than two.
Summary summarize(const std::vector<double>& readings);

/// The process capability against limits: Cp, the spread the limits allow over six deviations,
/// and Cpk, the nearer limit's distance from the mean over three. Either limit may be missing,
/// when only Cpk on the other side means anything. Empty when the readings do not vary.
struct Capability {
    std::optional<double> cp;
    double cpk;
};

std::optional<Capability> capability(const Summary& s, std::optional<double> low,
                                     std::optional<double> high);

/// The Cpk a production process is held to.
inline constexpr double wanted_cpk = 1.33;

}  // namespace qw::stats
