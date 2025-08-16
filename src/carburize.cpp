#include "quenchworks/carburize.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "quenchworks/critical.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/martensite.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::carburize {
namespace {

using E = Element;

constexpr double calories_r = 1.98720425864083;

void thomas(std::vector<double>& a, std::vector<double>& b, std::vector<double>& c,
            std::vector<double>& d) {
    std::size_t n = d.size();
    for (std::size_t i = 1; i < n; ++i) {
        double m = a[i] / b[i - 1];
        b[i] -= m * c[i - 1];
        d[i] -= m * d[i - 1];
    }
    d[n - 1] /= b[n - 1];
    for (std::size_t i = n - 1; i-- > 0;) {
        d[i] = (d[i] - c[i] * d[i + 1]) / b[i];
    }
}

}  // namespace

double diffusivity(double celsius, double carbon) {
    double c = std::clamp(carbon, 0.0, 2.0);
    double t = units::kelvin(celsius);
    double cm2 = 0.47 * std::exp(-1.6 * c) * std::exp(-(37000 - 6600 * c) / (calories_r * t));
    return cm2 * 1e-4;
}

double saturation(double celsius) {
    if (celsius <= 727) {
        return 0.77;
    }
    return 0.77 + (std::min(celsius, 1148.0) - 727) / (1148 - 727) * (2.11 - 0.77);
}

double alloy_factor(const Composition& k) {
    return std::pow(10.0, 0.055 * k[E::Si] - 0.013 * k[E::Mn] - 0.040 * k[E::Cr] +
                              0.014 * k[E::Ni] - 0.013 * k[E::Mo]);
}

double Profile::at(double depth) const {
    if (depth <= depths.front()) {
        return carbon.front();
    }
    for (std::size_t i = 1; i < depths.size(); ++i) {
        if (depth <= depths[i]) {
            double f = (depth - depths[i - 1]) / (depths[i] - depths[i - 1]);
            return carbon[i - 1] + f * (carbon[i] - carbon[i - 1]);
        }
    }
    return carbon.back();
}

double Profile::depth_to(double level) const {
    if (carbon.front() < level) {
        return 0;
    }
    for (std::size_t i = 1; i < depths.size(); ++i) {
        if (carbon[i] < level) {
            double f = (carbon[i - 1] - level) / (carbon[i - 1] - carbon[i]);
            return depths[i - 1] + f * (depths[i] - depths[i - 1]);
        }
    }
    return depths.back();
}

Profile run(const Composition& k, const std::vector<Stage>& stages, Transfer transfer, double depth,
            int nodes) {
    if (stages.empty()) {
        throw InputError("a carburizing cycle has at least one stage");
    }
    if (!(depth > 0) || nodes < 5) {
        throw InputError("a case is worked over some depth in five nodes or more");
    }
    if (!(transfer.beta > 0)) {
        throw InputError("the atmosphere hands some carbon to the surface");
    }
    for (const Stage& s : stages) {
        if (!(s.celsius > 800 && s.celsius < 1100)) {
            throw InputError("carburizing runs between 800 and 1100 C, not " +
                             text::fixed(s.celsius, 0) + " C");
        }
        if (!(s.seconds > 0)) {
            throw InputError("each stage of a cycle lasts some time");
        }
        if (s.potential > saturation(s.celsius)) {
            throw ProcessError("a potential of " + text::fixed(s.potential, 2) + "% is over the " +
                               text::fixed(saturation(s.celsius), 2) + "% austenite holds at " +
                               text::fixed(s.celsius, 0) + " C; it would soot and make carbide");
        }
    }
    auto n = static_cast<std::size_t>(nodes);
    double dx = depth / static_cast<double>(n - 1);
    double factor = alloy_factor(k);
    Profile p;
    for (std::size_t i = 0; i < n; ++i) {
        p.depths.push_back(dx * static_cast<double>(i));
    }
    std::vector<double> c(n, k.carbon());
    std::vector<double> a(n);
    std::vector<double> b(n);
    std::vector<double> up(n);
    std::vector<double> d(n);
    std::vector<double> width(n, dx);
    width.front() = width.back() = dx / 2;
    bool held = std::isinf(transfer.beta);
    for (const Stage& s : stages) {
        double target = s.potential * factor;
        bool gas = s.potential > 0;
        // a step a few times the time carbon takes to cross a node, never more than 30 s
        double dt = std::min(30.0, 4 * dx * dx / diffusivity(s.celsius, 1.0));
        double left = s.seconds;
        while (left > 1e-9) {
            double step = std::min(dt, left);
            left -= step;
            if (gas && held) {
                c[0] = target;
            }
            for (std::size_t i = 0; i < n; ++i) {
                a[i] = up[i] = 0;
                b[i] = width[i] / step;
                d[i] = width[i] / step * c[i];
                if (i > 0) {
                    double g = diffusivity(s.celsius, (c[i] + c[i - 1]) / 2) / dx;
                    a[i] = -g;
                    b[i] += g;
                }
                if (i + 1 < n) {
                    double g = diffusivity(s.celsius, (c[i] + c[i + 1]) / 2) / dx;
                    up[i] = -g;
                    b[i] += g;
                }
            }
            if (gas && held) {
                // the surface held at the potential
                a[0] = up[0] = 0;
                b[0] = 1;
                d[0] = target;
            } else if (gas) {
                b[0] += transfer.beta;
                d[0] += transfer.beta * target;
            }
            thomas(a, b, up, d);
            c = d;
        }
    }
    p.carbon = c;
    return p;
}

double harris_depth(double celsius, double seconds) {
    if (!(seconds >= 0)) {
        throw InputError("a carburizing time cannot be less than nothing");
    }
    return 802.6 * std::sqrt(seconds / 3600) / std::pow(10.0, 3720 / units::kelvin(celsius)) / 1000;
}

double harris_time(double celsius, double depth) {
    if (!(depth > 0)) {
        throw InputError("a case is some depth");
    }
    double per_root_hour = harris_depth(celsius, 3600);
    double root = depth / per_root_hour;
    return root * root * 3600;
}

std::vector<Stage> Cycle::stages(double celsius, double boost_potential) const {
    std::vector<Stage> out{{celsius, boost, boost_potential}};
    if (diffuse > 0) {
        out.push_back({celsius, diffuse, diffuse_potential});
    }
    return out;
}

Cycle plan(const Composition& k, double celsius, double boost_potential, double surface,
           double depth, double level, Transfer transfer) {
    double factor = alloy_factor(k);
    if (!(surface > k.carbon() && surface > level)) {
        throw ProcessError("the surface wanted is no richer than the core or the case's edge");
    }
    if (boost_potential * factor <= surface + 0.02) {
        throw ProcessError("a boost at " + text::fixed(boost_potential, 2) +
                           "% is no richer than the " + text::fixed(surface, 2) +
                           "% surface wanted");
    }
    if (!(level > k.carbon())) {
        throw ProcessError("the case is measured to a carbon over the core's own");
    }
    Cycle c{};
    c.diffuse_potential = surface / factor;
    double room = std::max(0.003, 3 * depth);
    // the surface a cycle of a total time ends at, with so much of it boosting
    auto finish = [&](double total, double boosting) {
        std::vector<Stage> st{{celsius, std::max(boosting, 1.0), boost_potential}};
        if (total - boosting > 1) {
            st.push_back({celsius, total - boosting, c.diffuse_potential});
        }
        return run(k, st, transfer, room, 81);
    };
    // for a total time, the boost that brings the surface to what is wanted
    auto fit = [&](double total) {
        double lo = 0;
        double hi = total;
        if (finish(total, hi).surface() < surface) {
            return hi;
        }
        for (int i = 0; i < 18; ++i) {
            double mid = (lo + hi) / 2;
            (finish(total, mid).surface() > surface ? hi : lo) = mid;
        }
        return (lo + hi) / 2;
    };
    double guess = harris_time(celsius, depth);
    double lo = guess / 8;
    double hi = std::min(guess * 4, 86400.0);
    if (finish(hi, fit(hi)).depth_to(level) < depth) {
        throw ProcessError("a case of " + text::fixed(depth * 1000, 2) + " mm to " +
                           text::fixed(level, 2) + "% C takes more than a day at " +
                           text::fixed(celsius, 0) + " C");
    }
    for (int i = 0; i < 18; ++i) {
        double mid = (lo + hi) / 2;
        (finish(mid, fit(mid)).depth_to(level) < depth ? lo : hi) = mid;
    }
    double total = (lo + hi) / 2;
    c.boost = fit(total);
    c.diffuse = std::max(total - c.boost, 0.0);
    c.profile = finish(total, c.boost);
    return c;
}

Decarburization decarburize(const Composition& k, double celsius, double seconds,
                            double potential) {
    if (!(potential >= 0) || potential >= k.carbon()) {
        throw ProcessError("an atmosphere at " + text::fixed(potential, 2) +
                           "% carbon does not draw carbon from a steel of " +
                           text::fixed(k.carbon(), 2) + "%");
    }
    bool air = potential == 0;
    // air takes the surface to almost nothing at once
    double surface = air ? 0.005 : potential;
    double room = std::max(0.002, 6 * std::sqrt(diffusivity(celsius, k.carbon()) * seconds));
    Decarburization d{};
    d.carbon = run(k, {{celsius, seconds, surface / alloy_factor(k)}},
                   {air ? std::numeric_limits<double>::infinity() : endothermic_beta},
                   std::min(room, 0.02));
    double core = k.carbon();
    // the carbon rises inward, so find where it comes back up to each level
    auto back_to = [&](double level) {
        const Profile& p = d.carbon;
        if (p.carbon.front() >= level) {
            return 0.0;
        }
        for (std::size_t i = 1; i < p.depths.size(); ++i) {
            if (p.carbon[i] >= level) {
                double f = (level - p.carbon[i - 1]) / (p.carbon[i] - p.carbon[i - 1]);
                return p.depths[i - 1] + f * (p.depths[i] - p.depths[i - 1]);
            }
        }
        return p.depths.back();
    };
    d.total = back_to(core * 0.98);
    d.partial = back_to(core * 0.90);
    d.complete = back_to(0.02);
    if (air) {
        double k_mm = 2.2 * std::exp(-166000 / (units::gas_constant * units::kelvin(celsius)));
        d.scale = std::sqrt(k_mm * seconds) / 1000;
    }
    return d;
}

Cycle plan_vacuum(const Composition& k, double celsius, double surface, double depth,
                  double level) {
    double held = (saturation(celsius) - 0.05) / alloy_factor(k);
    if (!(surface > k.carbon() && surface > level && level > k.carbon())) {
        throw ProcessError("the surface wanted is no richer than the core or the case's edge");
    }
    if (held * alloy_factor(k) <= surface) {
        throw ProcessError("the austenite holds no more carbon than the surface wanted");
    }
    Cycle c{};
    c.diffuse_potential = 0;
    double room = std::max(0.003, 3 * depth);
    auto finish = [&](double total, double boosting) {
        std::vector<Stage> st{{celsius, std::max(boosting, 1.0), held}};
        if (total - boosting > 1) {
            st.push_back({celsius, total - boosting, 0});
        }
        return run(k, st, {std::numeric_limits<double>::infinity()}, room, 81);
    };
    // with no gas in the diffuse, a longer boost leaves a richer surface for the same total
    auto fit = [&](double total) {
        double lo = 0;
        double hi = total;
        if (finish(total, hi).surface() < surface) {
            return hi;
        }
        for (int i = 0; i < 18; ++i) {
            double mid = (lo + hi) / 2;
            (finish(total, mid).surface() > surface ? hi : lo) = mid;
        }
        return (lo + hi) / 2;
    };
    double guess = harris_time(celsius, depth);
    double lo = guess / 10;
    double hi = std::min(guess * 4, 86400.0);
    if (finish(hi, fit(hi)).depth_to(level) < depth) {
        throw ProcessError("a case of " + text::fixed(depth * 1000, 2) +
                           " mm takes more than a "
                           "day at " +
                           text::fixed(celsius, 0) + " C");
    }
    for (int i = 0; i < 18; ++i) {
        double mid = (lo + hi) / 2;
        (finish(mid, fit(mid)).depth_to(level) < depth ? lo : hi) = mid;
    }
    double total = (lo + hi) / 2;
    c.boost = fit(total);
    c.diffuse = std::max(total - c.boost, 0.0);
    c.profile = finish(total, c.boost);
    return c;
}

double oxidation_depth(const Composition& k, const std::vector<Stage>& stages, bool vacuum) {
    if (vacuum) {
        return 0;
    }
    // how much more oxidizable the steel is than 8620
    double reactive =
        (1 + 2 * k[E::Cr] + 1.5 * k[E::Mn] + 3 * k[E::Si]) / (1 + 2 * 0.5 + 1.5 * 0.8 + 3 * 0.25);
    double squared = 0;
    for (const Stage& s : stages) {
        if (s.potential <= 0) {
            continue;
        }
        // the root of the time, faster hotter by an activation of 150 kJ/mol
        double rate = 6e-6 * std::exp(-150000 / units::gas_constant *
                                      (1 / units::kelvin(s.celsius) - 1 / units::kelvin(925)));
        squared += rate * rate * reactive * reactive * s.seconds / 3600;
    }
    return std::sqrt(squared);
}

double nitrogen_potential(double celsius, double ammonia) {
    if (!(ammonia >= 0)) {
        throw InputError("a gas holds no less than no ammonia");
    }
    return std::min(0.06 * ammonia * std::exp((870 - celsius) / 100), 0.5);
}

double CaseHardness::effective(double threshold) const {
    if (hv.front() < threshold) {
        return 0;
    }
    for (std::size_t i = 1; i < depths.size(); ++i) {
        if (hv[i] < threshold) {
            double f = (hv[i - 1] - threshold) / (hv[i - 1] - hv[i]);
            return depths[i - 1] + f * (depths[i] - depths[i - 1]);
        }
    }
    return depths.back();
}

CaseHardness harden(const Composition& k, double grain, const Profile& carbon, double jominy,
                    double quench_to) {
    CaseHardness out;
    for (std::size_t i = 0; i < carbon.depths.size(); ++i) {
        Composition local = k;
        local.set(E::C, std::min(carbon.carbon[i], most(E::C)));
        double hrc = jominy::hardness_at(local, grain, jominy);
        double hv = hrc >= 20 ? hardness::to_vickers({std::min(hrc, 68.0), hardness::Scale::hrc})
                              : hardness::to_vickers({20, hardness::Scale::hrc}) * hrc / 20;
        double ms = critical(local).ms;
        double kept = 1 - martensite::fraction(ms, quench_to);
        out.depths.push_back(carbon.depths[i]);
        out.retained.push_back(kept);
        out.hv.push_back(std::max(hv * (1 - kept) + austenite_hv * kept, 0.0));
    }
    return out;
}

}  // namespace qw::carburize
