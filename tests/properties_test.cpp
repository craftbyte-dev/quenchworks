// Properties that must hold for any steel the program takes, tried on random analyses from a
// fixed seed so a failure can be run again.
#include <cmath>
#include <random>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/carburize.hpp"
#include "quenchworks/composition.hpp"
#include "quenchworks/critical.hpp"
#include "quenchworks/hardenability.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/tempering.hpp"

using Catch::Matchers::WithinAbs;
using qw::Composition;
using qw::Element;

namespace {

// a low alloy steel within the ranges the models were fitted over
Composition random_steel(std::mt19937& rng) {
    auto in = [&](double lo, double hi) {
        return std::uniform_real_distribution<double>(lo, hi)(rng);
    };
    Composition k;
    k.set(Element::C, in(0.10, 0.65));
    k.set(Element::Mn, in(0.30, 1.40));
    k.set(Element::Si, in(0.10, 0.40));
    k.set(Element::Ni, in(0.0, 2.0));
    k.set(Element::Cr, in(0.0, 1.5));
    k.set(Element::Mo, in(0.0, 0.40));
    return k;
}

constexpr int tries = 200;

}  // namespace

TEST_CASE("more of any alloying element never lowers the ideal diameter") {
    std::mt19937 rng(38001);
    for (int i = 0; i < tries; ++i) {
        Composition k = random_steel(rng);
        double di = qw::ideal_diameter(k).di;
        for (Element e : {Element::Mn, Element::Si, Element::Ni, Element::Cr, Element::Mo}) {
            Composition more = k;
            more.set(e, k[e] + 0.05);
            INFO(k.str() << " plus 0.05 " << qw::symbol(e));
            CHECK(qw::ideal_diameter(more).di >= di);
        }
    }
}

TEST_CASE("a Jominy curve never rises and never passes the martensite hardness") {
    std::mt19937 rng(38002);
    for (int i = 0; i < tries; ++i) {
        Composition k = random_steel(rng);
        INFO(k.str());
        double top = qw::jominy::martensite_hrc(k.carbon());
        double last = 1e9;
        for (double d = 0.0015; d <= 0.08; d += 0.0025) {
            double h = qw::jominy::hardness_at(k, 7, d);
            CHECK(h <= top + 1e-9);
            CHECK(h <= last + 1e-9);
            last = h;
        }
    }
}

TEST_CASE("the critical temperatures keep their order") {
    std::mt19937 rng(38003);
    for (int i = 0; i < tries; ++i) {
        Composition k = random_steel(rng);
        qw::Critical c = qw::critical(k);
        INFO(k.str());
        CHECK(c.ac3 >= c.ac1);
        CHECK(c.ms > c.mf);
        CHECK(c.austenitize_low() >= (c.hypereutectoid ? c.ac1 : c.ac3) + 25);
    }
}

TEST_CASE("tempering only softens, and never below annealed") {
    std::mt19937 rng(38004);
    for (int i = 0; i < tries; ++i) {
        Composition k = random_steel(rng);
        INFO(k.str());
        double quenched = qw::hardness::to_vickers(
            {std::clamp(qw::jominy::martensite_hrc(k.carbon()), 20.0, 68.0),
             qw::hardness::Scale::hrc});
        double last = quenched;
        for (double p = 8000; p <= 20000; p += 500) {
            double hv = qw::tempering::tempered(k, quenched, p);
            CHECK(hv <= last + 1e-9);
            CHECK(hv >= qw::tempering::annealed(k) - 1e-9);
            last = hv;
        }
    }
}

TEST_CASE("hardness readings convert there and back") {
    std::mt19937 rng(38005);
    std::uniform_real_distribution<double> hrc(20, 68);
    for (int i = 0; i < tries; ++i) {
        double r = hrc(rng);
        double hv = qw::hardness::to_vickers({r, qw::hardness::Scale::hrc});
        CHECK_THAT(*qw::hardness::from_vickers(hv, qw::hardness::Scale::hrc), WithinAbs(r, 1e-9));
        if (auto hb = qw::hardness::from_vickers(hv, qw::hardness::Scale::hb)) {
            CHECK_THAT(qw::hardness::to_vickers({*hb, qw::hardness::Scale::hb}),
                       WithinAbs(hv, 1e-6));
        }
    }
}

TEST_CASE("a sealed case keeps its carbon and a gas never takes it past the potential") {
    std::mt19937 rng(38006);
    for (int i = 0; i < 20; ++i) {
        Composition k = random_steel(rng);
        k.set(Element::C, std::min(k.carbon(), 0.25));
        INFO(k.str());
        double potential = 0.8;
        qw::carburize::Profile gas =
            qw::carburize::run(k, {{925, 3 * 3600, potential}}, {qw::carburize::endothermic_beta});
        CHECK(gas.surface() <= potential * qw::carburize::alloy_factor(k) + 1e-9);
        for (std::size_t j = 1; j < gas.carbon.size(); ++j) {
            CHECK(gas.carbon[j] <= gas.carbon[j - 1] + 1e-9);
        }
        qw::carburize::Profile spread = qw::carburize::run(
            k, {{925, 3 * 3600, potential}, {925, 2 * 3600, 0}}, {qw::carburize::endothermic_beta});
        auto total = [](const qw::carburize::Profile& p) {
            double sum = 0;
            for (std::size_t j = 1; j < p.depths.size(); ++j) {
                sum += (p.carbon[j] + p.carbon[j - 1]) / 2 * (p.depths[j] - p.depths[j - 1]);
            }
            return sum;
        };
        CHECK_THAT(total(spread), Catch::Matchers::WithinRel(total(gas), 0.01));
    }
}

TEST_CASE("an analysis survives being written and read back") {
    std::mt19937 rng(38007);
    for (int i = 0; i < tries; ++i) {
        Composition k = random_steel(rng);
        Composition back = Composition::parse(k.str());
        for (std::size_t e = 0; e < qw::element_count; ++e) {
            auto el = static_cast<Element>(e);
            // written to two places, or three under a tenth
            CHECK_THAT(back[el], WithinAbs(k[el], k[el] < 0.1 ? 0.0005 : 0.005));
        }
    }
}
