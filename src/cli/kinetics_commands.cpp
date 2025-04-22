#include <cmath>
#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/kinetics.hpp"
#include "quenchworks/svg.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {
namespace {

using units::Kind;

std::string seconds(double s) {
    if (!std::isfinite(s) || s > 1e7) {
        return "";
    }
    return units::duration(s);
}

std::string share(double f) {
    return text::fixed(100 * f, 0);
}

}  // namespace

int ttt_command(Args& args, Streams& io) {
    double step = args.quantity("step", Kind::difference).value_or(25);
    auto drawing = args.option("svg");
    Steel s = load_steel(args);
    if (!(step >= 5 && step <= 100)) {
        throw UsageError("--step runs from 5 to 100 degrees");
    }
    kinetics::Limits l = kinetics::limits(s.composition);
    io.out << s.name << ", ASTM grain " << text::fixed(s.grain, 1) << ": Ae3 "
           << units::show(l.ae3, Kind::temperature) << ", Ae1 "
           << units::show(l.ae1, Kind::temperature) << ", Bs "
           << units::show(l.bs, Kind::temperature) << ", Ms "
           << units::show(l.ms, Kind::temperature) << "\n\n";
    text::Table t({units::unit_of(Kind::temperature), "ferrite starts", "pearlite starts",
                   "pearlite ends", "bainite starts", "bainite ends"});
    for (const kinetics::Row& r : kinetics::diagram(s.composition, s.grain, step)) {
        t.row({units::figure(r.celsius, Kind::temperature), seconds(r.start[0]),
               seconds(r.start[1]), seconds(r.finish[1]), seconds(r.start[2]),
               seconds(r.finish[2])});
    }
    io.out << t.str() << "\nstarts at 1% and ends at 99% of what each reaction can make\n";
    if (drawing) {
        svg::Chart c;
        c.title = "isothermal transformation of " + s.name;
        c.x_label = "seconds held";
        c.y_label = std::string("temperature, ") + units::unit_of(Kind::temperature);
        c.log_x = true;
        c.x_min = 0.1;
        c.x_max = 1e6;
        auto rows = kinetics::diagram(s.composition, s.grain, step / 5);
        struct Curve {
            const char* name;
            int phase;
            bool start;
            const char* colour;
        };
        for (Curve cv : {Curve{"ferrite starts", 0, true, "#3d7a3d"},
                         Curve{"pearlite starts", 1, true, "#1f6f8b"},
                         Curve{"pearlite ends", 1, false, "#1f6f8b"},
                         Curve{"bainite starts", 2, true, "#b0413e"},
                         Curve{"bainite ends", 2, false, "#b0413e"}}) {
            svg::Series line{cv.name, {}, {}, cv.colour, !cv.start};
            for (const kinetics::Row& r : rows) {
                double when = cv.start ? r.start[cv.phase] : r.finish[cv.phase];
                if (std::isfinite(when) && when >= 0.1 && when <= 1e6) {
                    line.x.push_back(when);
                    line.y.push_back(units::express(r.celsius, units::unit_of(Kind::temperature),
                                                    Kind::temperature));
                }
            }
            if (!line.x.empty()) {
                c.series.push_back(line);
            }
        }
        c.levels.push_back(
            {units::express(l.ms, units::unit_of(Kind::temperature), Kind::temperature), "Ms"});
        c.y_min = units::express(std::max(l.ms - 50, 0.0), units::unit_of(Kind::temperature),
                                 Kind::temperature);
        c.y_max = units::express(l.ae3 + 20, units::unit_of(Kind::temperature), Kind::temperature);
        save(*drawing, c.str());
    }
    return ok;
}

int cct_command(Args& args, Streams& io) {
    double from = args.quantity("from", Kind::temperature).value_or(850);
    Steel s = load_steel(args);
    io.out << s.name << " cooled from " << units::show(from, Kind::temperature)
           << " at steady rates\n\n";
    text::Table t({std::string(units::unit_of(Kind::rate)) + " at 700", "ferrite %", "pearlite %",
                   "bainite %", "martensite %", "austenite %", "HV", "HRC"});
    for (double rate : {300.0, 100.0, 50.0, 20.0, 10.0, 5.0, 2.0, 1.0, 0.5, 0.2, 0.1, 0.05}) {
        kinetics::Phases p = kinetics::at_rate(s.composition, s.grain, rate, from);
        double hv = kinetics::hardness(s.composition, p, rate);
        auto hrc = hardness::from_vickers(hv, hardness::Scale::hrc);
        t.row({text::fixed(units::express(rate, units::unit_of(Kind::rate), Kind::rate),
                           rate < 1 ? 2 : 0),
               share(p.ferrite), share(p.pearlite), share(p.bainite), share(p.martensite),
               share(p.austenite), text::fixed(hv, 0), hrc ? text::fixed(*hrc, 1) : "<20"});
    }
    io.out << t.str() << "\nphases by Li and others with the additivity rule; hardness by "
           << "Maynier, Jungmann and Dollet\n";
    return ok;
}

}  // namespace qw::cli
