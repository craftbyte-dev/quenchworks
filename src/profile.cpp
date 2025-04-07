#include "quenchworks/profile.hpp"

#include <algorithm>

#include "quenchworks/error.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/kinetics.hpp"

namespace qw {

std::optional<double> Profile::depth_to(double hrc) const {
    if (points.front().hrc < hrc) {
        return std::nullopt;
    }
    for (std::size_t i = 1; i < points.size(); ++i) {
        const ProfilePoint& a = points[i - 1];
        const ProfilePoint& b = points[i];
        if (b.hrc < hrc) {
            double f = (a.hrc - hrc) / (a.hrc - b.hrc);
            return a.depth + f * (b.depth - a.depth);
        }
    }
    return points.back().depth;
}

Profile as_quenched(const Composition& k, double grain, const cooling::Run& run, int points) {
    if (points < 2) {
        throw InputError("a profile needs the surface and the centre at least");
    }
    Profile p;
    double half = run.size / 2;
    // heat converging on the centre can make it pass 700 C a shade faster than the point outside
    // it; Lamont's charts take each point inward as cooling no faster, and so does this
    double furthest = 0;
    for (int i = 0; i < points; ++i) {
        double from_surface = static_cast<double>(i) / (points - 1);
        std::size_t node = run.node_at(1 - from_surface);
        double rate = run.rate_at(node, 700);
        double j = std::max(cooling::equivalent_distance(rate), furthest);
        furthest = j;
        p.points.push_back({half - run.positions[node], rate, j, jominy::hardness_at(k, grain, j)});
    }
    return p;
}

Profile by_kinetics(const Composition& k, double grain, const cooling::Run& run, int points) {
    if (points < 2) {
        throw InputError("a profile needs the surface and the centre at least");
    }
    Profile p;
    double half = run.size / 2;
    double hv20 = hardness::to_vickers({20, hardness::Scale::hrc});
    for (int i = 0; i < points; ++i) {
        double from_surface = static_cast<double>(i) / (points - 1);
        std::size_t node = run.node_at(1 - from_surface);
        std::vector<double> temps;
        temps.reserve(run.times.size());
        for (const auto& moment : run.temps) {
            temps.push_back(moment[node]);
        }
        double rate = std::max(run.rate_at(node, 700), 1e-3);
        kinetics::Phases ph = kinetics::transform(k, grain, run.times, temps);
        double hv = kinetics::hardness(k, ph, rate);
        auto hrc = hardness::from_vickers(std::min(hv, 940.0), hardness::Scale::hrc);
        p.points.push_back({half - run.positions[node], rate, cooling::equivalent_distance(rate),
                            hrc ? *hrc : 20 * hv / hv20, ph.martensite});
    }
    return p;
}

}  // namespace qw
