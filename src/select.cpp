#include "quenchworks/select.hpp"

#include <algorithm>

#include "quenchworks/hardenability.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/profile.hpp"

namespace qw {

std::vector<Candidate> candidates(const cooling::Run& run, double core_hrc,
                                  const std::vector<Use>& uses) {
    std::vector<Candidate> out;
    for (const Grade& g : grades()) {
        if (std::find(uses.begin(), uses.end(), g.use) == uses.end()) {
            continue;
        }
        Composition k = g.nominal();
        Profile p = as_quenched(k, g.grain, run);
        Candidate c{&g, p.surface(), p.centre(), ideal_diameter(k, g.grain).di, false};
        // the leanest heat the grade allows must make it too, as a buyer cannot choose the heat
        Profile lean = as_quenched(g.minimum(), std::min(g.grain + 1, 12.0), run);
        c.lean_centre = lean.centre();
        c.meets = c.lean_centre >= core_hrc;
        out.push_back(c);
    }
    std::stable_sort(out.begin(), out.end(), [](const Candidate& a, const Candidate& b) {
        return a.grade->price < b.grade->price;
    });
    return out;
}

const Candidate* cheapest(const std::vector<Candidate>& list) {
    for (const Candidate& c : list) {
        if (c.meets) {
            return &c;
        }
    }
    return nullptr;
}

}  // namespace qw
