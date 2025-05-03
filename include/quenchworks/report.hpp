#pragma once

#include <string>

#include "quenchworks/job.hpp"
#include "quenchworks/treat.hpp"

namespace qw {

/// A job and what it does written up in Markdown for the shop floor and the customer: the steel
/// and its analysis, its critical temperatures, the steps in order, the hardness through the part
/// as quenched and finished, the case when it is carburized, and what was found. Quantities are in
/// the units being shown.
std::string report(const Job& job, const Treated& t);

}  // namespace qw
