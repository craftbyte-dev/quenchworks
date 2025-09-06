#include <cmath>
#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/csv.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/quench.hpp"
#include "quenchworks/stats.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {

int hardness_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    if (args.flag("table")) {
        args.finish(0, 0);
        text::Table t({"HRC", "HV", "HB", "HRA", "MPa"});
        for (double hrc = 20; hrc <= 68 + 1e-9; hrc += 2) {
            double hv = hardness::to_vickers({hrc, hardness::Scale::hrc});
            auto hb = hardness::from_vickers(hv, hardness::Scale::hb);
            auto hra = hardness::from_vickers(hv, hardness::Scale::hra);
            t.row({text::fixed(hrc, 0), text::fixed(hv, 0), hb ? text::fixed(*hb, 0) : "",
                   hra ? text::fixed(*hra, 1) : "",
                   hv <= 650 ? text::fixed(hardness::tensile(hv) / 1e6, 0) : ""});
        }
        io.out << "ASTM E140 for steel, and the tensile strength each stands for to 650 HV\n\n"
               << t.str();
        return ok;
    }
    std::vector<std::string> words = args.finish(1, 2);
    std::string reading = words[0];
    if (words.size() == 2) {
        reading += " " + words[1];
    }
    hardness::Reading r = hardness::parse(reading);
    double hv = hardness::to_vickers(r);
    if (as_json) {
        json::Value v = document("hardness");
        v.put("reading", hardness::str(r.value, r.scale));
        for (auto sc : {hardness::Scale::hrc, hardness::Scale::hv, hardness::Scale::hb,
                        hardness::Scale::hra, hardness::Scale::hrb}) {
            if (auto x = hardness::from_vickers(hv, sc)) {
                v.put(text::lower(hardness::name(sc)), *x);
            }
        }
        if (hv >= 200 && hv <= 650) {
            v.put("tensile_pa", hardness::tensile(hv));
        }
        io.out << v.str();
        return ok;
    }
    text::Table t({"scale", "reading"});
    for (auto s : {hardness::Scale::hrc, hardness::Scale::hv, hardness::Scale::hb,
                   hardness::Scale::hra, hardness::Scale::hrb}) {
        auto v = hardness::from_vickers(hv, s);
        t.row({std::string(hardness::name(s)),
               v ? text::fixed(*v, s == hardness::Scale::hv || s == hardness::Scale::hb ? 0 : 1)
                 : "off scale"});
    }
    io.out << hardness::str(r.value, r.scale) << " is\n\n" << t.str();
    if (hv >= 200 && hv <= 650) {
        io.out << "\ntensile strength about " << text::fixed(hardness::tensile(hv) / 1e6, 0)
               << " MPa\n";
    }
    return ok;
}

int quenchants_command(Args& args, Streams& io) {
    auto how = args.option("agitation");
    bool as_json = args.flag("json");
    args.finish(0, 0);
    if (as_json) {
        json::Value v = document("quenchants");
        json::Value list = json::Value::array();
        for (const Quenchant& q : quenchants()) {
            json::Value o = json::Value::object();
            o.put("name", std::string(q.name)).put("description", std::string(q.description));
            json::Value sev = json::Value::object();
            for (int i = 0; i < 6; ++i) {
                sev.put(std::string(label(static_cast<Agitation>(i))),
                        q.severity[static_cast<std::size_t>(i)]);
            }
            o.put("severity_per_inch", sev).put("bath_c", q.bath).put("hottest_c", q.hottest);
            list.add(o);
        }
        v.put("quenchants", list);
        io.out << v.str();
        return ok;
    }
    if (how) {
        Agitation a = agitation(*how);
        text::Table t({"quenchant", "H per in", "h W/m2K",
                       "bath " + std::string(units::unit_of(units::Kind::temperature)),
                       "description"});
        for (const Quenchant& q : quenchants()) {
            double s = q.severity[static_cast<std::size_t>(a)];
            t.row({std::string(q.name), text::fixed(s, 2), text::fixed(coefficient(s), 0),
                   units::figure(q.bath, units::Kind::temperature), std::string(q.description)});
        }
        io.out << "Grossmann's severity with " << label(a) << " agitation\n\n" << t.str();
        return ok;
    }
    std::vector<std::string> head{"quenchant"};
    for (int i = 0; i < 6; ++i) {
        head.emplace_back(label(static_cast<Agitation>(i)));
    }
    text::Table t(head);
    for (const Quenchant& q : quenchants()) {
        std::vector<std::string> row{std::string(q.name)};
        for (double s : q.severity) {
            row.push_back(text::fixed(s, 2));
        }
        t.row(row);
    }
    io.out << "Grossmann's severity H, per inch, by agitation\n\n" << t.str();
    return ok;
}

int testpiece_command(Args& args, Streams& io) {
    auto thickness = args.quantity("thickness", units::Kind::length);
    auto diameter = args.quantity("diameter", units::Kind::length);
    double load = args.number("load").value_or(10);
    std::vector<std::string> words = args.finish(1, 2);
    std::string text = words[0] + (words.size() == 2 ? " " + words[1] : "");
    hardness::Reading r = hardness::parse(text);
    if (!thickness) {
        throw UsageError("give the piece's --thickness");
    }
    using units::Kind;
    double least = hardness::least_thickness(r, load);
    io.out << hardness::str(r.value, r.scale) << " on a piece "
           << units::show(*thickness, Kind::length) << " thick\n\n";
    if (r.scale == hardness::Scale::hv) {
        double d = hardness::vickers_diagonal(r.value, load);
        io.out << "under " << text::fixed(load, 0) << " kgf the diagonal is "
               << text::fixed(d * 1e6, 0) << " um; indents at least " << text::fixed(3 * d * 1e6, 0)
               << " um apart and " << text::fixed(2.5 * d * 1e6, 0) << " um from an edge\n";
    } else {
        io.out << "the indenter goes " << text::fixed(hardness::rockwell_depth(r) * 1e6, 0)
               << " um deep\n";
    }
    io.out << "the piece must be at least " << units::show(least, Kind::length) << " thick\n";
    int status = ok;
    if (*thickness < least) {
        io.out << "it is too thin; the anvil shows through the reading\n";
        status = findings;
    }
    if (diameter) {
        double add = hardness::cylinder_correction(r, *diameter);
        io.out << "on a " << units::show(*diameter, Kind::length) << " cylinder add "
               << text::fixed(add, 1) << ": " << hardness::str(r.value + add, r.scale) << " flat\n";
    }
    return status;
}

int stats_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    auto column = args.option("column");
    auto range = args.option("range");
    std::vector<std::string> words = args.finish(1, 1);
    csv::Table table = csv::load(words[0]);
    std::size_t col = column ? table.column(*column) : 0;
    std::string name = table.heading()[col];
    auto scale = hardness::scale(name);
    if (!scale) {
        throw InputError("the column " + name + " is not a hardness scale; name it hrc, hv or hb");
    }
    std::vector<double> readings;
    for (std::size_t r = 0; r < table.size(); ++r) {
        readings.push_back(table.number(r, col));
    }
    stats::Summary s = stats::summarize(readings);
    std::string unit(hardness::name(*scale));
    int places = *scale == hardness::Scale::hv || *scale == hardness::Scale::hb ? 0 : 1;
    if (as_json) {
        json::Value v = document("stats");
        v.put("column", name).put("count", static_cast<int>(s.count)).put("mean", s.mean);
        v.put("deviation", s.deviation).put("least", s.least).put("most", s.most);
        json::Value found = json::Value::array();
        int status = ok;
        if (range) {
            Requirement need = parse_requirement(*range);
            if (need.scale != *scale) {
                throw UsageError("the --range is in " + std::string(hardness::name(need.scale)) +
                                 " and the readings in " + unit);
            }
            std::optional<double> low = hardness::from_vickers(need.least, *scale);
            std::optional<double> high;
            if (!std::isinf(need.most)) {
                high = hardness::from_vickers(need.most, *scale);
            }
            int outside = 0;
            for (double r : readings) {
                outside += (low && r < *low - 1e-9) || (high && r > *high + 1e-9) ? 1 : 0;
            }
            auto c = stats::capability(s, low, high);
            v.put("range", need.str()).put("outside", outside);
            if (c) {
                if (c->cp) {
                    v.put("cp", *c->cp);
                }
                v.put("cpk", c->cpk);
            }
            if ((c && c->cpk < stats::wanted_cpk) || outside > 0) {
                found.add("the process is not capable of the range; a Cpk of " +
                          text::fixed(stats::wanted_cpk, 2) + " is wanted");
                status = findings;
            }
        }
        v.put("findings", found);
        io.out << v.str();
        return status;
    }
    io.out << s.count << " readings of " << unit << ": mean " << text::fixed(s.mean, places + 1)
           << ", standard deviation " << text::fixed(s.deviation, places + 2) << ", from "
           << text::fixed(s.least, places) << " to " << text::fixed(s.most, places) << "\n";
    if (!range) {
        return ok;
    }
    Requirement need = parse_requirement(*range);
    if (need.scale != *scale) {
        throw UsageError("the --range is in " + std::string(hardness::name(need.scale)) +
                         " and the readings in " + unit);
    }
    // the limits back on the readings' own scale
    std::optional<double> low = hardness::from_vickers(need.least, *scale);
    std::optional<double> high;
    if (!std::isinf(need.most)) {
        high = hardness::from_vickers(need.most, *scale);
    }
    int outside = 0;
    for (double r : readings) {
        outside += (low && r < *low - 1e-9) || (high && r > *high + 1e-9) ? 1 : 0;
    }
    auto c = stats::capability(s, low, high);
    io.out << "against " << need.str() << ": ";
    if (c) {
        if (c->cp) {
            io.out << "Cp " << text::fixed(*c->cp, 2) << ", ";
        }
        io.out << "Cpk " << text::fixed(c->cpk, 2);
    } else {
        io.out << "the readings do not vary";
    }
    io.out << "; " << outside << " outside\n";
    bool short_of = (c && c->cpk < stats::wanted_cpk) || outside > 0;
    if (short_of) {
        io.out << "\nthe process is not capable of the range; a Cpk of "
               << text::fixed(stats::wanted_cpk, 2) << " is wanted\n";
        return findings;
    }
    return ok;
}

}  // namespace qw::cli
