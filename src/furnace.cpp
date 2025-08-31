#include "quenchworks/furnace.hpp"

#include <algorithm>
#include <cmath>

#include "quenchworks/error.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/units.hpp"

namespace qw::furnace {

double radiant(double surface, double furnace_c, double emissivity) {
    if (!(emissivity > 0 && emissivity <= 1)) {
        throw InputError("an emissivity lies between 0 and 1");
    }
    double ts = units::kelvin(surface);
    double tf = units::kelvin(furnace_c);
    return emissivity * stefan * (ts * ts + tf * tf) * (ts + tf);
}

HeatUp heat_up(cooling::Shape shape, double size, double furnace_c, double start, double emissivity,
               double convection, double within) {
    if (!(within > 0) || furnace_c - within <= start) {
        throw InputError("the furnace is hotter than the part by more than how near it must come");
    }
    if (!(convection >= 0)) {
        throw InputError("convection takes no less than nothing");
    }
    double target = furnace_c - within;
    cooling::Run run = cooling::heat(
        shape, size,
        [&](double surface) { return radiant(surface, furnace_c, emissivity) + convection; }, start,
        furnace_c, target);
    HeatUp h{};
    h.surface = run.reached(run.surface(), target);
    h.centre = run.reached(run.centre(), target);
    h.soak = soak_for(size);
    h.total = std::max(h.surface + h.soak, h.centre + 900);
    h.run = run;
    return h;
}

double mass(cooling::Shape shape, double size, double extent) {
    if (!(size > 0) || !(extent > 0)) {
        throw InputError("a part has some size and some length or area");
    }
    constexpr double density = 7850;
    if (shape == cooling::Shape::round) {
        return density * units::pi / 4 * size * size * extent;
    }
    return density * size * extent;
}

double power_limited(double joules, double power, double efficiency) {
    if (!(power > 0) || !(efficiency > 0 && efficiency <= 1)) {
        throw InputError("a furnace has some power and puts some share of it into the work");
    }
    return joules / (power * efficiency);
}

double heat_per_kilogram(double from, double to) {
    // the specific heat of the cooling model, 470 + 0.25 T held at 650, integrated in steps of a
    // degree
    double sum = 0;
    double lo = std::min(from, to);
    double hi = std::max(from, to);
    for (double t = lo; t < hi; t += 1) {
        double step = std::min(1.0, hi - t);
        sum += cooling::heat_capacity(t + step / 2) / 7850 * step;
    }
    return to >= from ? sum : -sum;
}

}  // namespace qw::furnace
