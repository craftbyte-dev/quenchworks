#include <cmath>
#include <string>

#include "commands.hpp"
#include "quenchworks/band.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/critical.hpp"
#include "quenchworks/csv.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/martensite.hpp"
#include "quenchworks/svg.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {

using units::Kind;

int jominy_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    bool as_csv = args.flag("csv");
    auto drawing = args.option("svg");
    bool us = units::shown() == units::System::us;
    double to = args.quantity("to", Kind::length).value_or(us ? 2 * 0.0254 : 0.050);
    double step = args.quantity("step", Kind::length).value_or(us ? 0.0254 / 8 : 0.0025);
    auto wanted = args.number("hardness");
    auto measured_file = args.option("file");
    Steel s = load_steel(args);
    if (measured_file) {
        csv::Table table = csv::load(*measured_file);
        std::size_t dc = table.column("distance");
        std::size_t hc = table.column("hrc");
        std::vector<jominy::Point> readings;
        for (std::size_t r = 0; r < table.size(); ++r) {
            readings.push_back({table.number(r, dc) * (us ? 0.0254 : 0.001), table.number(r, hc)});
        }
        jominy::Comparison c = jominy::compare(s.composition, s.grain, readings);
        bool off = std::abs(c.bias) > 5;
        std::string why = "the heat is more than 5 HRC off the prediction; check its analysis";
        if (as_json) {
            json::Value v = document("jominy");
            v.put("steel", s.name).put("analysis", analysis(s.composition)).put("grain", s.grain);
            json::Value points = json::Value::array();
            for (std::size_t i = 0; i < c.measured.size(); ++i) {
                json::Value pt = json::Value::object();
                pt.put("distance_m", c.measured[i].distance).put("measured_hrc", c.measured[i].hrc);
                pt.put("predicted_hrc", c.predicted[i]);
                points.add(pt);
            }
            v.put("readings", points).put("bias_hrc", c.bias).put("rms_hrc", c.rms);
            json::Value found = json::Value::array();
            if (off) {
                found.add(why);
            }
            v.put("findings", found);
            io.out << v.str();
            return off ? findings : ok;
        }
        io.out << s.name << ": " << c.measured.size() << " readings against Just's regression\n\n";
        text::Table t({units::unit_of(Kind::length), "measured HRC", "predicted HRC", "off"});
        for (std::size_t i = 0; i < c.measured.size(); ++i) {
            t.row({units::figure(c.measured[i].distance, Kind::length),
                   text::fixed(c.measured[i].hrc, 1), hrc_figure(c.predicted[i]),
                   text::fixed(c.measured[i].hrc - c.predicted[i], 1)});
        }
        io.out << t.str() << "\nthe heat reads " << text::fixed(std::abs(c.bias), 1) << " HRC "
               << (c.bias >= 0 ? "harder" : "softer") << " than predicted on average, "
               << text::fixed(c.rms, 1) << " HRC root mean square\n";
        return tell(off ? std::vector<std::string>{why} : std::vector<std::string>{}, io.out);
    }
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
    if (!as_csv) {
        io.out << s.name << ": " << s.composition.str() << ", ASTM grain "
               << text::fixed(s.grain, 1) << "\n\n";
    }
    text::Table t({units::unit_of(Kind::length), "J 1/16 in", "HRC"});
    for (const jominy::Point& p : jominy::curve(s.composition, s.grain, to, step)) {
        t.row({units::figure(p.distance, Kind::length), text::fixed(p.distance / 0.0254 * 16, 1),
               hrc_figure(p.hrc)});
    }
    if (as_csv) {
        io.out << t.csv();
        return ok;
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
    bool as_csv = args.flag("csv");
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
    if (!as_csv) {
        io.out << g.name << " hardenability band, grain " << text::fixed(b.grain_fine, 0) << " to "
               << text::fixed(b.grain_coarse, 0) << "; ideal critical diameter "
               << units::show(b.di_low, Kind::length) << " to "
               << units::show(b.di_high, Kind::length) << "\n\n";
    }
    std::vector<std::string> head{units::unit_of(Kind::length), "least HRC", "most HRC"};
    if (heat) {
        head.push_back("heat HRC");
    }
    text::Table t(head);
    for (const BandPoint& p : b.points) {
        std::vector<std::string> row{units::figure(p.distance, Kind::length), hrc_figure(p.low),
                                     hrc_figure(p.high)};
        if (heat) {
            row.push_back(hrc_figure(jominy::hardness_at(*heat, g.grain, p.distance)));
        }
        t.row(row);
    }
    if (as_csv) {
        io.out << t.csv();
        return ok;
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
    return tell(found, io.out, "", "", false);
}

int retained_command(Args& args, Streams& io) {
    auto austenitize = args.quantity("austenitize", Kind::temperature);
    double quench_to = args.quantity("quench-to", Kind::temperature).value_or(25);
    auto cold = args.quantity("cold", Kind::temperature);
    bool as_json = args.flag("json");
    Steel s = load_steel(args);
    Critical c = critical(s.composition);
    double from = austenitize.value_or(c.austenitize_low());
    martensite::Outcome o =
        martensite::transform(s.composition, from, quench_to, cold.value_or(quench_to));
    if (as_json) {
        json::Value v = document("retained");
        v.put("steel", s.name).put("austenitize_c", from);
        v.put("dissolved_carbon_pct", martensite::dissolved_carbon(s.composition, from));
        v.put("ms_c", o.ms).put("quench_to_c", quench_to).put("martensite", o.quenched);
        v.put("retained", o.retained());
        if (cold) {
            v.put("cold_c", *cold).put("retained_after_cold", o.retained_after_cold());
        }
        io.out << v.str();
        return (cold ? o.retained_after_cold() : o.retained()) > 0.15 ? findings : ok;
    }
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

}  // namespace qw::cli
