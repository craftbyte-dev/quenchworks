#pragma once

#include <span>
#include <string>
#include <vector>

#include "quenchworks/csv.hpp"

namespace qw::survey {

/// A furnace class of AMS 2750: how far from its setpoint the working zone may run, and how far
/// its control instrument may read from a test instrument at the same point, kelvin.
struct FurnaceClass {
    int number;
    double uniformity;
    double accuracy;
};

/// The six classes, tightest first: plus or minus 3, 6, 8, 10, 14 and 28 degrees, with system
/// accuracy of 1.1, 1.7, 2.2, 2.2, 2.8 and 5.6 degrees.
std::span<const FurnaceClass> classes();

/// A class by its number; an InputError when there is no such class.
const FurnaceClass& furnace_class(int number);

/// One thermocouple's readings through the soak.
struct Sensor {
    std::string name;
    double least;
    double most;
};

/// What a temperature uniformity survey found.
struct Result {
    double setpoint;
    std::vector<Sensor> sensors;
    /// The coldest and hottest readings of any sensor through the soak, and which sensor.
    double cold;
    double hot;
    std::string cold_sensor;
    std::string hot_sensor;
    /// The tightest class whose tolerance holds both, or 0 when none does.
    int achieved;
    /// How many readings it was judged on.
    std::size_t readings;
};

/// Judges a survey: a table with a column `time`, in minutes, and a column for each sensor, in
/// degrees Celsius, read from `from` minutes on, which is when the soak began. Throws InputError
/// when there are no sensors or no readings in the soak.
Result evaluate(const csv::Table& t, double setpoint, double from = 0);

/// Whether a system accuracy test passes for a class: the control instrument's reading, corrected,
/// against the test instrument's.
bool accurate(int number, double control, double test);

/// A system accuracy test: the furnace's control instrument and a calibrated test instrument read
/// at the same point, each with the correction its calibration found, degrees.
struct Accuracy {
    double control;
    double control_correction = 0;
    double test;
    double test_correction = 0;

    /// The control system's error: what it reads, corrected, less what is truly there, as the
    /// corrected test instrument shows it.
    double difference() const { return (control + control_correction) - (test + test_correction); }
};

/// The tightest class whose system accuracy tolerance the test meets, or 0 when none does.
int accuracy_class(const Accuracy& a);

}  // namespace qw::survey
