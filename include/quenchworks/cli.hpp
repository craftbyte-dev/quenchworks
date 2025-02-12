#pragma once

#include <istream>
#include <ostream>
#include <string>
#include <vector>

namespace qw::cli {

/// What the program exits with: done, failed on its input, called wrongly, or done with something
/// to report, as a hardness short of its requirement.
inline constexpr int ok = 0;
inline constexpr int failed = 1;
inline constexpr int usage = 2;
inline constexpr int findings = 3;

/// The commands as the overview lists them, group by group, and every command the program has.
std::vector<std::string> listed_commands();
std::vector<std::string> all_commands();

/// Runs the program on the words after its name.
int run(const std::vector<std::string>& words, std::istream& in, std::ostream& out,
        std::ostream& err);

}  // namespace qw::cli
