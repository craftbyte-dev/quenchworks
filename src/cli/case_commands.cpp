#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

#include "commands.hpp"
#include "quenchworks/atmosphere.hpp"
#include "quenchworks/carburize.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/csv.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/induction.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/martensite.hpp"
#include "quenchworks/nitride.hpp"
#include "quenchworks/profile.hpp"
#include "quenchworks/svg.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/traverse.hpp"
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

// a thin depth to the places it is read to: hundredths of a millimetre or ten thousandths of an
// inch
std::string thin(double metres) {
    bool us = units::shown() == units::System::us;
    return text::fixed(units::express(metres, us ? "in" : "mm", Kind::length), us ? 4 : 2);
}

int decarburize_command(Args& args, Streams& io) {
    auto at = args.quantity("at", Kind::temperature);
    auto time = args.quantity("for", Kind::time);
    std::string gas = text::lower(args.option("atmosphere").value_or("air"));
    Steel s = load_steel(args);
    if (!at || !time) {
        throw UsageError("give the temperature --at and the time --for");
    }
    double potential = 0;
    if (gas != "air") {
        auto c = text::number(gas);
        if (!c) {
            throw UsageError("--atmosphere is air or a carbon potential in percent, not " + gas);
        }
        potential = *c;
    }
    carburize::Decarburization d = carburize::decarburize(s.composition, *at, *time, potential);
    io.out << s.name << " held " << units::duration(*time) << " at "
           << units::show(*at, Kind::temperature) << " in "
           << (potential == 0 ? std::string("air") : text::fixed(potential, 2) + "% C gas")
           << "\n\n";
    text::Table t({"", units::unit_of(Kind::length)});
    t.row({"surface carbon, %", text::fixed(d.carbon.surface(), 2)});
    t.row({"all ferrite to", thin(d.complete)});
    t.row({"back to 90% of the carbon at", thin(d.partial)});
    t.row({"back to 98%, all that is touched, at", thin(d.total)});
    if (potential == 0) {
        t.row({"lost to scale", thin(d.scale)});
    }
    io.out << t.str();
    double allowance = d.total + d.scale;
    io.out << "\nleave " << thin(allowance) << " " << units::unit_of(Kind::length)
           << " a side to grind off for a full hardness skin\n";
    return d.complete > 0 ? findings : ok;
}

int nitride_command(Args& args, Streams& io) {
    double at = args.quantity("at", Kind::temperature).value_or(525);
    auto time = args.quantity("for", Kind::time);
    auto kn = args.number("kn");
    auto split = args.number("dissociation");
    auto core = args.number("core");
    bool as_json = args.flag("json");
    Steel s = load_steel(args);
    if (!time) {
        throw UsageError("give the time --for");
    }
    if (kn.has_value() == split.has_value()) {
        throw UsageError("give the potential --kn or the ammonia's --dissociation in percent");
    }
    double potential = kn ? *kn : nitride::potential(*split / 100);
    double core_hv = hardness::to_vickers({core.value_or(30), hardness::Scale::hrc});
    nitride::Result r = nitride::run(s.composition, at, *time, potential, core_hv);
    if (as_json) {
        json::Value v = document("nitride");
        v.put("steel", s.name).put("at_c", at).put("for_s", *time).put("kn", potential);
        v.put("surface_layer", std::string(nitride::label(r.surface)));
        v.put("compound_m", r.compound).put("diffusion_m", r.diffusion);
        v.put("surface_hv", r.surface_hv).put("core_hv", r.core_hv);
        io.out << v.str();
        return r.surface_hv < 500 ? findings : ok;
    }
    io.out << s.name << " nitrided " << units::duration(*time) << " at "
           << units::show(at, Kind::temperature) << ", KN " << text::fixed(potential, 2)
           << " (ammonia " << text::fixed(100 * nitride::dissociation_for(potential), 0)
           << "% dissociated)\n\n";
    io.out << "at the surface: " << nitride::label(r.surface) << "; gamma prime forms over KN "
           << text::fixed(nitride::gamma_prime_boundary(at), 2) << ", epsilon over "
           << text::fixed(nitride::epsilon_boundary(at), 2) << "\n";
    io.out << "compound layer " << text::fixed(r.compound * 1e6, 0) << " um; diffusion zone "
           << thin(r.diffusion) << " " << units::unit_of(Kind::length) << "\n\n";
    text::Table t({"depth " + std::string(units::unit_of(Kind::length)), "HV"});
    for (int i = 0; i <= 8; ++i) {
        double d = r.diffusion * i / 6;
        t.row({thin(d), text::fixed(r.hv_at(d), 0)});
    }
    io.out << t.str();
    const Grade* g = find_grade(s.name);
    if (g && g->use == Use::tool) {
        io.out << "\na tool steel's case depends on its secondary hardening; go by its maker's "
                  "data\n";
    }
    if (r.surface_hv < 500) {
        io.out << "\nthe steel holds too little chromium, aluminium or molybdenum to make a hard "
                  "nitrided case\n";
        return findings;
    }
    return ok;
}

// a frequency written with Hz, kHz or MHz, or a bare number of kilohertz
double frequency_of(const std::string& text) {
    std::string t = text::lower(text);
    double scale = 1000;
    for (auto [suffix, factor] :
         {std::pair{"mhz", 1e6}, std::pair{"khz", 1e3}, std::pair{"hz", 1.0}}) {
        std::string sfx(suffix);
        if (t.size() > sfx.size() && t.compare(t.size() - sfx.size(), sfx.size(), sfx) == 0) {
            t = t.substr(0, t.size() - sfx.size());
            scale = factor;
            break;
        }
    }
    auto v = text::number(t);
    if (!v || !(*v > 0)) {
        throw UsageError("a --frequency is a number with Hz, kHz or MHz, not " + text);
    }
    return *v * scale;
}

int induction_command(Args& args, Streams& io) {
    auto depth = args.quantity("case", Kind::length);
    auto freq = args.option("frequency");
    double power = args.number("power").value_or(1.0);
    auto coil = args.quantity("coil", Kind::length);
    double core_hrc = args.number("core").value_or(25);
    bool as_json = args.flag("json");
    Steel s = load_steel(args);
    if (!depth) {
        throw UsageError("give the --case depth wanted");
    }
    if (!(power > 0 && power <= 10)) {
        throw UsageError("--power is a surface power density from 0 to 10 kW/cm2");
    }
    induction::Band band = induction::frequencies(*depth);
    double f = freq ? frequency_of(*freq) : std::sqrt(band.low * band.high);
    induction::Heating h = induction::heat(s.composition, power * 1e7, f, *depth);
    double core_hv = hardness::to_vickers({std::clamp(core_hrc, 20.0, 68.0), hardness::Scale::hrc});
    auto layers = induction::hardness_profile(s.composition, h, core_hv, 9);
    if (as_json) {
        json::Value v = document("induction");
        v.put("steel", s.name).put("case_m", *depth).put("frequency_hz", f);
        v.put("power_w_m2", power * 1e7).put("seconds", h.seconds).put("surface_c", h.surface);
        v.put("hardened_m", h.hardened);
        json::Value pts = json::Value::array();
        for (const induction::Layer& l : layers) {
            json::Value o = json::Value::object();
            o.put("depth_m", l.depth).put("hv", l.hv);
            pts.add(o);
        }
        v.put("hardness", pts);
        io.out << v.str();
        return h.surface > 1150 ? findings : ok;
    }
    io.out << s.name << " hardened " << units::show(*depth, Kind::length) << " deep at "
           << text::fixed(f / 1000, 1) << " kHz and " << text::fixed(power, 2) << " kW/cm2\n\n";
    io.out << "a case this deep suits " << text::fixed(band.low / 1000, 0) << " to "
           << text::fixed(band.high / 1000, 0) << " kHz; the current flows "
           << thin(induction::reference_depth(20, f)) << " " << units::unit_of(Kind::length)
           << " deep cold and " << thin(induction::reference_depth(900, f)) << " "
           << units::unit_of(Kind::length) << " hot\n";
    io.out << "heat for " << units::duration(h.seconds) << ": the surface reaches "
           << units::show(h.surface, Kind::temperature) << " and the steel is over "
           << units::show(h.austenitize, Kind::temperature) << " to " << thin(h.hardened) << " "
           << units::unit_of(Kind::length) << "\n";
    text::Table t({"depth " + std::string(units::unit_of(Kind::length)), "HV"});
    for (const induction::Layer& l : layers) {
        t.row({thin(l.depth), text::fixed(l.hv, 0)});
    }
    io.out << "\n" << t.str() << "\n";
    if (coil) {
        io.out << "a coil " << units::show(*coil, Kind::length) << " long scans at "
               << text::fixed(*coil / h.seconds * 1000, 1) << " mm/s\n";
    }
    int status = ok;
    if (f < band.low * 0.8 || f > band.high * 1.25) {
        io.out << "\n" << text::fixed(f / 1000, 1) << " kHz is outside the band for this depth\n";
        status = findings;
    }
    if (h.surface > 1150) {
        io.out << "\nthe surface overheats past 1150 C; take less power or a lower frequency\n";
        status = findings;
    }
    return status;
}

int traverse_command(Args& args, Streams& io) {
    double threshold = args.number("threshold").value_or(550);
    auto drawing = args.option("svg");
    auto wanted_case = args.option("case");
    auto wanted_surface = args.option("surface");
    std::vector<std::string> words = args.finish(1, 1);
    bool us = units::shown() == units::System::us;
    csv::Table table = csv::load(words[0]);
    traverse::Result r =
        traverse::evaluate(traverse::readings(table, us ? 0.0254 : 0.001), threshold);
    if (drawing) {
        svg::Chart c;
        c.title = "microhardness traverse";
        c.x_label = std::string("depth, ") + units::unit_of(Kind::length);
        c.y_label = "HV";
        svg::Series line{"readings", {}, {}, "#1f6f8b"};
        for (const traverse::Reading& rd : r.readings) {
            line.x.push_back(units::express(rd.depth, units::unit_of(Kind::length), Kind::length));
            line.y.push_back(rd.hv);
        }
        c.series.push_back(line);
        c.levels.push_back({threshold, text::fixed(threshold, 0) + " HV"});
        save(*drawing, c.str());
    }
    io.out << r.readings.size() << " readings from " << thin(r.readings.front().depth) << " to "
           << thin(r.readings.back().depth) << " " << units::unit_of(Kind::length) << "\n\n";
    io.out << "surface " << text::fixed(r.surface, 0) << " HV";
    if (auto hrc = hardness::from_vickers(r.surface, hardness::Scale::hrc)) {
        io.out << ", " << text::fixed(*hrc, 1) << " HRC";
    }
    io.out << "; core " << text::fixed(r.core, 0) << " HV\n";
    io.out << "effective case to " << text::fixed(threshold, 0) << " HV " << thin(r.effective)
           << " " << units::unit_of(Kind::length) << "; total case " << thin(r.total) << " "
           << units::unit_of(Kind::length) << "\n";
    std::vector<std::string> found;
    for (const traverse::Reading& d : r.doubtful) {
        found.push_back("the reading of " + text::fixed(d.hv, 0) + " HV at " + thin(d.depth) + " " +
                        units::unit_of(Kind::length) + " stands off its neighbours; read it again");
    }
    if (wanted_case) {
        DepthRequirement need = parse_depth(*wanted_case);
        if (!need.met(r.effective)) {
            found.push_back("the effective case is outside the " + need.str() + " asked");
        }
    }
    if (wanted_surface) {
        Requirement need = parse_requirement(*wanted_surface);
        if (!need.met(r.surface)) {
            found.push_back("the surface is outside the " + need.str() + " asked");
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
