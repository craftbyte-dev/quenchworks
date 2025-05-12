#include "quenchworks/austemper.hpp"

#include <algorithm>

#include "quenchworks/error.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/quench.hpp"

namespace qw::austemper {

Plan plan(const Composition& k, double grain, cooling::Shape shape, double size, double bath,
          double from, double severity) {
    kinetics::Limits l = kinetics::limits(k);
    if (!(from > bath + 100)) {
        throw InputError("the part goes into the bath from well above it");
    }
    Plan p{};
    p.bath = bath;
    p.ms = l.ms;
    p.bs = l.bs;
    // cool until the centre is within 10 degrees of the bath
    cooling::Run run = cooling::cool(shape, size, coefficient(severity), from, bath, bath + 10);
    p.equalized = run.time_to(run.centre(), bath + 10);
    std::vector<double> temps;
    for (const auto& moment : run.temps) {
        temps.push_back(moment[run.centre()]);
    }
    // the reactions only count until the bath, where the hold takes over
    kinetics::Phases ph = kinetics::transform(k, grain, run.times, temps);
    p.on_the_way = ph.ferrite + ph.pearlite;
    p.bainite_starts = kinetics::time_to(kinetics::Phase::bainite, k, grain, bath, 0.01);
    p.bainite_ends = kinetics::time_to(kinetics::Phase::bainite, k, grain, bath, 0.99);
    p.hardness = jominy::martensite_hrc(k.carbon()) - 0.1 * std::max(bath - l.ms, 0.0);
    return p;
}

}  // namespace qw::austemper
