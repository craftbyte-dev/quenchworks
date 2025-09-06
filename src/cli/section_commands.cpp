#include <algorithm>
#include <cmath>
#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/cooling.hpp"
#include "quenchworks/csv.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/profile.hpp"
#include "quenchworks/quench.hpp"
#include "quenchworks/select.hpp"
#include "quenchworks/svg.hpp"
#include "quenchworks/tempering.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {

using units::Kind;

Section load_section(Args& args) {
    Section s{};
    s.shape = shape_option(args);
    auto size = args.quantity("size", Kind::length);
    if (!size) {
        throw UsageError("give the --size, the bar's diameter or the plate's thickness");
    }
    s.size = *size;
    auto h = args.quantity("h", Kind::coefficient);
    auto medium = args.option("quench");
    auto how = args.option("agitation");
    auto bath = args.quantity("bath", Kind::temperature);
    auto concentration = args.number("concentration");
    s.start = args.quantity("from", Kind::temperature).value_or(850);
    if (h && (medium || how)) {
        throw UsageError("give --h or --quench, not both");
    }
    if (h) {
        s.quench = make_quench("water", "none");
        s.h = *h;
        s.constant = true;
        s.described = "h " + units::show(*h, Kind::coefficient);
    } else {
        s.quench = make_quench(medium.value_or("oil"), how.value_or("moderate"));
        if (concentration) {
            if (std::string_view(s.quench.medium->name) != "polymer") {
                throw UsageError("--concentration is for a polymer quench");
            }
            s.quench.concentration = *concentration;
            concentration_factor(*concentration);
        }
        s.h = s.quench.h();
        s.described = s.quench.str();
    }
    if (bath) {
        s.quench.bath = *bath;
        if (!h) {
            s.described = s.quench.str();
        }
    }
    if (s.quench.bath >= s.start - 50) {
        throw UsageError("the bath is no colder than the part, so it cannot quench it");
    }
    return s;
}

cooling::Run cool_section(const Section& s, double end) {
    if (s.constant) {
        return cooling::cool(s.shape, s.size, s.h, s.start, s.quench.bath, end);
    }
    Quench q = s.quench;
    return cooling::cool(
        s.shape, s.size, [q](double surface) { return q.h_at(surface); }, s.start, q.bath, end);
}

int cool_command(Args& args, Streams& io) {
    auto drawing = args.option("svg");
    bool as_json = args.flag("json");
    Section s = load_section(args);
    args.finish(0, 0);
    double end = std::max(100.0, s.quench.bath + 20);
    cooling::Run run = cool_section(s, end);
    if (as_json) {
        json::Value v = document("cool");
        v.put("size_m", s.size).put("shape", std::string(cooling::label(s.shape)));
        v.put("quench", s.described).put("from_c", s.start);
        json::Value pts = json::Value::array();
        for (double fraction : {1.0, 0.75, 0.5, 0.0}) {
            std::size_t node = run.node_at(fraction);
            double rate = run.rate_at(node, 700);
            json::Value o = json::Value::object();
            o.put("from_centre", fraction).put("to_700_s", run.time_to(node, 700));
            o.put("rate_700_k_s", rate).put("t85_s", run.t85(node));
            o.put("jominy_m", cooling::equivalent_distance(rate));
            pts.add(o);
        }
        v.put("points", pts);
        io.out << v.str();
        return ok;
    }
    io.out << "a " << units::show(s.size, Kind::length) << " " << cooling::label(s.shape)
           << (s.shape == cooling::Shape::round ? " bar" : "") << " from "
           << units::show(s.start, Kind::temperature) << " in " << s.described << "\n\n";
    text::Table t(
        {"where", "to " + units::show(700, Kind::temperature),
         units::unit_of(Kind::rate) + std::string(" at ") + units::figure(700, Kind::temperature),
         "t8/5", "to " + units::show(300, Kind::temperature),
         "Jominy " + std::string(units::unit_of(Kind::length))});
    struct Where {
        const char* name;
        double fraction;
    };
    for (Where w : {Where{"surface", 1.0}, Where{"three quarters", 0.75}, Where{"half way", 0.5},
                    Where{"centre", 0.0}}) {
        std::size_t node = run.node_at(w.fraction);
        double rate = run.rate_at(node, 700);
        double t85 = run.t85(node);
        double t300 = run.time_to(node, 300);
        t.row({w.name, units::duration(run.time_to(node, 700)),
               text::fixed(units::express(rate, units::unit_of(Kind::rate), Kind::rate), 1),
               t85 < 0 ? "" : units::duration(t85), t300 < 0 ? "" : units::duration(t300),
               units::figure(cooling::equivalent_distance(rate), Kind::length)});
    }
    io.out << t.str();
    if (drawing) {
        svg::Chart c;
        c.title = "a " + units::show(s.size, Kind::length) + " " +
                  std::string(cooling::label(s.shape)) + " in " + s.described;
        c.x_label = "seconds";
        c.y_label = std::string("temperature, ") + units::unit_of(Kind::temperature);
        const char* colours[] = {"#b0413e", "#d08c2f", "#1f6f8b"};
        int i = 0;
        for (auto [name, fraction] :
             {std::pair{"surface", 1.0}, std::pair{"half way", 0.5}, std::pair{"centre", 0.0}}) {
            std::size_t node = run.node_at(fraction);
            svg::Series line{name, {}, {}, colours[i++]};
            for (std::size_t m = 0; m < run.times.size(); ++m) {
                line.x.push_back(run.times[m]);
                line.y.push_back(units::express(
                    run.temps[m][node], units::unit_of(Kind::temperature), Kind::temperature));
            }
            c.series.push_back(line);
        }
        c.x_min = 0;
        save(*drawing, c.str());
    }
    return ok;
}

int bar_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    auto drawing = args.option("svg");
    Section sec = load_section(args);
    auto surface = args.number("surface");
    auto core = args.number("core");
    std::string method = text::lower(args.option("method").value_or("lamont"));
    if (method != "lamont" && method != "kinetics") {
        throw UsageError("--method is lamont or kinetics, not " + method);
    }
    bool kinetic = method == "kinetics";
    auto temper_at = args.quantity("temper", Kind::temperature);
    double temper_for = args.quantity("temper-for", Kind::time).value_or(7200);
    Steel steel = load_steel(args);
    double end = std::max(100.0, sec.quench.bath + 20);
    cooling::Run run = cool_section(sec, end);
    Profile p = kinetic ? by_kinetics(steel.composition, steel.grain, run)
                        : as_quenched(steel.composition, steel.grain, run);
    // the hardness each point tempers to, when a temper is asked
    std::vector<double> tempered;
    if (temper_at) {
        double param = tempering::parameter(*temper_at, temper_for);
        for (const ProfilePoint& pt : p.points) {
            double hv =
                hardness::to_vickers({std::clamp(pt.hrc, 20.0, 68.0), hardness::Scale::hrc});
            tempered.push_back(tempering::tempered(steel.composition, hv, param));
        }
    }
    // what the requirements are judged on: the hardness tempered when a temper is asked
    auto final_hrc = [&](std::size_t i) {
        if (tempered.empty()) {
            return p.points[i].hrc;
        }
        auto v = hardness::from_vickers(tempered[i], hardness::Scale::hrc);
        return v ? *v : 20 * tempered[i] / hardness::to_vickers({20, hardness::Scale::hrc});
    };
    double final_surface = final_hrc(0);
    double final_core = final_hrc(p.points.size() - 1);
    if (as_json) {
        json::Value v = document("bar");
        v.put("method", kinetic ? "kinetics" : "lamont");
        v.put("steel", steel.name).put("shape", std::string(cooling::label(sec.shape)));
        v.put("size_m", sec.size).put("quench", sec.described).put("h_w_m2k", sec.h);
        v.put("from_c", sec.start);
        json::Value points = json::Value::array();
        std::size_t points_done = 0;
        for (const ProfilePoint& pt : p.points) {
            json::Value o = json::Value::object();
            o.put("depth_m", pt.depth).put("rate_700_k_s", pt.rate).put("jominy_m", pt.jominy);
            o.put("hrc", pt.hrc);
            if (!tempered.empty()) {
                o.put("tempered_hv", tempered[points_done]);
            }
            ++points_done;
            points.add(o);
        }
        v.put("points", points);
        io.out << v.str();
        bool short_surface = surface && final_surface < *surface;
        bool short_core = core && final_core < *core;
        return short_surface || short_core ? findings : ok;
    }
    io.out << steel.name << ", a " << units::show(sec.size, Kind::length) << " "
           << cooling::label(sec.shape) << (sec.shape == cooling::Shape::round ? " bar" : "")
           << " quenched from " << units::show(sec.start, Kind::temperature) << " in "
           << sec.described << "\n\n";
    std::vector<std::string> head{"depth " + std::string(units::unit_of(Kind::length)),
                                  "Jominy " + std::string(units::unit_of(Kind::length)), "HRC"};
    if (kinetic) {
        head.push_back("martensite %");
    }
    if (temper_at) {
        head.push_back("tempered HRC");
    }
    text::Table t(head);
    for (std::size_t i = 0; i < p.points.size(); ++i) {
        const ProfilePoint& pt = p.points[i];
        std::vector<std::string> row{units::figure(pt.depth, Kind::length),
                                     units::figure(pt.jominy, Kind::length), hrc_figure(pt.hrc)};
        if (kinetic) {
            row.push_back(text::fixed(100 * pt.martensite, 0));
        }
        if (temper_at) {
            row.push_back(hardness::hrc_text(tempered[i]));
        }
        t.row(row);
    }
    io.out << t.str() << "\n";
    if (drawing) {
        svg::Chart c;
        c.title = steel.name + ", a " + units::show(sec.size, Kind::length) + " " +
                  std::string(cooling::label(sec.shape)) + " in " + sec.described;
        c.x_label = std::string("depth, ") + units::unit_of(Kind::length);
        c.y_label = "HRC";
        c.y_min = 10;
        c.y_max = 70;
        svg::Series line{"as quenched", {}, {}};
        for (const ProfilePoint& pt : p.points) {
            line.x.push_back(units::express(pt.depth, units::unit_of(Kind::length), Kind::length));
            line.y.push_back(pt.hrc);
        }
        c.series.push_back(line);
        if (!tempered.empty()) {
            svg::Series cooler{"tempered", {}, {}, "#b0413e", true};
            for (std::size_t n = 0; n < p.points.size(); ++n) {
                cooler.x.push_back(
                    units::express(p.points[n].depth, units::unit_of(Kind::length), Kind::length));
                cooler.y.push_back(final_hrc(n));
            }
            c.series.push_back(cooler);
        }
        c.levels.push_back(
            {jominy::half_martensite_hrc(steel.composition.carbon()), "half martensite"});
        save(*drawing, c.str());
    }
    double half = jominy::half_martensite_hrc(steel.composition.carbon());
    if (auto d = p.depth_to(half)) {
        io.out << "half martensite, " << text::fixed(half, 1) << " HRC, reaches "
               << (*d >= sec.size / 2 - 1e-12 ? "the centre"
                                              : units::show(*d, Kind::length) + " deep")
               << "\n";
    } else {
        io.out << "not even the surface reaches half martensite, " << text::fixed(half, 1)
               << " HRC\n";
    }
    int status = ok;
    std::string after = temper_at ? " after the temper" : "";
    if (surface && final_surface < *surface) {
        io.out << "the surface comes to " << text::fixed(final_surface, 1) << " HRC" << after
               << ", short of " << text::fixed(*surface, 1) << "\n";
        status = findings;
    }
    if (core && final_core < *core) {
        io.out << "the centre comes to " << text::fixed(final_core, 1) << " HRC" << after
               << ", short of " << text::fixed(*core, 1) << "\n";
        status = findings;
    }
    return status;
}

int select_command(Args& args, Streams& io) {
    auto core = args.number("core");
    bool as_json = args.flag("json");
    std::string uses_word = text::lower(args.option("uses").value_or("through,spring"));
    Section sec = load_section(args);
    args.finish(0, 0);
    if (!core) {
        throw UsageError("give the --core hardness wanted as quenched, in HRC");
    }
    std::vector<Use> uses;
    for (const std::string& w : text::split(uses_word, ',')) {
        bool found = false;
        for (int i = 0; i < 7; ++i) {
            auto u = static_cast<Use>(i);
            if (std::string(label(u)).rfind(w, 0) == 0) {
                uses.push_back(u);
                found = true;
            }
        }
        if (!found) {
            throw UsageError("no use " + w +
                             "; try through, carburizing, nitriding, spring, "
                             "bearing, tool or stainless");
        }
    }
    cooling::Run run = cool_section(sec, std::max(100.0, sec.quench.bath + 20));
    std::vector<Candidate> list = candidates(run, *core, uses);
    if (as_json) {
        json::Value v = document("select");
        v.put("size_m", sec.size).put("quench", sec.described).put("core_hrc", *core);
        json::Value arr = json::Value::array();
        for (const Candidate& c : list) {
            json::Value o = json::Value::object();
            o.put("grade", std::string(c.grade->name)).put("price", c.grade->price);
            o.put("surface_hrc", c.surface).put("centre_hrc", c.centre);
            o.put("leanest_centre_hrc", c.lean_centre).put("meets", c.meets);
            arr.add(o);
        }
        v.put("candidates", arr);
        const Candidate* pick = cheapest(list);
        if (pick) {
            v.put("cheapest", std::string(pick->grade->name));
        }
        io.out << v.str();
        return pick ? ok : findings;
    }
    io.out << "a " << units::show(sec.size, Kind::length) << " " << cooling::label(sec.shape)
           << (sec.shape == cooling::Shape::round ? " bar" : "") << " in " << sec.described
           << ", the centre at least " << text::fixed(*core, 1) << " HRC as quenched\n\n";
    text::Table t({"grade", "price", "surface HRC", "centre HRC", "leanest centre", "meets"});
    for (const Candidate& c : list) {
        t.row({std::string(c.grade->name), text::fixed(c.grade->price, 2), hrc_figure(c.surface),
               hrc_figure(c.centre), hrc_figure(c.lean_centre), c.meets ? "yes" : ""});
    }
    io.out << t.str() << "\n";
    const Candidate* pick = cheapest(list);
    if (!pick) {
        io.out << "no grade brings even its leanest heat's centre to " << text::fixed(*core, 1)
               << " HRC; quench faster or take a smaller section\n";
        return findings;
    }
    io.out << pick->grade->name << " is the cheapest whose every heat makes it\n";
    return ok;
}

int calibrate_command(Args& args, Streams& io) {
    cooling::Shape shape = shape_option(args);
    auto size = args.quantity("size", Kind::length);
    double start = args.quantity("start", Kind::temperature).value_or(850);
    double bath = args.quantity("bath", Kind::temperature).value_or(40);
    double from = args.quantity("from", Kind::temperature).value_or(700);
    double to = args.quantity("to", Kind::temperature).value_or(300);
    auto took = args.quantity("took", Kind::time);
    bool surface = args.flag("surface");
    auto file = args.option("file");
    bool as_json = args.flag("json");
    args.finish(0, 0);
    if (!size || took.has_value() == file.has_value()) {
        throw UsageError("give the probe's --size, and the time it --took or its curve's --file");
    }
    std::optional<cooling::Measured> measured;
    if (file) {
        // the curve's temperatures are in the units being shown
        csv::Table table = csv::load(*file);
        std::size_t tc = table.column("time");
        std::size_t kc = table.column("temperature");
        std::vector<double> times;
        std::vector<double> temps;
        for (std::size_t r = 0; r < table.size(); ++r) {
            times.push_back(table.number(r, tc));
            temps.push_back(units::parse(table.text(r, kc) + units::unit_of(Kind::temperature),
                                         Kind::temperature));
        }
        cooling::Measured m = cooling::read_curve(times, temps, from, to);
        took = m.to_time - m.from_time;
        measured = m;
        // in JSON the curve is told with the coefficient
        if (!as_json) {
            io.out << "the curve cools fastest at "
                   << text::fixed(units::express(m.fastest, units::unit_of(Kind::rate), Kind::rate),
                                  0)
                   << " " << units::unit_of(Kind::rate) << " at "
                   << units::show(m.fastest_at, Kind::temperature) << "\n";
        }
    }
    double h =
        cooling::fit_coefficient(shape, *size, start, bath, from, to, *took, surface ? 1 : 0);
    // the medium and agitation whose table value comes nearest
    const Quenchant* best = nullptr;
    int best_agitation = 0;
    double best_gap = 1e9;
    for (const Quenchant& q : quenchants()) {
        for (int a = 0; a < 6; ++a) {
            double gap =
                std::abs(std::log(q.severity[static_cast<std::size_t>(a)] / severity_of(h)));
            if (q.severity[static_cast<std::size_t>(a)] > 0 && gap < best_gap) {
                best_gap = gap;
                best = &q;
                best_agitation = a;
            }
        }
    }
    if (as_json) {
        json::Value v = document("calibrate");
        v.put("shape", std::string(cooling::label(shape))).put("size_m", *size);
        v.put("measured_at", surface ? "surface" : "centre").put("start_c", start);
        v.put("bath_c", bath).put("from_c", from).put("to_c", to).put("took_s", *took);
        if (measured) {
            v.put("fastest_k_per_s", measured->fastest);
            v.put("fastest_at_c", measured->fastest_at);
        }
        v.put("coefficient_w_m2k", h).put("severity_per_inch", severity_of(h));
        json::Value near = json::Value::object();
        near.put("quenchant", std::string(best->name));
        near.put("agitation", std::string(label(static_cast<Agitation>(best_agitation))));
        v.put("nearest", near);
        io.out << v.str();
        return ok;
    }
    io.out << "a " << units::show(*size, Kind::length) << " " << cooling::label(shape)
           << " probe whose " << (surface ? "surface" : "centre") << " took "
           << units::duration(*took) << " from " << units::show(from, Kind::temperature) << " to "
           << units::show(to, Kind::temperature) << "\n";
    io.out << "cools as a steady " << units::show(h, Kind::coefficient)
           << ", a Grossmann severity of " << text::fixed(severity_of(h), 2) << " per inch\n";
    io.out << "nearest in Grossmann's table: " << best->name << " with "
           << label(static_cast<Agitation>(best_agitation)) << " agitation\n";
    return ok;
}

}  // namespace qw::cli
