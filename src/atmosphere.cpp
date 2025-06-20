#include "quenchworks/atmosphere.hpp"

#include <cmath>

#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::atmosphere {
namespace {

// log10 of the equilibrium constant of C + CO2 = 2 CO, from dG = 170700 - 174.5 T J/mol
double boudouard(double kelvin) {
    return (-170700 / (units::gas_constant * kelvin) + 174.5 / units::gas_constant) /
           std::log(10.0);
}

// log10 of the water gas shift's constant, CO + H2O = CO2 + H2
double shift(double kelvin) {
    return 2073 / kelvin - 2.029;
}

// log10 of the constant of C + 1/2 O2 = CO, from dG = -111700 - 87.65 T J/mol
double oxidation(double kelvin) {
    return (111700 / (units::gas_constant * kelvin) + 87.65 / units::gas_constant) / std::log(10.0);
}

void check_temperature(double celsius) {
    if (!(celsius >= 750 && celsius <= 1100)) {
        throw InputError("a carburizing atmosphere is read between 750 and 1100 C, not " +
                         text::fixed(celsius, 0) + " C");
    }
}

void check_gas(const Carrier& g) {
    if (!(g.co > 0 && g.co < 1 && g.h2 > 0 && g.h2 < 1 && g.co + g.h2 <= 1)) {
        throw InputError("a carrier holds some CO and some H2, together no more than all of it");
    }
}

}  // namespace

Carrier carrier(std::string_view name) {
    std::string n = text::lower(text::trim(name));
    if (n == "endo" || n == "endothermic") {
        return {0.20, 0.40};
    }
    if (n == "methanol") {
        return {1.0 / 3, 2.0 / 3};
    }
    if (n == "nm40") {
        return {0.20, 0.40};
    }
    throw InputError("no carrier " + std::string(name) + "; try endo, methanol or nm40");
}

double water_vapour(double dew) {
    if (!(dew >= -80 && dew <= 60)) {
        throw InputError("a dew point is read from -80 to 60 C");
    }
    double hpa = dew >= 0 ? 6.1121 * std::exp((18.678 - dew / 234.5) * (dew / (257.14 + dew)))
                          : 6.1115 * std::exp((23.036 - dew / 333.7) * (dew / (279.82 + dew)));
    return hpa / 1013.25;
}

double activity_from_co2(double celsius, double co, double co2) {
    check_temperature(celsius);
    if (!(co > 0) || !(co2 > 0)) {
        throw InputError("the gas holds some CO and some CO2");
    }
    double k = std::pow(10.0, boudouard(units::kelvin(celsius)));
    return co * co / (k * co2);
}

double activity_from_dew_point(double celsius, double dew, Carrier gas) {
    check_temperature(celsius);
    check_gas(gas);
    double h2o = water_vapour(dew);
    double co2 = std::pow(10.0, shift(units::kelvin(celsius))) * gas.co * h2o / gas.h2;
    return activity_from_co2(celsius, gas.co, co2);
}

double activity_from_probe(double celsius, double mv, Carrier gas) {
    check_temperature(celsius);
    check_gas(gas);
    if (!(mv > 800 && mv < 1400)) {
        throw InputError("a carburizing oxygen probe reads between 800 and 1400 mV");
    }
    double t = units::kelvin(celsius);
    // E = 0.0496 T log10(0.209 / pO2), in millivolts
    double o2 = 0.209 * std::pow(10.0, -mv / (0.0496 * t));
    return gas.co / (std::pow(10.0, oxidation(t)) * std::sqrt(o2));
}

double activity_of(double celsius, double carbon) {
    if (!(carbon > 0)) {
        throw InputError("an activity is of some carbon");
    }
    double t = units::kelvin(celsius);
    return std::pow(10.0, 2300 / t - 2.21 + 0.15 * carbon + std::log10(carbon));
}

double carbon_at(double celsius, double activity) {
    check_temperature(celsius);
    if (!(activity > 0)) {
        throw InputError("an activity of carbon is more than nothing");
    }
    double a = std::min(activity, 1.0);
    double lo = 1e-4;
    double hi = 2.5;
    for (int i = 0; i < 80; ++i) {
        double mid = (lo + hi) / 2;
        (activity_of(celsius, mid) < a ? lo : hi) = mid;
    }
    return (lo + hi) / 2;
}

double probe_for(double celsius, double activity, Carrier gas) {
    check_temperature(celsius);
    check_gas(gas);
    if (!(activity > 0)) {
        throw InputError("an activity of carbon is more than nothing");
    }
    double t = units::kelvin(celsius);
    // a = CO / (K sqrt(pO2)), so pO2 = (CO / (K a))^2, and E = 0.0496 T log10(0.209 / pO2)
    double root = gas.co / (std::pow(10.0, oxidation(t)) * activity);
    return 0.0496 * t * std::log10(0.209 / (root * root));
}

double dew_point_for(double celsius, double carbon, Carrier gas) {
    double want = activity_of(celsius, carbon);
    if (want >= 1) {
        throw ProcessError("a potential of " + text::fixed(carbon, 2) +
                           "% saturates the austenite at " + text::fixed(celsius, 0) + " C");
    }
    double lo = -60;
    double hi = 40;
    for (int i = 0; i < 80; ++i) {
        double mid = (lo + hi) / 2;
        // a wetter gas carburizes less
        (activity_from_dew_point(celsius, mid, gas) > want ? lo : hi) = mid;
    }
    return (lo + hi) / 2;
}

}  // namespace qw::atmosphere
