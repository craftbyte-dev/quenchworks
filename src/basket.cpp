#include "quenchworks/basket.hpp"

#include <algorithm>
#include <cmath>

#include "quenchworks/error.hpp"

namespace qw::basket {
namespace {

int fits(double room, double each, double gap) {
    // n parts and n - 1 gaps in the room
    return std::max(0, static_cast<int>(std::floor((room + gap) / (each + gap) + 1e-9)));
}

}  // namespace

double least_gap(double diameter) {
    return std::max(diameter / 3, 0.005);
}

Fill fill(double length, double width, double height, double diameter, double part_length,
          double gap) {
    if (!(length > 0 && width > 0 && height > 0 && diameter > 0 && part_length > 0)) {
        throw InputError("a basket and its parts have some size");
    }
    double g = std::max(gap, least_gap(diameter));
    Fill standing{Way::standing, fits(width, diameter, g), fits(length, diameter, g),
                  fits(height, part_length, g)};
    Fill lying{Way::lying, fits(width, diameter, g), fits(length, part_length, g),
               fits(height, diameter, g)};
    if (standing.count() == 0 && lying.count() == 0) {
        throw InputError("the parts do not fit the basket either way");
    }
    return lying.count() > standing.count() ? lying : standing;
}

}  // namespace qw::basket
