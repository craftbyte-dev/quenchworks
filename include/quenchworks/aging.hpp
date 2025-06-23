#pragma once

#include <optional>
#include <span>
#include <string_view>

namespace qw::aging {

/// A standard condition of 17-4 PH stainless steel: the temper it is aged at after the solution
/// treatment, and the hardness and strength it is sold to.
struct Condition {
    std::string_view name;
    /// The aging temperature, degrees Celsius, and its time.
    double celsius;
    double seconds;
    /// The least hardness, HRC, and tensile strength, pascals, AMS 5643 and ASTM A564 ask.
    double hrc;
    double tensile;
};

/// The conditions from H900 to H1150, hardest first.
std::span<const Condition> conditions();

/// A condition by name, as "H1025", in any case; empty when there is none.
std::optional<Condition> condition(std::string_view name);

/// The solution treatment, Condition A, degrees Celsius: 1040 C and cooled to under 30 C.
inline constexpr double solution = 1040;

/// The hardness an aging leaves, HRC: the conditions put on Hollomon and Jaffe's parameter and
/// read between, the curve held at H900's peak below it and at H1150's above.
double aged_hrc(double celsius, double seconds);

/// The tensile strength the same aging leaves, pascals, read the same way.
double aged_tensile(double celsius, double seconds);

}  // namespace qw::aging
