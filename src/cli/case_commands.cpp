#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

#include "commands.hpp"
#include "quenchworks/atmosphere.hpp"
#include "quenchworks/carburize.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/martensite.hpp"
#include "quenchworks/profile.hpp"
#include "quenchworks/svg.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {
namespace {

using units::Kind;

// a stage written TEMP,TIME,POTENTIAL, as 925C,4h,1.1
carburize::Stage stage_of(const std::string& text) {
    std::vector<std::string> parts = text::split(text, ',');
    if (parts.size() != 3) {
        throw UsageError("a --stage is written TEMP,TIME,POTENTIAL, as 925C,4h,1.1, not " + text);
    }
    auto potential = text::number(parts[2]);
    if (!potential) {
        throw UsageError("a stage's potential is a carbon percent, not " + parts[2]);
    }
    try {
        return {units::parse(parts[0], Kind::temperature), units::parse(parts[1], Kind::time),
                *potential};
    } catch (const InputError& e) {
        throw UsageError("--stage " + text + ": " + e.detail());
    }
}

}  // namespace

int carburize_command(Args& args, Streams& io) {
    std::vector<carburize::Stage> stages;
    while (auto s = args.option("stage")) {
        stages.push_back(stage_of(*s));
    }
    auto at = args.quantity("at", Kind::temperature);
    auto time = args.quantity("for", Kind::time);
    auto potential = args.number("potential");
    if (at || time || potential) {
        if (!stages.empty()) {
            throw UsageError("give --stage, or --at, --for and --potential, not both");
        }
        if (!at || !time || !potential) {
            throw UsageError("a single stage needs --at, --for and --potential together");
        }
        stages.push_back({*at, *time, *potential});
    }
    if (stages.empty()) {
        throw UsageError(
            "give the cycle as --stage TEMP,TIME,POTENTIAL, or --at, --for and "
            "--potential");
    }
    bool held = args.flag("held");
    bool as_json = args.flag("json");
    double beta = args.number("beta").value_or(carburize::endothermic_beta);
    double depth = args.quantity("depth", Kind::length).value_or(0.003);
    auto drawing = args.option("svg");
    std::optional<Section> section;
    if (auto size = args.option("size")) {
        args = Args([&] {
            std::vector<std::string> w{"--size", *size};
            for (const char* key : {"shape", "quench", "agitation", "bath", "h"}) {
                if (auto v = args.option(key)) {
                    w.push_back(std::string("--") + key);
                    w.push_back(*v);
                }
            }
            for (const auto& rest : args.finish(0, 1)) {
                w.push_back(rest);
            }
            return w;
        }());
        section = load_section(args);
        section->start = stages.back().celsius;
    }
    Steel steel = load_steel(args);
    if (!(depth >= 0.0005 && depth <= 0.01)) {
        throw UsageError("--depth runs from 0.5 mm to 10 mm");
    }
    carburize::Transfer transfer{held ? std::numeric_limits<double>::infinity() : beta};
    carburize::Profile p = carburize::run(steel.composition, stages, transfer, 2 * depth + 0.002);
    std::optional<carburize::CaseHardness> hard;
    if (section) {
        cooling::Run run = cool_section(*section, std::max(100.0, section->quench.bath + 20));
        double j = cooling::equivalent_distance(run.rate_at(run.surface(), 700));
        hard = carburize::harden(steel.composition, steel.grain, p, j,
                                 martensite::settles_at(section->quench.bath));
    }
    if (as_json) {
        json::Value v = document("carburize");
        v.put("steel", steel.name).put("analysis", analysis(steel.composition));
        json::Value st = json::Value::array();
        for (const carburize::Stage& stage : stages) {
            json::Value o = json::Value::object();
            o.put("temperature_c", stage.celsius).put("seconds", stage.seconds);
            o.put("potential_pct", stage.potential);
            st.add(o);
        }
        v.put("stages", st).put("surface_carbon_pct", p.surface());
        v.put("depth_to_0_40_m", p.depth_to(0.4));
        json::Value pts = json::Value::array();
        for (std::size_t i = 0; i < p.depths.size(); i += 4) {
            json::Value o = json::Value::object();
            o.put("depth_m", p.depths[i]).put("carbon_pct", p.carbon[i]);
            if (hard) {
                o.put("hv", hard->hv[i]);
            }
            pts.add(o);
        }
        v.put("profile", pts);
        if (hard) {
            v.put("effective_case_m", hard->effective());
        }
        io.out << v.str();
        return ok;
    }
    if (drawing) {
        svg::Chart c;
        c.title = steel.name + " carburized";
        c.x_label = std::string("depth, ") + units::unit_of(Kind::length);
        c.y_label = hard ? "carbon % times 1000, and HV" : "carbon % times 1000";
        c.x_min = 0;
        c.x_max = units::express(depth, units::unit_of(Kind::length), Kind::length);
        svg::Series carbon{"carbon", {}, {}, "#3d7a3d"};
        svg::Series hv{"hardness", {}, {}, "#b0413e"};
        for (std::size_t i = 0; i < p.depths.size(); ++i) {
            double x = units::express(p.depths[i], units::unit_of(Kind::length), Kind::length);
            carbon.x.push_back(x);
            carbon.y.push_back(1000 * p.carbon[i]);
            if (hard) {
                hv.x.push_back(x);
                hv.y.push_back(hard->hv[i]);
            }
        }
        c.series.push_back(carbon);
        if (hard) {
            c.series.push_back(hv);
            c.levels.push_back({550, "550 HV"});
        }
        save(*drawing, c.str());
    }
    io.out << steel.name << " carburized";
    for (std::size_t i = 0; i < stages.size(); ++i) {
        io.out << (i ? ", then " : " ") << units::duration(stages[i].seconds) << " at "
               << units::show(stages[i].celsius, Kind::temperature)
               << (stages[i].potential > 0 ? " at " + text::fixed(stages[i].potential, 2) + "% C"
                                           : " with no gas");
    }
    io.out << "\n\n";
    std::vector<std::string> head{"depth " + std::string(units::unit_of(Kind::length)), "C %"};
    if (hard) {
        head.push_back("HV");
        head.push_back("austenite %");
    }
    text::Table t(head);
    double step = depth / 15;
    for (int i = 0; i <= 15; ++i) {
        double d = step * i;
        std::vector<std::string> row{units::figure(d, Kind::length), text::fixed(p.at(d), 2)};
        if (hard) {
            std::size_t at_node = 0;
            while (at_node + 1 < hard->depths.size() && hard->depths[at_node] < d - 1e-12) {
                ++at_node;
            }
            row.push_back(text::fixed(hard->hv[at_node], 0));
            row.push_back(text::fixed(100 * hard->retained[at_node], 0));
        }
        t.row(row);
    }
    io.out << t.str() << "\n";
    double core = steel.composition.carbon();
    io.out << "surface " << text::fixed(p.surface(), 2) << "% C; 0.40% C at "
           << units::show(p.depth_to(0.4), Kind::length) << "; total case, to "
           << text::fixed(core + 0.04, 2) << "% C, "
           << units::show(p.depth_to(core + 0.04), Kind::length) << "\n";
    if (hard) {
        io.out << "effective case depth to 550 HV " << units::show(hard->effective(), Kind::length)
               << ", quenched in " << section->described << "\n";
    }
    if (!held) {
        io.out << "the gas oxidizes the grain boundaries "
               << text::fixed(carburize::oxidation_depth(steel.composition, stages) * 1e6, 0)
               << " um deep\n";
    }
    return ok;
}

int harris_command(Args& args, Streams& io) {
    auto at = args.quantity("at", Kind::temperature);
    auto time = args.quantity("for", Kind::time);
    auto depth = args.quantity("case", Kind::length);
    args.finish(0, 0);
    if (time.has_value() == depth.has_value()) {
        throw UsageError("give the time --for, or the --case depth wanted");
    }
    double t = at.value_or(925);
    if (!(t >= 850 && t <= 1050)) {
        throw UsageError("Harris's rule is for carburizing between 850 and 1050 C");
    }
    if (time) {
        io.out << units::duration(*time) << " at " << units::show(t, Kind::temperature)
               << " gives a total case of "
               << units::show(carburize::harris_depth(t, *time), Kind::length) << "\n";
    } else {
        io.out << "a total case of " << units::show(*depth, Kind::length) << " takes "
               << units::duration(carburize::harris_time(t, *depth)) << " at "
               << units::show(t, Kind::temperature) << "\n";
    }
    text::Table table({"at", "the same case takes"});
    double d = time ? carburize::harris_depth(t, *time) : *depth;
    for (double other : {900.0, 925.0, 950.0, 980.0, 1010.0}) {
        if (std::abs(other - t) < 1) {
            continue;
        }
        table.row({units::show(other, Kind::temperature),
                   units::duration(carburize::harris_time(other, d))});
    }
    io.out << "\n" << table.str();
    return ok;
}

int cycle_command(Args& args, Streams& io) {
    auto depth = args.quantity("case", Kind::length);
    double surface = args.number("surface").value_or(0.80);
    double level = args.number("level").value_or(0.40);
    double at = args.quantity("at", Kind::temperature).value_or(925);
    auto boost = args.number("boost");
    bool vacuum = args.flag("vacuum");
    Steel steel = load_steel(args);
    if (!depth) {
        throw UsageError("give the --case depth wanted");
    }
    if (vacuum && boost) {
        throw UsageError(
            "a low pressure boost holds the surface at saturation; --boost is for gas");
    }
    if (!(*depth >= 0.0002 && *depth <= 0.005)) {
        throw UsageError("--case runs from 0.2 mm to 5 mm");
    }
    // boost a little under what the austenite holds, so it neither soots nor makes carbide
    double b = boost.value_or(std::min(1.25, carburize::saturation(at) - 0.15));
    if (vacuum) {
        b = carburize::saturation(at) - 0.05;
    }
    carburize::Cycle c = vacuum
                             ? carburize::plan_vacuum(steel.composition, at, surface, *depth, level)
                             : carburize::plan(steel.composition, at, b, surface, *depth, level);
    io.out << steel.name << " to " << text::fixed(surface, 2) << "% C at the surface and "
           << text::fixed(level, 2) << "% C at " << units::show(*depth, Kind::length) << ", at "
           << units::show(at, Kind::temperature) << "\n\n";
    text::Table t({"stage", "potential C %", "time"});
    t.row({vacuum ? "boost at saturation" : "boost", text::fixed(b, 2), units::duration(c.boost)});
    t.row({vacuum ? "diffuse in vacuum" : "diffuse",
           vacuum ? "none" : text::fixed(c.diffuse_potential, 2), units::duration(c.diffuse)});
    t.row({"in all", "", units::duration(c.boost + c.diffuse)});
    io.out << t.str() << "\n";
    io.out << "it ends at " << text::fixed(c.profile.surface(), 2) << "% C at the surface, "
           << text::fixed(level, 2) << "% C at "
           << units::show(c.profile.depth_to(level), Kind::length)
           << "; Harris's rule gives a total case of "
           << units::show(carburize::harris_depth(at, c.boost + c.diffuse), Kind::length) << "\n";
    return ok;
}

int potential_command(Args& args, Streams& io) {
    double at = args.quantity("at", Kind::temperature).value_or(925);
    auto dew = args.quantity("dew-point", Kind::temperature);
    auto co2 = args.number("co2");
    auto probe = args.number("probe");
    auto wanted = args.number("carbon");
    atmosphere::Carrier gas = atmosphere::carrier(args.option("carrier").value_or("endo"));
    if (auto co = args.number("co")) {
        gas.co = *co / 100;
    }
    if (auto h2 = args.number("h2")) {
        gas.h2 = *h2 / 100;
    }
    std::vector<std::string> words = args.finish(0, 1);
    int given = (dew ? 1 : 0) + (co2 ? 1 : 0) + (probe ? 1 : 0) + (wanted ? 1 : 0);
    if (given != 1) {
        throw UsageError("give one of --dew-point, --co2, --probe or --carbon");
    }
    if (wanted) {
        double d = atmosphere::dew_point_for(at, *wanted, gas);
        io.out << "a potential of " << text::fixed(*wanted, 2) << "% C at "
               << units::show(at, Kind::temperature) << " wants a dew point of "
               << units::show(d, Kind::temperature) << " in " << text::fixed(100 * gas.co, 0)
               << "% CO and " << text::fixed(100 * gas.h2, 0) << "% H2\n";
        return ok;
    }
    double a = dew   ? atmosphere::activity_from_dew_point(at, *dew, gas)
               : co2 ? atmosphere::activity_from_co2(at, gas.co, *co2 / 100)
                     : atmosphere::activity_from_probe(at, *probe, gas);
    double c = atmosphere::carbon_at(at, a);
    io.out << "carbon activity " << text::fixed(a, 3) << " at "
           << units::show(at, Kind::temperature) << ": a potential of " << text::fixed(c, 2)
           << "% C\n";
    if (a < 1) {
        if (!probe) {
            io.out << "an oxygen probe reads " << text::fixed(atmosphere::probe_for(at, a, gas), 0)
                   << " mV in it\n";
        }
        if (!dew) {
            io.out << "its dew point is "
                   << units::show(atmosphere::dew_point_for(at, c, gas), Kind::temperature) << "\n";
        }
    }
    if (a >= 1) {
        io.out << "the gas is past saturation and will lay soot on the work\n";
        return findings;
    }
    if (!words.empty()) {
        const Grade& g = grade(words[0]);
        double f = carburize::alloy_factor(g.nominal());
        io.out << g.name << " takes " << text::fixed(c * f, 2)
               << "% C at its surface from it, its alloy factor being " << text::fixed(f, 3)
               << "\n";
    }
    return ok;
}

}  // namespace qw::cli
