#include <cmath>
#include <optional>
#include <string>

#include "commands.hpp"
#include "quenchworks/austemper.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/kinetics.hpp"
#include "quenchworks/quench.hpp"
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

// a time that may be beyond any furnace's patience
std::string patience(double s) {
    if (!std::isfinite(s)) {
        return "never";
    }
    return s > 8.64e6 ? "over 100 days" : units::duration(s);
}

std::string share(double f) {
    return text::fixed(100 * f, 0);
}

}  // namespace

int ttt_command(Args& args, Streams& io) {
    double step = args.quantity("step", Kind::difference).value_or(25);
    auto drawing = args.option("svg");
    bool as_csv = args.flag("csv");
    Steel s = load_steel(args);
    if (!(step >= 5 && step <= 100)) {
        throw UsageError("--step runs from 5 to 100 degrees");
    }
    kinetics::Limits l = kinetics::limits(s.composition);
    if (!as_csv) {
        io.out << s.name << ", ASTM grain " << text::fixed(s.grain, 1) << ": Ae3 "
               << units::show(l.ae3, Kind::temperature) << ", Ae1 "
               << units::show(l.ae1, Kind::temperature) << ", Bs "
               << units::show(l.bs, Kind::temperature) << ", Ms "
               << units::show(l.ms, Kind::temperature) << "\n\n";
    }
    text::Table t({units::unit_of(Kind::temperature), "ferrite starts", "pearlite starts",
                   "pearlite ends", "bainite starts", "bainite ends"});
    for (const kinetics::Row& r : kinetics::diagram(s.composition, s.grain, step)) {
        t.row({units::figure(r.celsius, Kind::temperature), seconds(r.start[0]),
               seconds(r.start[1]), seconds(r.finish[1]), seconds(r.start[2]),
               seconds(r.finish[2])});
    }
    if (as_csv) {
        io.out << t.csv();
        return ok;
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
    auto drawing = args.option("svg");
    bool as_csv = args.flag("csv");
    svg::Series hard{"hardness, HV", {}, {}, "#b0413e"};
    svg::Series mart{"martensite, % times 10", {}, {}, "#1f6f8b", true};
    Steel s = load_steel(args);
    if (!as_csv) {
        io.out << s.name << " cooled from " << units::show(from, Kind::temperature)
               << " at steady rates\n\n";
    }
    text::Table t(
        {std::string(units::unit_of(Kind::rate)) + " at " + units::figure(700, Kind::temperature),
         "ferrite %", "pearlite %", "bainite %", "martensite %", "austenite %", "HV", "HRC"});
    for (double rate : {300.0, 100.0, 50.0, 20.0, 10.0, 5.0, 2.0, 1.0, 0.5, 0.2, 0.1, 0.05}) {
        kinetics::Phases p = kinetics::at_rate(s.composition, s.grain, rate, from);
        double hv = kinetics::hardness(s.composition, p, rate);
        auto hrc = hardness::from_vickers(hv, hardness::Scale::hrc);
        hard.x.push_back(rate);
        hard.y.push_back(hv);
        mart.x.push_back(rate);
        mart.y.push_back(1000 * p.martensite);
        t.row({text::fixed(units::express(rate, units::unit_of(Kind::rate), Kind::rate),
                           rate < 1 ? 2 : 0),
               share(p.ferrite), share(p.pearlite), share(p.bainite), share(p.martensite),
               share(p.austenite), text::fixed(hv, 0), hrc ? text::fixed(*hrc, 1) : "<20"});
    }
    if (as_csv) {
        io.out << t.csv();
        return ok;
    }
    io.out << t.str() << "\nphases by Li and others with the additivity rule; hardness by "
           << "Maynier, Jungmann and Dollet\n";
    if (drawing) {
        svg::Chart c;
        c.title = s.name + " cooled at steady rates";
        c.x_label = "cooling rate at 700 C, K/s";
        c.y_label = "HV";
        c.log_x = true;
        c.y_min = 0;
        c.y_max = 1000;
        c.series = {hard, mart};
        save(*drawing, c.str());
    }
    return ok;
}

int austemper_command(Args& args, Streams& io) {
    auto size = args.quantity("size", Kind::length);
    cooling::Shape shape = shape_option(args);
    auto at = args.quantity("at", Kind::temperature);
    double from = args.quantity("from", Kind::temperature).value_or(850);
    bool marquench = args.flag("martemper");
    Steel s = load_steel(args);
    if (!size) {
        throw UsageError("give the part's --size");
    }
    kinetics::Limits l = kinetics::limits(s.composition);
    double bath = at.value_or(marquench ? l.ms + 30 : l.ms + 100);
    austemper::Plan p = austemper::plan(s.composition, s.grain, shape, *size, bath, from,
                                        quenchant("salt").severity[3]);
    io.out << s.name << ", a " << units::show(*size, Kind::length) << " " << cooling::label(shape)
           << (shape == cooling::Shape::round ? " bar" : "") << " into "
           << (marquench ? "a martempering" : "an austempering") << " bath at "
           << units::show(bath, Kind::temperature) << "; Ms "
           << units::show(p.ms, Kind::temperature) << ", Bs "
           << units::show(p.bs, Kind::temperature) << "\n\n";
    io.out << "the centre comes to the bath in " << units::duration(p.equalized) << ", making "
           << share(p.on_the_way) << "% ferrite and pearlite on the way\n";
    io.out << "held there, bainite starts after " << patience(p.bainite_starts)
           << " and ends after " << patience(p.bainite_ends) << "\n";
    std::vector<std::string> found;
    if (bath <= p.ms) {
        found.push_back("the bath is under Ms; the part makes martensite in it");
    }
    if (bath >= p.bs) {
        found.push_back("the bath is over Bs; no bainite forms there");
    }
    if (p.on_the_way > 0.05) {
        found.push_back(
            "the section is too heavy for the bath: pearlite forms before it gets there");
    }
    if (marquench) {
        io.out << "take it out once the centre is there and before bainite starts, then cool it in "
                  "air to martensite\n";
        if (p.equalized > 0.8 * p.bainite_starts) {
            found.push_back("bainite starts before the centre has evened out with the bath");
        }
    } else {
        io.out << "hold " << patience(1.2 * p.bainite_ends + p.equalized)
               << " for lower bainite of " << text::fixed(p.hardness, 1) << " HRC\n";
        if (!std::isfinite(p.bainite_ends) || p.bainite_ends > 86400) {
            found.push_back("bainite takes more than a day to finish at the bath");
        }
    }
    if (found.empty()) {
        return ok;
    }
    io.out << "\n";
    for (const std::string& f : found) {
        io.out << f << "\n";
    }
    return findings;
}

}  // namespace qw::cli
