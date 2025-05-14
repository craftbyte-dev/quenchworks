#include "quenchworks/relief.hpp"

#include <algorithm>
#include <cmath>

#include "quenchworks/error.hpp"
#include "quenchworks/units.hpp"

namespace qw::relief {

double larson_miller(double celsius, double seconds) {
    if (!(seconds > 0)) {
        throw InputError("a hold lasts some time");
    }
    return units::kelvin(celsius) * (20 + std::log10(seconds / 3600));
}

double remaining(double parameter) {
    return 1 / (1 + std::exp((parameter - 16800) / 600));
}

Range range(const Composition& k) {
    double cr = k[Element::Cr];
    double mo = k[Element::Mo];
    if (cr >= 2) {
        return {675, 760};
    }
    if (cr >= 0.5 || mo >= 0.4) {
        return {650, 705};
    }
    return {595, 650};
}

double hold(double thickness) {
    if (!(thickness > 0)) {
        throw InputError("a part has some thickness");
    }
    return std::max(3600.0, 3600 * thickness / 0.025);
}

double rate_limit(double thickness) {
    if (!(thickness > 0)) {
        throw InputError("a part has some thickness");
    }
    double per_hour = std::clamp(222 * 0.025 / thickness, 55.0, 222.0);
    return per_hour / 3600;
}

}  // namespace qw::relief
