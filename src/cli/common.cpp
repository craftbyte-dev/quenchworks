#include <fstream>
#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"
#include "quenchworks/version.hpp"

namespace qw::cli {

json::Value document(const std::string& kind) {
    json::Value v = json::Value::object();
    v.put("generator", std::string("quenchworks ") + version).put("kind", kind);
    return v;
}

json::Value analysis(const Composition& k) {
    json::Value v = json::Value::object();
    for (std::size_t i = 0; i < element_count; ++i) {
        auto e = static_cast<Element>(i);
        if (k[e] > 0 || e == Element::C) {
            v.put(std::string(symbol(e)), k[e]);
        }
    }
    return v;
}

void save(const std::string& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        throw InputError("cannot write " + path);
    }
    out << text;
    if (!out) {
        throw InputError("cannot write all of " + path);
    }
}

int tell(const std::vector<std::string>& found, std::ostream& out, std::string_view bullet,
         std::string_view heading, bool space) {
    if (found.empty()) {
        return ok;
    }
    if (space) {
        out << "\n";
    }
    if (!heading.empty()) {
        out << heading << "\n";
    }
    for (const std::string& f : found) {
        out << bullet << f << "\n";
    }
    return findings;
}

std::string thin(double metres) {
    bool us = units::shown() == units::System::us;
    return text::fixed(units::express(metres, us ? "in" : "mm", units::Kind::length), us ? 4 : 2);
}

std::string hrc_figure(double hrc) {
    return hrc < 20 ? "<20" : text::fixed(hrc, 1);
}

cooling::Shape shape_option(Args& args) {
    std::string word = args.option("shape").value_or("round");
    auto shape = cooling::shape_named(word);
    if (!shape) {
        throw UsageError("--shape is round or plate, not " + word);
    }
    return *shape;
}

Steel load_steel(Args& args) {
    auto analysis = args.option("analysis");
    auto grain = args.number("grain");
    std::vector<std::string> words = args.finish(0, 1);
    Steel s{};
    if (!words.empty()) {
        const Grade& g = grade(words[0]);
        s.name = std::string(g.name);
        s.composition = analysis ? Composition::parse(*analysis) : g.nominal();
        s.grain = g.grain;
    } else if (analysis) {
        s.name = "the analysis given";
        s.composition = Composition::parse(*analysis);
        s.grain = 7;
    } else {
        throw UsageError("name a grade or give --analysis");
    }
    if (grain) {
        if (!(*grain >= 1 && *grain <= 12)) {
            throw UsageError("--grain is an ASTM grain size from 1 to 12");
        }
        s.grain = *grain;
    }
    return s;
}

}  // namespace qw::cli
