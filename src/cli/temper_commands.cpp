#include <string>

#include "commands.hpp"
#include "quenchworks/aging.hpp"
#include "quenchworks/anneal.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/relief.hpp"
#include "quenchworks/tempering.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/toolsteel.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {
namespace {

using units::Kind;

std::string as_hrc(double hv) {
    return hardness::hrc_text(hv, "under 20") + " HRC";
}

}  // namespace

int temper_command(Args& args, Streams& io) {
    auto at = args.quantity("at", Kind::temperature);
    double seconds = args.quantity("for", Kind::time).value_or(7200);
    int times = args.whole("times", 1, 4).value_or(1);
    auto from = args.number("from");
    auto wanted = args.number("hardness");
    bool as_json = args.flag("json");
    bool table = args.flag("table");
    Steel s = load_steel(args);
    if (table) {
        const Grade* g = find_grade(s.name);
        auto curve = g ? toolsteel::find(g->name) : std::nullopt;
        double q =
            from.value_or(curve ? curve->quenched : jominy::martensite_hrc(s.composition.carbon()));
        double quenched_hv = hardness::to_vickers({std::min(q, 68.0), hardness::Scale::hrc});
        io.out << s.name << " from " << text::fixed(q, 1) << " HRC as quenched, HRC after\n\n";
        std::vector<double> hours{0.5, 1, 2, 4, 8};
        std::vector<std::string> head{units::unit_of(Kind::temperature)};
        for (double h : hours) {
            head.push_back(units::duration(h * 3600));
        }
        text::Table t(head);
        for (double c = 150; c <= 650 + 1e-9; c += 50) {
            std::vector<std::string> row{units::figure(c, Kind::temperature)};
            for (double h : hours) {
                double p = tempering::parameter(c, h * 3600);
                double hv = curve ? hardness::to_vickers(
                                        {toolsteel::tempered(*curve, p), hardness::Scale::hrc})
                                  : tempering::tempered(s.composition, quenched_hv, p);
                row.push_back(hardness::hrc_text(hv));
            }
            t.row(row);
        }
        io.out << t.str();
        return ok;
    }
    if (at.has_value() == wanted.has_value()) {
        throw UsageError("give the temperature --at, or the --hardness wanted");
    }
    const Grade* named = find_grade(s.name);
    auto known = named ? toolsteel::find(named->name) : std::nullopt;
    double q_hrc =
        from.value_or(known ? known->quenched : jominy::martensite_hrc(s.composition.carbon()));
    double quenched = hardness::to_vickers({q_hrc, hardness::Scale::hrc});
    if (!as_json) {
        io.out << s.name << " from " << text::fixed(q_hrc, 1) << " HRC as quenched\n\n";
    }
    const Grade* g = find_grade(s.name);
    std::optional<toolsteel::Data> data;
    if (g) {
        data = toolsteel::find(g->name);
    }
    bool tool = g && g->use == Use::tool && !data;
    if (at) {
        std::vector<tempering::Step> steps(static_cast<std::size_t>(times), {*at, seconds});
        double p = tempering::combined(steps);
        double hv = tempering::tempered(s.composition, quenched, p);
        if (data) {
            hv = hardness::to_vickers({toolsteel::tempered(*data, p), hardness::Scale::hrc});
        }
        if (as_json) {
            json::Value v = document("temper");
            v.put("steel", s.name).put("quenched_hrc", q_hrc).put("at_c", *at);
            v.put("for_s", seconds).put("times", times).put("parameter", p);
            v.put("tempered_hv", hv);
            if (auto hrc = hardness::from_vickers(hv, hardness::Scale::hrc)) {
                v.put("tempered_hrc", *hrc);
            }
            v.put("from_makers_curve", data.has_value());
            json::Value found = json::Value::array();
            for (const std::string& f : tempering::cautions(s.composition, steps)) {
                found.add(f);
            }
            v.put("cautions", found);
            io.out << v.str();
            return found.str() == "[]\n" ? ok : findings;
        }
        io.out << (times > 1 ? std::to_string(times) + " tempers of " : "")
               << units::duration(seconds) << " at " << units::show(*at, Kind::temperature)
               << ": parameter " << text::fixed(p, 0) << "\n";
        io.out << "tempered to " << as_hrc(hv) << ", " << text::fixed(hv, 0) << " HV\n\n";
        text::Table t({"the same temper", "takes"});
        for (double other : {*at - 50, *at - 25, *at + 25}) {
            if (other <= 100) {
                continue;
            }
            t.row({"at " + units::show(other, Kind::temperature),
                   units::duration(tempering::time_for(p, other))});
        }
        io.out << t.str();
    } else if (data) {
        auto c = toolsteel::temperature_for(*data, *wanted);
        if (!c) {
            io.out << "no temper on " << data->grade << "'s curve brings it to "
                   << text::fixed(*wanted, 1) << " HRC\n";
            return findings;
        }
        io.out << "temper twice for 2.0 h at " << units::show(*c, Kind::temperature) << " for "
               << text::fixed(*wanted, 1)
               << " HRC, the hottest temper on the curve that leaves it that hard\n";
    } else {
        double hv = hardness::to_vickers({*wanted, hardness::Scale::hrc});
        auto p = tempering::parameter_for(s.composition, quenched, hv);
        if (!p) {
            io.out << "no temper brings it to " << text::fixed(*wanted, 1) << " HRC: it is "
                   << (hv >= quenched ? "no harder as quenched" : "softer than annealed") << "\n";
            return findings;
        }
        double c = tempering::temperature_for(*p, seconds);
        io.out << "temper " << units::duration(seconds) << " at "
               << units::show(c, Kind::temperature) << " for " << text::fixed(*wanted, 1)
               << " HRC, a parameter of " << text::fixed(*p, 0) << "\n";
        if (c > 700) {
            io.out << "that is too hot to temper at; take a softer hardness or a longer time\n";
            return findings;
        }
    }
    if (at) {
        std::vector<tempering::Step> steps(static_cast<std::size_t>(times), {*at, seconds});
        std::vector<std::string> found = tempering::cautions(s.composition, steps);
        if (!found.empty()) {
            io.out << "\n";
            for (const std::string& f : found) {
                io.out << f << "\n";
            }
            return findings;
        }
    }
    if (tool) {
        io.out << "\na tool steel hardens again as it tempers; the low alloy model does not hold "
                  "for it, so go by its maker's tempering curve\n";
    }
    if (data) {
        io.out << "\nread off the tempering curve " << data->grade << "'s makers publish\n";
    }
    return ok;
}

int relieve_command(Args& args, Streams& io) {
    auto thickness = args.quantity("thickness", Kind::length);
    auto at = args.quantity("at", Kind::temperature);
    auto time = args.quantity("for", Kind::time);
    auto tempered_at = args.quantity("tempered-at", Kind::temperature);
    Steel s = load_steel(args);
    if (!thickness) {
        throw UsageError("give the part's --thickness");
    }
    relief::Range r = relief::range(s.composition);
    double t = at.value_or((r.low + r.high) / 2);
    double hold = time.value_or(relief::hold(*thickness));
    double p = relief::larson_miller(t, hold);
    io.out << s.name << ", " << units::show(*thickness, Kind::length) << " thick, relieved "
           << units::duration(hold) << " at " << units::show(t, Kind::temperature) << "\n\n";
    io.out << "the steel is relieved from " << units::show(r.low, Kind::temperature) << " to "
           << units::show(r.high, Kind::temperature) << "; the codes hold "
           << units::duration(relief::hold(*thickness)) << " for this thickness\n";
    double rate = relief::rate_limit(*thickness);
    io.out << "heat and cool above " << units::show(425, Kind::temperature) << " no faster than "
           << text::fixed(units::express(rate, units::unit_of(Kind::rate), Kind::rate) * 3600, 0)
           << " " << units::unit_of(Kind::temperature) << " an hour\n";
    io.out << "Larson Miller parameter " << text::fixed(p, 0) << ": about "
           << text::fixed(100 * (1 - relief::remaining(p)), 0) << "% of the residual stress goes\n";
    std::vector<std::string> found;
    if (t < r.low - 10 || t > r.high + 10) {
        found.push_back("the relief is outside the range for this steel");
    }
    if (hold < 0.9 * relief::hold(*thickness)) {
        found.push_back("the hold is shorter than the codes ask for this thickness");
    }
    if (tempered_at && t > *tempered_at - 25) {
        found.push_back("the relief is within 25 degrees of the temper at " +
                        units::show(*tempered_at, Kind::temperature) +
                        "; the part will soften, so relieve it cooler");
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

int anneal_command(Args& args, Streams& io) {
    auto size = args.quantity("size", Kind::length);
    cooling::Shape shape = shape_option(args);
    std::string which = args.option("cycle").value_or("full");
    Steel s = load_steel(args);
    if (!size) {
        throw UsageError("give the part's --size");
    }
    anneal::Cycle c = anneal::cycle(which);
    anneal::Plan p = anneal::plan(s.composition, s.grain, c, shape, *size);
    io.out << s.name << ", a " << units::show(*size, Kind::length) << " " << cooling::label(shape)
           << (shape == cooling::Shape::round ? " bar" : "") << ", " << anneal::label(c) << "\n\n";
    io.out << "hold " << units::duration(p.hold) << " at "
           << units::show(p.celsius, Kind::temperature) << " and cool " << p.cooling << "\n";
    auto hb = hardness::from_vickers(p.hv, hardness::Scale::hb);
    io.out << "leaves about " << text::fixed(p.hv, 0) << " HV"
           << (hb ? ", " + text::fixed(*hb, 0) + " HB" : std::string()) << "\n";
    if (c == anneal::Cycle::normalize && p.hv > 300) {
        io.out << "\nthe steel air hardens past 300 HV in this section; anneal it to machine it\n";
        return findings;
    }
    return ok;
}

int age_command(Args& args, Streams& io) {
    auto name = args.option("condition");
    auto at = args.quantity("at", Kind::temperature);
    double seconds = args.quantity("for", Kind::time).value_or(14400);
    args.finish(0, 0);
    if (name.has_value() == at.has_value()) {
        throw UsageError("give a --condition, as H1025, or the temperature --at");
    }
    double c = 0;
    if (name) {
        auto cond = aging::condition(*name);
        if (!cond) {
            throw UsageError("no condition " + *name +
                             "; try H900, H925, H1025, H1075, H1100 or "
                             "H1150");
        }
        c = cond->celsius;
        seconds = cond->seconds;
    } else {
        c = *at;
    }
    io.out << "17-4 PH, solution treated at " << units::show(aging::solution, Kind::temperature)
           << ", aged " << units::duration(seconds) << " at " << units::show(c, Kind::temperature)
           << "\n\n";
    io.out << "about " << text::fixed(aging::aged_hrc(c, seconds), 1) << " HRC and "
           << text::fixed(aging::aged_tensile(c, seconds) / 1e6, 0) << " MPa\n\n";
    text::Table t({"condition", "aged at", "time", "least HRC", "least MPa"});
    for (const aging::Condition& cond : aging::conditions()) {
        t.row({std::string(cond.name), units::show(cond.celsius, Kind::temperature),
               units::duration(cond.seconds), text::fixed(cond.hrc, 0),
               text::fixed(cond.tensile / 1e6, 0)});
    }
    io.out << t.str();
    if (c > 650) {
        io.out << "\nthat is past H1150; it overages and softens without a condition to sell it "
                  "to\n";
        return findings;
    }
    return ok;
}

}  // namespace qw::cli
