#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "quenchworks/units.hpp"

namespace qw::cli {

/// A command line that cannot be run as given. It is shown with the command's usage.
class UsageError : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

/// The words after the command's name. Options are taken out as the command asks for them;
/// finish() then refuses any option nobody asked for.
class Args {
  public:
    explicit Args(std::vector<std::string> words) : words_(std::move(words)) {}

    /// Takes "--name value" or "--name=value".
    std::optional<std::string> option(std::string_view name);

    /// Takes an option that is a plain number.
    std::optional<double> number(std::string_view name);

    /// Takes an option that is a whole number from `least` to `most`. The range is checked before
    /// the number is made an int, so a huge one is refused rather than wrapped.
    std::optional<int> whole(std::string_view name, int least, int most);

    /// Takes an option that is a quantity of a kind, in its base unit.
    std::optional<double> quantity(std::string_view name, units::Kind kind);

    /// Takes "--name" on its own.
    bool flag(std::string_view name);

    /// The words left, at least `least` and at most `most` of them.
    std::vector<std::string> finish(std::size_t least, std::size_t most);

  private:
    std::vector<std::string> words_;
};

}  // namespace qw::cli
