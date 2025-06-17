#include <cmath>
#include <string>

#include "commands.hpp"
#include "quenchworks/band.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/cooling.hpp"
#include "quenchworks/critical.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/martensite.hpp"
#include "quenchworks/profile.hpp"
#include "quenchworks/quench.hpp"
#include "quenchworks/select.hpp"
#include "quenchworks/svg.hpp"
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
    bool as_json = args.flag("json");
    auto drawing = args.option("svg");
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
    if (as_json) {
        json::Value v = document("jominy");
        v.put("steel", s.name).put("analysis", analysis(s.composition)).put("grain", s.grain);
        v.put("martensite_hrc", jominy::martensite_hrc(s.composition.carbon()));
        v.put("half_martensite_hrc", jominy::half_martensite_hrc(s.composition.carbon()));
        json::Value points = json::Value::array();
        for (const jominy::Point& p : jominy::curve(s.composition, s.grain, to, step)) {
            json::Value pt = json::Value::object();
            pt.put("distance_m", p.distance).put("hrc", p.hrc);
            points.add(pt);
        }
        v.put("points", points);
        io.out << v.str();
        return ok;
    }
    if (drawing) {
        svg::Chart c;
        c.title = "Jominy curve of " + s.name;
        c.x_label = std::string("distance from the quenched end, ") + units::unit_of(Kind::length);
        c.y_label = "HRC";
        svg::Series line{s.name, {}, {}};
        for (const jominy::Point& p : jominy::curve(s.composition, s.grain, to, step / 4)) {
            line.x.push_back(
                units::express(p.distance, units::unit_of(Kind::length), Kind::length));
            line.y.push_back(p.hrc);
        }
        c.series.push_back(line);
        c.y_min = 10;
        c.y_max = 70;
        c.levels.push_back(
            {jominy::half_martensite_hrc(s.composition.carbon()), "half martensite"});
        save(*drawing, c.str());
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

int band_command(Args& args, Streams& io) {
    bool us = units::shown() == units::System::us;
    double to = args.quantity("to", Kind::length).value_or(us ? 2 * 0.0254 : 0.050);
    double step = args.quantity("step", Kind::length).value_or(us ? 0.0254 / 8 : 0.0025);
    auto analysis = args.option("analysis");
    auto drawing = args.option("svg");
    std::vector<std::string> words = args.finish(1, 1);
    if (!(to > jominy::first && to <= 0.1) || !(step >= 0.0005 && step <= to)) {
        throw UsageError("--to runs from 1.5 mm to 100 mm and --step from 0.5 mm to --to");
    }
    const Grade& g = grade(words[0]);
    Band b = band(g, to, step);
    std::optional<Composition> heat;
    if (analysis) {
        heat = Composition::parse(*analysis);
    }
    io.out << g.name << " hardenability band, grain " << text::fixed(b.grain_fine, 0) << " to "
           << text::fixed(b.grain_coarse, 0) << "; ideal critical diameter "
           << units::show(b.di_low, Kind::length) << " to " << units::show(b.di_high, Kind::length)
           << "\n\n";
    std::vector<std::string> head{units::unit_of(Kind::length), "least HRC", "most HRC"};
    if (heat) {
        head.push_back("heat HRC");
    }
    text::Table t(head);
    for (const BandPoint& p : b.points) {
        std::vector<std::string> row{units::figure(p.distance, Kind::length), hrc(p.low),
                                     hrc(p.high)};
        if (heat) {
            row.push_back(hrc(jominy::hardness_at(*heat, g.grain, p.distance)));
        }
        t.row(row);
    }
    io.out << t.str();
    if (drawing) {
        svg::Chart c;
        c.title = std::string(g.name) + " hardenability band";
        c.x_label = std::string("distance from the quenched end, ") + units::unit_of(Kind::length);
        c.y_label = "HRC";
        c.y_min = 10;
        c.y_max = 70;
        svg::Series low{"least", {}, {}, "#1f6f8b", true};
        svg::Series high{"most", {}, {}, "#1f6f8b", true};
        for (const BandPoint& p : b.points) {
            double x = units::express(p.distance, units::unit_of(Kind::length), Kind::length);
            low.x.push_back(x);
            low.y.push_back(p.low);
            high.x.push_back(x);
            high.y.push_back(p.high);
        }
        c.series.push_back(high);
        c.series.push_back(low);
        if (heat) {
            svg::Series mine{"heat", {}, {}, "#b0413e", false};
            for (const BandPoint& p : b.points) {
                mine.x.push_back(
                    units::express(p.distance, units::unit_of(Kind::length), Kind::length));
                mine.y.push_back(jominy::hardness_at(*heat, g.grain, p.distance));
            }
            c.series.push_back(mine);
        }
        save(*drawing, c.str());
    }
    if (!heat) {
        return ok;
    }
    std::vector<std::string> found = outside(g, *heat);
    io.out << "\n";
    if (found.empty()) {
        io.out << "the heat is within " << g.name << "; it sits "
               << text::fixed(100 * place_in_band(g, *heat, 0.010), 0)
               << "% of the way up the band at " << units::show(0.010, Kind::length) << "\n";
        return ok;
    }
    for (const std::string& f : found) {
        io.out << f << "\n";
    }
    return findings;
}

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
    Section s = load_section(args);
    args.finish(0, 0);
    double end = std::max(100.0, s.quench.bath + 20);
    cooling::Run run = cool_section(s, end);
    io.out << "a " << units::show(s.size, Kind::length) << " " << cooling::label(s.shape)
           << (s.shape == cooling::Shape::round ? " bar" : "") << " from "
           << units::show(s.start, Kind::temperature) << " in " << s.described << "\n\n";
    text::Table t({"where", "to 700 C", units::unit_of(Kind::rate) + std::string(" at 700"), "t8/5",
                   "to 300 C", "Jominy " + std::string(units::unit_of(Kind::length))});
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
    Section sec = load_section(args);
    auto surface = args.number("surface");
    auto core = args.number("core");
    std::string method = text::lower(args.option("method").value_or("lamont"));
    if (method != "lamont" && method != "kinetics") {
        throw UsageError("--method is lamont or kinetics, not " + method);
    }
    bool kinetic = method == "kinetics";
    Steel steel = load_steel(args);
    double end = std::max(100.0, sec.quench.bath + 20);
    cooling::Run run = cool_section(sec, end);
    Profile p = kinetic ? by_kinetics(steel.composition, steel.grain, run)
                        : as_quenched(steel.composition, steel.grain, run);
    if (as_json) {
        json::Value v = document("bar");
        v.put("method", kinetic ? "kinetics" : "lamont");
        v.put("steel", steel.name).put("shape", std::string(cooling::label(sec.shape)));
        v.put("size_m", sec.size).put("quench", sec.described).put("h_w_m2k", sec.h);
        v.put("from_c", sec.start);
        json::Value points = json::Value::array();
        for (const ProfilePoint& pt : p.points) {
            json::Value o = json::Value::object();
            o.put("depth_m", pt.depth).put("rate_700_k_s", pt.rate).put("jominy_m", pt.jominy);
            o.put("hrc", pt.hrc);
            points.add(o);
        }
        v.put("points", points);
        io.out << v.str();
        bool short_surface = surface && p.surface() < *surface;
        bool short_core = core && p.centre() < *core;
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
    text::Table t(head);
    for (const ProfilePoint& pt : p.points) {
        std::vector<std::string> row{units::figure(pt.depth, Kind::length),
                                     units::figure(pt.jominy, Kind::length), hrc(pt.hrc)};
        if (kinetic) {
            row.push_back(text::fixed(100 * pt.martensite, 0));
        }
        t.row(row);
    }
    io.out << t.str() << "\n";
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
    if (surface && p.surface() < *surface) {
        io.out << "the surface comes to " << text::fixed(p.surface(), 1) << " HRC, short of "
               << text::fixed(*surface, 1) << "\n";
        status = findings;
    }
    if (core && p.centre() < *core) {
        io.out << "the centre comes to " << text::fixed(p.centre(), 1) << " HRC, short of "
               << text::fixed(*core, 1) << "\n";
        status = findings;
    }
    return status;
}

int retained_command(Args& args, Streams& io) {
    auto austenitize = args.quantity("austenitize", Kind::temperature);
    double quench_to = args.quantity("quench-to", Kind::temperature).value_or(25);
    auto cold = args.quantity("cold", Kind::temperature);
    Steel s = load_steel(args);
    Critical c = critical(s.composition);
    double from = austenitize.value_or(c.austenitize_low());
    martensite::Outcome o =
        martensite::transform(s.composition, from, quench_to, cold.value_or(quench_to));
    io.out << s.name << " austenitized at " << units::show(from, Kind::temperature) << "\n\n";
    double dissolved = martensite::dissolved_carbon(s.composition, from);
    io.out << "carbon in the austenite " << text::fixed(dissolved, 2) << "% of "
           << text::fixed(s.composition.carbon(), 2) << "%; Ms "
           << units::show(o.ms, Kind::temperature) << "\n";
    io.out << "quenched to " << units::show(quench_to, Kind::temperature) << ": "
           << text::fixed(100 * o.quenched, 0) << "% martensite, "
           << text::fixed(100 * o.retained(), 0) << "% austenite retained\n";
    if (cold && *cold < quench_to) {
        io.out << "after " << units::show(*cold, Kind::temperature) << ": "
               << text::fixed(100 * o.after_cold, 0) << "% martensite, "
               << text::fixed(100 * o.retained_after_cold(), 0) << "% austenite retained\n";
    }
    double left = cold ? o.retained_after_cold() : o.retained();
    if (left > 0.15) {
        double for_ten = martensite::temperature_for(o.ms, 0.9);
        io.out << "\nmore than 15% austenite is left; cooling to "
               << units::show(for_ten, Kind::temperature)
               << " would bring it to a tenth, or temper it twice to turn it\n";
        return findings;
    }
    return ok;
}

int select_command(Args& args, Streams& io) {
    auto core = args.number("core");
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
    io.out << "a " << units::show(sec.size, Kind::length) << " " << cooling::label(sec.shape)
           << (sec.shape == cooling::Shape::round ? " bar" : "") << " in " << sec.described
           << ", the centre at least " << text::fixed(*core, 1) << " HRC as quenched\n\n";
    text::Table t({"grade", "price", "surface HRC", "centre HRC", "leanest centre", "meets"});
    for (const Candidate& c : list) {
        t.row({std::string(c.grade->name), text::fixed(c.grade->price, 2), hrc(c.surface),
               hrc(c.centre), hrc(c.lean_centre), c.meets ? "yes" : ""});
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
    args.finish(0, 0);
    if (!size || !took) {
        throw UsageError("give the probe's --size and the time it --took");
    }
    double h =
        cooling::fit_coefficient(shape, *size, start, bath, from, to, *took, surface ? 1 : 0);
    io.out << "a " << units::show(*size, Kind::length) << " " << cooling::label(shape)
           << " probe whose " << (surface ? "surface" : "centre") << " took "
           << units::duration(*took) << " from " << units::show(from, Kind::temperature) << " to "
           << units::show(to, Kind::temperature) << "\n";
    io.out << "cools as a steady " << units::show(h, Kind::coefficient)
           << ", a Grossmann severity of " << text::fixed(severity_of(h), 2) << " per inch\n";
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
    io.out << "nearest in Grossmann's table: " << best->name << " with "
           << label(static_cast<Agitation>(best_agitation)) << " agitation\n";
    return ok;
}

}  // namespace qw::cli
