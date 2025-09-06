#include <algorithm>
#include <cmath>
#include <string>

#include "commands.hpp"
#include "quenchworks/carburize.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/csv.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/induction.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/nitride.hpp"
#include "quenchworks/svg.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/traverse.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {

using units::Kind;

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
    bool as_json = args.flag("json");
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
    if (as_json) {
        auto points = [](const std::vector<traverse::Reading>& list) {
            json::Value a = json::Value::array();
            for (const traverse::Reading& rd : list) {
                json::Value o = json::Value::object();
                o.put("depth_m", rd.depth).put("hv", rd.hv);
                a.add(o);
            }
            return a;
        };
        json::Value v = document("traverse");
        v.put("threshold_hv", threshold).put("readings", points(r.readings));
        v.put("surface_hv", r.surface).put("core_hv", r.core);
        v.put("effective_case_m", r.effective).put("total_case_m", r.total);
        v.put("doubtful", points(r.doubtful));
        json::Value list = json::Value::array();
        for (const std::string& f : found) {
            list.add(f);
        }
        v.put("findings", list);
        io.out << v.str();
        return found.empty() ? ok : findings;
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
    return tell(found, io.out);
}

}  // namespace qw::cli
