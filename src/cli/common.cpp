#include <string>

#include "commands.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"

namespace qw::cli {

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
