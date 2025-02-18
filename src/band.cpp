#include "quenchworks/band.hpp"

#include <algorithm>

#include "quenchworks/hardenability.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/text.hpp"

namespace qw {
namespace {

double fine_of(const Grade& g) {
    return std::min(g.grain + 1, 12.0);
}

double coarse_of(const Grade& g) {
    return std::max(g.grain - 2, 1.0);
}

}  // namespace

Band band(const Grade& g, double to, double step) {
    Composition lean = g.minimum();
    Composition rich = g.maximum();
    Band b{};
    b.grain_fine = fine_of(g);
    b.grain_coarse = coarse_of(g);
    b.di_low = ideal_diameter(lean, b.grain_fine).di;
    b.di_high = ideal_diameter(rich, b.grain_coarse).di;
    auto low = jominy::curve(lean, b.grain_fine, to, step);
    auto high = jominy::curve(rich, b.grain_coarse, to, step);
    for (std::size_t i = 0; i < low.size(); ++i) {
        b.points.push_back({low[i].distance, low[i].hrc, std::max(low[i].hrc, high[i].hrc)});
    }
    return b;
}

std::vector<std::string> outside(const Grade& g, const Composition& heat) {
    Composition lo = g.minimum();
    Composition hi = g.maximum();
    std::vector<std::string> out;
    for (std::size_t i = 0; i < element_count; ++i) {
        auto e = static_cast<Element>(i);
        int places = hi[e] > 0 && hi[e] < 0.1 ? 4 : 2;
        std::string name(symbol(e));
        // a hundredth under a half of a percent past the end is within the rounding a
        // certificate reports to
        double slack = 0.005 * std::max(hi[e], 0.01);
        if (heat[e] > hi[e] + slack) {
            out.push_back(name + " " + text::fixed(heat[e], places) + "% is over the " +
                          text::fixed(hi[e], places) + "% the grade allows");
        } else if (heat[e] < lo[e] - slack) {
            out.push_back(name + " " + text::fixed(heat[e], places) + "% is under the " +
                          text::fixed(lo[e], places) + "% the grade asks for");
        }
    }
    return out;
}

double place_in_band(const Grade& g, const Composition& heat, double distance) {
    double low = jominy::hardness_at(g.minimum(), fine_of(g), distance);
    double high = jominy::hardness_at(g.maximum(), coarse_of(g), distance);
    double mine = jominy::hardness_at(heat, g.grain, distance);
    if (high - low < 1e-9) {
        return mine < low ? -1 : (mine > high ? 2 : 0.5);
    }
    return (mine - low) / (high - low);
}

}  // namespace qw
