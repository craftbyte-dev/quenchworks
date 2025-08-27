#pragma once

// The steps treat() takes a job through, kept apart so treat.cpp reads as the order they come in.

#include <optional>
#include <string>
#include <vector>

#include "quenchworks/critical.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/tempering.hpp"
#include "quenchworks/toolsteel.hpp"
#include "quenchworks/treat.hpp"

namespace qw::steps {

/// A temperature in the units shown, as "845 C".
std::string temp(double c);

/// A hardness on a requirement's scale, or in HV when that scale does not reach it.
std::string hrc_or_hv(double hv, hardness::Scale scale);

/// The austenitize against a tool steel's makers' range.
void check_tool_austenitize(const Job& job, const toolsteel::Data& d,
                            std::vector<std::string>& out);

/// The austenitize and soak against the steel's critical temperatures and the section.
void check_austenitize(const Job& job, const Critical& c, std::vector<std::string>& out);

/// The carbon and any nitrogen through a carburized case, its hardness and its checks.
void carburize_case(const Job& job, Treated& t, const std::vector<tempering::Step>& steps,
                    std::vector<std::string>& out);

/// What to do about a through hardened surface out of its range.
void suggest(const Job& job, Treated& t, const std::optional<toolsteel::Data>& tool);

/// The bainite an austempered part finishes as, and its checks.
void austempered(const Job& job, Treated& t, std::vector<std::string>& out);

}  // namespace qw::steps
