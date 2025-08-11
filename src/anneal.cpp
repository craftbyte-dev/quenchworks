#include "quenchworks/anneal.hpp"

#include <algorithm>
#include <array>

#include "quenchworks/critical.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/kinetics.hpp"
#include "quenchworks/quench.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::anneal {
namespace {

constexpr std::array<std::string_view, 4> names{"normalize", "full", "spheroidize", "subcritical"};

// cooled in the furnace at 20 degrees an hour to 650 C, in the units being shown
std::string furnace_cool() {
    return "in the furnace at " + units::show(20, units::Kind::difference) + " an hour to " +
           units::show(650, units::Kind::temperature) + ", then in air";
}

}  // namespace

std::string_view label(Cycle c) {
    return names[static_cast<std::size_t>(c)];
}

Cycle cycle(std::string_view word) {
    std::string w = text::lower(text::trim(word));
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (names[i] == w || (w == "anneal" && i == 1)) {
            return static_cast<Cycle>(i);
        }
    }
    throw InputError("no cycle " + std::string(word) +
                     "; try normalize, full, spheroidize or subcritical");
}

Plan plan(const Composition& k, double grain, Cycle c, cooling::Shape shape, double size) {
    Critical cr = critical(k);
    Plan p{};
    p.cycle = c;
    p.hold = soak_for(size);
    double top = cr.hypereutectoid ? cr.acm : cr.ac3;
    switch (c) {
        case Cycle::normalize: {
            p.celsius = std::min(top + 55, 950.0);
            Quench air = make_quench("air", "none");
            cooling::Run run = cooling::cool(shape, size, air.h(), p.celsius, 25, 300);
            p.rate = run.rate_at(run.centre(), 700);
            p.cooling = "in still air";
            break;
        }
        case Cycle::full:
            p.celsius = (cr.hypereutectoid ? cr.ac1 : cr.ac3) + 30;
            p.rate = 20.0 / 3600;
            p.cooling = furnace_cool();
            break;
        case Cycle::spheroidize:
            p.celsius = cr.ac1 - 20;
            p.hold = std::max(p.hold, 3600 * (8 + 16 * std::min(k.carbon(), 1.0)));
            p.rate = 20.0 / 3600;
            p.cooling = furnace_cool();
            break;
        case Cycle::subcritical:
            p.celsius = cr.ac1 - 50;
            p.rate = 0.05;
            p.cooling = "in air";
            break;
    }
    if (c == Cycle::subcritical) {
        // a subcritical anneal recovers cold work but does not change the phases
        p.hv = kinetics::hardness(k, kinetics::at_rate(k, grain, 0.01), 0.01);
        return p;
    }
    kinetics::Phases ph = kinetics::at_rate(k, grain, p.rate, p.celsius);
    p.hv = kinetics::hardness(k, ph, p.rate);
    if (c == Cycle::spheroidize) {
        p.hv *= 0.9;
    }
    return p;
}

}  // namespace qw::anneal
