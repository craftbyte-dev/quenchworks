#pragma once

#include <string>
#include <string_view>

namespace qw::units {

/// What a quantity measures, and so which units it may be written in. Every quantity is held in
/// SI: metres, degrees Celsius, kelvin for a difference, seconds, kilograms, kelvin a second, watts
/// per square metre and kelvin, and watts.
enum class Kind { length, temperature, difference, time, mass, rate, coefficient, power };

/// A quantity read into its held unit. A bare number is taken in the unit a heat treater quotes
/// it in: millimetres, degrees Celsius, kelvin, hours, kilograms, kelvin a second, W/m2K and kW.
/// Throws InputError naming the text when it is neither a number nor a number with a unit of the
/// kind.
double parse(std::string_view text, Kind kind);

/// Whether a unit is one a kind may be written in, as "in" for a length.
bool knows(std::string_view unit, Kind kind);

/// A quantity in its held unit, expressed in another unit of the same kind.
double express(double held, std::string_view unit, Kind kind);

/// The name of a kind, as "temperature".
const char* name(Kind kind);

/// The units quantities are shown to people in: metric, or the US customary units of an American
/// heat treat shop.
enum class System { si, us };

/// Shows quantities in one system for as long as it lives, on this thread, then puts back the
/// system they were shown in before.
class ShowIn {
  public:
    explicit ShowIn(System system);
    ~ShowIn();
    ShowIn(const ShowIn&) = delete;
    ShowIn& operator=(const ShowIn&) = delete;

  private:
    System was_;
};

/// The system quantities are being shown in.
System shown();

/// The unit a kind is shown in, in the system being shown: mm or in, C or F.
const char* unit_of(Kind kind);

/// The number alone, in the unit of its kind, to the places that unit is read to.
std::string figure(double held, Kind kind);

/// A quantity for people, its figure and unit, as "845 C" or "1553 F".
std::string show(double held, Kind kind);

/// A time for people in the unit that reads best: seconds under two minutes, minutes under two
/// hours, hours after, as "45 s", "18 min" or "6.5 h".
std::string duration(double seconds);

/// Degrees Celsius in kelvin.
inline double kelvin(double celsius) {
    return celsius + 273.15;
}

/// Pi, kept here so every file reads it the same way.
inline constexpr double pi = 3.14159265358979323846;

/// The gas constant, J/mol K.
inline constexpr double gas_constant = 8.314462618;

}  // namespace qw::units
