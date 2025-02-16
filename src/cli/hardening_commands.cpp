#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {
namespace {

using units::Kind;

std::string hrc(double v) {
    return v < 20 ? "<20" : text::fixed(v, 1);
}

}  // namespace

int jominy_command(Args& args, Streams& io) {
    bool us = units::shown() == units::System::us;
    double to = args.quantity("to", Kind::length).value_or(us ? 2 * 0.0254 : 0.050);
    double step = args.quantity("step", Kind::length).value_or(us ? 0.0254 / 8 : 0.0025);
    auto wanted = args.number("hardness");
    Steel s = load_steel(args);
    if (!(to > jominy::first && to <= 0.1)) {
        throw UsageError("--to runs from 1.5 mm to 100 mm along the bar");
    }
    if (!(step >= 0.0005 && step <= to)) {
        throw UsageError("--step is at least 0.5 mm and no longer than the bar");
    }
    io.out << s.name << ": " << s.composition.str() << ", ASTM grain " << text::fixed(s.grain, 1)
           << "\n\n";
    text::Table t({units::unit_of(Kind::length), "J 1/16 in", "HRC"});
    for (const jominy::Point& p : jominy::curve(s.composition, s.grain, to, step)) {
        t.row({units::figure(p.distance, Kind::length), text::fixed(p.distance / 0.0254 * 16, 1),
               hrc(p.hrc)});
    }
    io.out << t.str() << "\n";
    double half = jominy::half_martensite_hrc(s.composition.carbon());
    io.out << "martensite " << text::fixed(jominy::martensite_hrc(s.composition.carbon()), 1)
           << " HRC; half martensite " << text::fixed(half, 1) << " HRC";
    if (auto d = jominy::distance_to(s.composition, s.grain, half)) {
        io.out << ", reached at " << units::show(*d, Kind::length);
    } else {
        io.out << ", not reached in " << units::show(0.080, Kind::length);
    }
    io.out << "\n";
    if (wanted) {
        auto d = jominy::distance_to(s.composition, s.grain, *wanted);
        if (d) {
            io.out << text::fixed(*wanted, 1) << " HRC is held to " << units::show(*d, Kind::length)
                   << " from the quenched end\n";
        } else if (jominy::hardness_at(s.composition, s.grain, jominy::first) < *wanted) {
            io.out << "not even the quenched end reaches " << text::fixed(*wanted, 1) << " HRC\n";
            return findings;
        } else {
            io.out << "the whole bar holds " << text::fixed(*wanted, 1) << " HRC\n";
        }
    }
    return ok;
}

}  // namespace qw::cli
