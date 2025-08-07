#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/critical.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/hardenability.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/tempering.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/toolsteel.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {
namespace {

using units::Kind;

std::string temp(double c) {
    return units::show(c, Kind::temperature);
}

void print_critical(const Critical& c, std::ostream& out) {
    text::Table t({"", units::unit_of(Kind::temperature)});
    t.row({"Ac1, austenite starts on heating", units::figure(c.ac1, Kind::temperature)});
    if (c.hypereutectoid) {
        t.row({"Acm, the last cementite dissolves", units::figure(c.acm, Kind::temperature)});
    } else {
        t.row({"Ac3, the last ferrite goes", units::figure(c.ac3, Kind::temperature)});
    }
    t.row({"Bs, bainite starts", units::figure(c.bs, Kind::temperature)});
    t.row({"Ms, martensite starts", units::figure(c.ms, Kind::temperature)});
    t.row({"M90, nine tenths martensite", units::figure(c.mf, Kind::temperature)});
    out << t.str();
}

}  // namespace

int grades_command(Args& args, Streams& io) {
    auto use = args.option("use");
    bool as_json = args.flag("json");
    args.finish(0, 0);
    json::Value list = json::Value::array();
    text::Table t({"grade", "use", "C %", "Mn %", "Cr %", "Ni %", "Mo %", "description"});
    int shown = 0;
    for (const Grade& g : grades()) {
        if (use && text::lower(*use) != label(g.use) &&
            text::lower(*use) != std::string(label(g.use)).substr(0, use->size())) {
            continue;
        }
        Composition k = g.nominal();
        json::Value o = json::Value::object();
        o.put("name", std::string(g.name)).put("use", std::string(label(g.use)));
        o.put("description", std::string(g.description)).put("grain", g.grain);
        o.put("price", g.price).put("least", analysis(g.minimum()));
        o.put("most", analysis(g.maximum())).put("nominal", analysis(k));
        list.add(o);
        t.row({std::string(g.name), std::string(label(g.use)), text::fixed(k.carbon(), 2),
               text::fixed(k[Element::Mn], 2), text::fixed(k[Element::Cr], 2),
               text::fixed(k[Element::Ni], 2), text::fixed(k[Element::Mo], 2),
               std::string(g.description)});
        ++shown;
    }
    if (shown == 0) {
        throw UsageError(
            "no grades for the use " + *use +
            "; try through, carburizing, nitriding, spring, bearing, tool or stainless");
    }
    if (as_json) {
        json::Value v = document("grades");
        v.put("grades", list);
        io.out << v.str();
        return ok;
    }
    io.out << t.str();
    return ok;
}

int grade_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    std::vector<std::string> words = args.finish(1, 1);
    const Grade& g = grade(words[0]);
    Composition lo = g.minimum();
    Composition hi = g.maximum();
    if (as_json) {
        Composition mid = g.nominal();
        Critical c = critical(mid);
        json::Value v = document("grade");
        v.put("name", std::string(g.name)).put("description", std::string(g.description));
        v.put("use", std::string(label(g.use))).put("grain", g.grain).put("price", g.price);
        v.put("least", analysis(lo)).put("most", analysis(hi)).put("nominal", analysis(mid));
        v.put("ac1_c", c.ac1)
            .put(c.hypereutectoid ? "acm_c" : "ac3_c", c.hypereutectoid ? c.acm : c.ac3);
        v.put("ms_c", c.ms).put("di_m", ideal_diameter(mid, g.grain).di);
        if (auto data = toolsteel::find(g.name)) {
            v.put("harden_from_c", data->low).put("harden_to_c", data->high);
            v.put("quench", std::string(data->quench));
        } else {
            v.put("harden_from_c", c.austenitize_low()).put("harden_to_c", c.austenitize_high());
        }
        io.out << v.str();
        return ok;
    }
    Composition mid = g.nominal();
    io.out << g.name << ": " << g.description << " (" << label(g.use) << ")\n\n";
    text::Table t({"element", "least %", "most %", "taken as %"});
    for (std::size_t i = 0; i < element_count; ++i) {
        auto e = static_cast<Element>(i);
        if (hi[e] == 0) {
            continue;
        }
        int places = hi[e] < 0.1 ? 4 : 2;
        t.row({std::string(symbol(e)), lo[e] > 0 ? text::fixed(lo[e], places) : "",
               text::fixed(hi[e], places), text::fixed(mid[e], places)});
    }
    io.out << t.str() << "\n";
    Critical c = critical(mid);
    print_critical(c, io.out);
    if (auto data = toolsteel::find(g.name)) {
        io.out << "\nharden from " << temp(data->low) << " to " << temp(data->high)
               << " and quench in " << data->quench << ", by its makers' data, to "
               << text::fixed(data->quenched, 0) << " HRC\n";
    } else {
        io.out << "\nharden from " << temp(c.austenitize_low()) << " to "
               << temp(c.austenitize_high()) << "\n";
    }
    Hardenability h = ideal_diameter(mid, g.grain);
    io.out << "ideal critical diameter " << units::show(h.di, Kind::length) << " at ASTM grain "
           << text::fixed(g.grain, 0) << "\n";
    return ok;
}

int critical_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    Steel s = load_steel(args);
    Critical c = critical(s.composition);
    if (as_json) {
        json::Value v = document("critical");
        v.put("steel", s.name).put("analysis", analysis(s.composition));
        v.put("ac1_c", c.ac1)
            .put(c.hypereutectoid ? "acm_c" : "ac3_c", c.hypereutectoid ? c.acm : c.ac3);
        v.put("bs_c", c.bs).put("ms_c", c.ms).put("m90_c", c.mf);
        v.put("eutectoid_carbon_pct", c.eutectoid).put("hypereutectoid", c.hypereutectoid);
        v.put("austenitize_low_c", c.austenitize_low())
            .put("austenitize_high_c", c.austenitize_high());
        io.out << v.str();
        return ok;
    }
    io.out << s.name << ": " << s.composition.str() << "\n\n";
    print_critical(c, io.out);
    io.out << "\n"
           << (c.hypereutectoid ? "over" : "under") << " its eutectoid at "
           << text::fixed(c.eutectoid, 2) << "% carbon; harden from " << temp(c.austenitize_low())
           << " to " << temp(c.austenitize_high()) << "\n";
    if (c.ms < 100) {
        io.out << "martensite starts low, so expect austenite to be left at room temperature\n";
    }
    return ok;
}

int hardenability_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    Steel s = load_steel(args);
    Hardenability h = ideal_diameter(s.composition, s.grain);
    if (as_json) {
        json::Value v = document("hardenability");
        v.put("steel", s.name).put("analysis", analysis(s.composition)).put("grain", s.grain);
        v.put("base_m", h.base);
        json::Value factors = json::Value::object();
        for (const auto& [e, f] : h.factors) {
            factors.put(std::string(symbol(e)), f);
        }
        v.put("factors", factors).put("boron_factor", h.boron).put("grain_factor", h.grain);
        v.put("di_m", h.di);
        json::Value notes = json::Value::array();
        for (const std::string& n : h.notes) {
            notes.add(n);
        }
        v.put("notes", notes);
        io.out << v.str();
        return ok;
    }
    io.out << s.name << ": " << s.composition.str() << ", ASTM grain " << text::fixed(s.grain, 1)
           << "\n\n";
    text::Table t({"", "factor"});
    t.row({"carbon base, " + units::show(h.base, Kind::length), ""});
    for (const auto& [e, f] : h.factors) {
        t.row({std::string(symbol(e)) + " " + text::fixed(s.composition[e], 2) + "%",
               text::fixed(f, 3)});
    }
    if (h.boron != 1) {
        t.row({"boron", text::fixed(h.boron, 3)});
    }
    if (h.grain != 1) {
        t.row({"grain size", text::fixed(h.grain, 3)});
    }
    io.out << t.str() << "\nideal critical diameter " << units::show(h.di, Kind::length) << "\n";
    for (const std::string& n : h.notes) {
        io.out << "note: " << n << "\n";
    }
    return ok;
}

int compare_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    std::vector<std::string> words = args.finish(2, 6);
    std::vector<const Grade*> chosen;
    for (const std::string& w : words) {
        const Grade& g = grade(w);
        for (const Grade* earlier : chosen) {
            if (earlier == &g) {
                throw UsageError(std::string(g.name) + " is named twice");
            }
        }
        chosen.push_back(&g);
    }
    std::vector<std::string> head{""};
    for (const Grade* g : chosen) {
        head.emplace_back(g->name);
    }
    text::Table t(head);
    auto row = [&](const std::string& name, auto value) {
        std::vector<std::string> cells{name};
        for (const Grade* g : chosen) {
            cells.push_back(value(*g));
        }
        t.row(cells);
    };
    auto element = [&](Element e) {
        row(std::string(symbol(e)) + " %",
            [e](const Grade& g) { return text::fixed(g.nominal()[e], 2); });
    };
    row("use", [](const Grade& g) { return std::string(label(g.use)); });
    for (Element e :
         {Element::C, Element::Mn, Element::Si, Element::Ni, Element::Cr, Element::Mo}) {
        element(e);
    }
    std::string unit = units::unit_of(Kind::temperature);
    row("Ac1 " + unit,
        [](const Grade& g) { return units::figure(critical(g.nominal()).ac1, Kind::temperature); });
    row("Ac3 or Acm " + unit, [](const Grade& g) {
        Critical c = critical(g.nominal());
        return units::figure(c.hypereutectoid ? c.acm : c.ac3, Kind::temperature);
    });
    row("Ms " + unit,
        [](const Grade& g) { return units::figure(critical(g.nominal()).ms, Kind::temperature); });
    row("harden from " + unit, [](const Grade& g) {
        return units::figure(critical(g.nominal()).austenitize_low(), Kind::temperature);
    });
    row("ideal diameter " + std::string(units::unit_of(Kind::length)), [](const Grade& g) {
        return units::figure(ideal_diameter(g.nominal(), g.grain).di, Kind::length);
    });
    row("Jominy 10 mm HRC", [](const Grade& g) {
        double v = jominy::hardness_at(g.nominal(), g.grain, 0.010);
        return v < 20 ? std::string("<20") : text::fixed(v, 1);
    });
    row("2 h at 550 C HRC", [](const Grade& g) {
        Composition k = g.nominal();
        double full = hardness::to_vickers(
            {std::min(jominy::martensite_hrc(k.carbon()), 68.0), hardness::Scale::hrc});
        double hv = tempering::tempered(k, full, tempering::parameter(550, 7200));
        auto v = hardness::from_vickers(hv, hardness::Scale::hrc);
        return v ? text::fixed(*v, 1) : std::string("<20");
    });
    row("price", [](const Grade& g) { return text::fixed(g.price, 2); });
    if (as_json) {
        json::Value v = document("compare");
        json::Value list = json::Value::array();
        for (const Grade* g : chosen) {
            Composition k = g->nominal();
            json::Value o = json::Value::object();
            o.put("name", std::string(g->name)).put("nominal", analysis(k));
            o.put("ms_c", critical(k).ms).put("di_m", ideal_diameter(k, g->grain).di);
            o.put("jominy_10mm_hrc", jominy::hardness_at(k, g->grain, 0.010));
            o.put("price", g->price);
            list.add(o);
        }
        v.put("grades", list);
        io.out << v.str();
        return ok;
    }
    io.out << t.str();
    return ok;
}

}  // namespace qw::cli
