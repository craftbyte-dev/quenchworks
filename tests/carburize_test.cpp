#include "quenchworks/carburize.hpp"

#include <cmath>
#include <limits>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using qw::Composition;
namespace cz = qw::carburize;

namespace {

constexpr double held = std::numeric_limits<double>::infinity();

}  // namespace

TEST_CASE("Tibbetts's diffusivity of carbon in austenite") {
    // at 925 C and 0.4% carbon it is about 1.6e-11 m2/s
    double d = cz::diffusivity(925, 0.4);
    double expected = 0.47e-4 * std::exp(-0.64) * std::exp(-(37000 - 2640) / (1.9872 * 1198.15));
    CHECK_THAT(d, WithinRel(expected, 1e-4));
    CHECK(d > 1e-11);
    CHECK(d < 3e-11);
    // hotter and richer both diffuse faster
    CHECK(cz::diffusivity(950, 0.4) > d);
    CHECK(cz::diffusivity(925, 0.8) > d);
}

TEST_CASE("the carbon austenite holds and the alloy factor") {
    CHECK(cz::saturation(700) == 0.77);
    CHECK_THAT(cz::saturation(1148), WithinAbs(2.11, 1e-12));
    CHECK_THAT(cz::saturation(925), WithinAbs(0.77 + 198.0 / 421 * 1.34, 1e-12));
    CHECK(cz::alloy_factor(Composition::parse("0.20C")) == 1);
    // chromium lowers the carbon held at an activity, silicon raises it
    CHECK(cz::alloy_factor(Composition::parse("0.20C 1.0Cr")) < 1);
    CHECK(cz::alloy_factor(Composition::parse("0.20C 1.0Si")) > 1);
    CHECK_THAT(cz::alloy_factor(Composition::parse("0.20C 0.8Mn 0.5Cr 0.5Ni 0.2Mo")),
               WithinAbs(std::pow(10.0, -0.0104 - 0.02 + 0.007 - 0.0026), 1e-12));
}

TEST_CASE("a surface held at its potential follows the error function") {
    // with the diffusivity near constant at low carbon, the profile is erfc's
    Composition k = Composition::parse("0.20C");
    cz::Profile p = cz::run(k, {{925, 4 * 3600, 0.30}}, {held}, 0.004, 401);
    double dc = cz::diffusivity(925, 0.25);
    double depth = 0.0005;
    double erfc = 0.20 + 0.10 * std::erfc(depth / (2 * std::sqrt(dc * 4 * 3600)));
    CHECK_THAT(p.surface(), WithinAbs(0.30, 1e-12));
    CHECK_THAT(p.at(depth), WithinAbs(erfc, 0.003));
    CHECK_THAT(p.carbon.back(), WithinAbs(0.20, 1e-4));
}

TEST_CASE("a gas hands carbon over at its own pace") {
    Composition k = qw::grade("8620").nominal();
    cz::Profile held_p = cz::run(k, {{925, 6 * 3600, 1.0}}, {held});
    cz::Profile gas = cz::run(k, {{925, 6 * 3600, 1.0}}, {cz::endothermic_beta});
    // the surface comes close to the potential times the alloy factor but stays under it
    double cap = 1.0 * cz::alloy_factor(k);
    CHECK(gas.surface() < cap);
    CHECK(gas.surface() > 0.85 * cap);
    CHECK_THAT(held_p.surface(), WithinAbs(cap, 1e-12));
    CHECK(gas.depth_to(0.4) < held_p.depth_to(0.4));
    // carbon never rises with depth
    for (std::size_t i = 1; i < gas.carbon.size(); ++i) {
        CHECK(gas.carbon[i] <= gas.carbon[i - 1] + 1e-12);
    }
}

TEST_CASE("a diffuse stage with no gas spreads the carbon without adding to it") {
    Composition k = Composition::parse("0.18C 0.8Mn");
    cz::Profile boosted = cz::run(k, {{930, 2 * 3600, 1.2}}, {held});
    cz::Profile diffused = cz::run(k, {{930, 2 * 3600, 1.2}, {930, 2 * 3600, 0}}, {held});
    CHECK(diffused.surface() < boosted.surface());
    CHECK(diffused.depth_to(0.4) > boosted.depth_to(0.4));
    // the carbon in the case is the same before and after, the far end sealed
    auto total = [](const cz::Profile& p) {
        double sum = 0;
        for (std::size_t i = 1; i < p.depths.size(); ++i) {
            sum += (p.carbon[i] + p.carbon[i - 1]) / 2 * (p.depths[i] - p.depths[i - 1]);
        }
        return sum;
    };
    CHECK_THAT(total(diffused), WithinRel(total(boosted), 0.01));
}

TEST_CASE("reading a profile") {
    cz::Profile p{{0, 0.001, 0.002}, {0.9, 0.5, 0.2}};
    CHECK_THAT(p.at(0.0005), WithinAbs(0.7, 1e-12));
    CHECK(p.at(-1) == 0.9);
    CHECK(p.at(1) == 0.2);
    CHECK_THAT(p.depth_to(0.4), WithinAbs(0.001 + 1.0 / 3 * 0.001, 1e-12));
    CHECK(p.depth_to(0.95) == 0);
    CHECK(p.depth_to(0.1) == 0.002);
}

TEST_CASE("a cycle that cannot be run") {
    Composition k = qw::grade("8620").nominal();
    CHECK_THROWS_AS(cz::run(k, {}, {held}), qw::InputError);
    CHECK_THROWS_AS(cz::run(k, {{700, 3600, 0.8}}, {held}), qw::InputError);
    CHECK_THROWS_AS(cz::run(k, {{925, 0, 0.8}}, {held}), qw::InputError);
    CHECK_THROWS_AS(cz::run(k, {{925, 3600, 1.6}}, {held}), qw::ProcessError);
    CHECK_THROWS_AS(cz::run(k, {{925, 3600, 0.8}}, {0}), qw::InputError);
    CHECK_THROWS_AS(cz::run(k, {{925, 3600, 0.8}}, {held}, 0), qw::InputError);
}

TEST_CASE("a carburized case hardens where its carbon is") {
    Composition k = qw::grade("8620").nominal();
    cz::Profile p =
        cz::run(k, {{925, 4 * 3600, 1.05}, {925, 2 * 3600, 0.8}}, {cz::endothermic_beta});
    cz::CaseHardness h = cz::harden(k, 7, p, 0.006, 60);
    REQUIRE(h.hv.size() == p.carbon.size());
    // the case is hard and the core is not
    CHECK(h.hv.front() > 650);
    CHECK(h.hv.back() < 450);
    double ecd = h.effective();
    CHECK(ecd > 0.0004);
    CHECK(ecd < p.depth_to(0.30));
    CHECK(h.effective(400) > ecd);
    CHECK(h.effective(2000) == 0);
    // more carbon at the surface keeps more austenite
    CHECK(h.retained.front() > h.retained.back());
}

TEST_CASE("too much carbon at the surface leaves austenite that softens it") {
    Composition k = qw::grade("8620").nominal();
    cz::Profile rich =
        cz::run(k, {{925, 4 * 3600, 1.25}}, {std::numeric_limits<double>::infinity()});
    cz::CaseHardness h = cz::harden(k, 7, rich, 0.003, 60);
    // the hardest point is under the surface, where there is less austenite
    double hardest = 0;
    std::size_t at = 0;
    for (std::size_t i = 0; i < h.hv.size(); ++i) {
        if (h.hv[i] > hardest) {
            hardest = h.hv[i];
            at = i;
        }
    }
    CHECK(at > 0);
    CHECK(h.retained.front() > 0.25);
    // a slower quench at the surface hardens less
    cz::CaseHardness slow = cz::harden(k, 7, rich, 0.030, 60);
    CHECK(slow.hv.back() < h.hv.back());
}

TEST_CASE("Harris's case depth") {
    // 4 h at 927 C (1700 F): the familiar 0.050 in, 1.27 mm
    CHECK_THAT(cz::harris_depth(927, 4 * 3600), WithinAbs(0.00127, 0.00002));
    // it grows as the root of the time
    CHECK_THAT(cz::harris_depth(927, 16 * 3600),
               WithinRel(2 * cz::harris_depth(927, 4 * 3600), 1e-12));
    CHECK(cz::harris_depth(955, 3600) > cz::harris_depth(900, 3600));
    CHECK(cz::harris_depth(925, 0) == 0);
    CHECK_THAT(cz::harris_time(925, cz::harris_depth(925, 5 * 3600)), WithinRel(5 * 3600, 1e-12));
    // the inch form at 1700 F for 4 h gives the same depth
    double rankine = 1700 + 459.67;
    double inches = 31.6 * 2 / std::pow(10.0, 6700 / rankine);
    CHECK_THAT(cz::harris_depth((1700 - 32) / 1.8, 4 * 3600), WithinRel(inches * 0.0254, 0.005));
    CHECK_THROWS_AS(cz::harris_depth(925, -1), qw::InputError);
    CHECK_THROWS_AS(cz::harris_time(925, 0), qw::InputError);
}

TEST_CASE("a boost and diffuse cycle planned for a surface and a case") {
    Composition k = qw::grade("8620").nominal();
    cz::Cycle c = cz::plan(k, 925, 1.10, 0.80, 0.0010);
    CHECK(c.boost > 0);
    CHECK(c.diffuse > 0);
    CHECK_THAT(c.profile.surface(), WithinAbs(0.80, 0.01));
    CHECK_THAT(c.profile.depth_to(0.40), WithinAbs(0.0010, 0.00003));
    CHECK_THAT(c.diffuse_potential, WithinAbs(0.80 / cz::alloy_factor(k), 1e-12));
    auto stages = c.stages(925, 1.10);
    REQUIRE(stages.size() == 2);
    CHECK(stages[0].potential == 1.10);
    CHECK(stages[1].seconds == c.diffuse);
    // a deeper case takes longer and boosts longer
    cz::Cycle deep = cz::plan(k, 925, 1.10, 0.80, 0.0015);
    CHECK(deep.boost + deep.diffuse > c.boost + c.diffuse);
    CHECK(deep.boost > c.boost);
    // a hotter cycle takes less time
    cz::Cycle hot = cz::plan(k, 950, 1.15, 0.80, 0.0010);
    CHECK(hot.boost + hot.diffuse < c.boost + c.diffuse);
}

TEST_CASE("cycles that cannot be planned") {
    Composition k = qw::grade("8620").nominal();
    CHECK_THROWS_AS(cz::plan(k, 925, 0.80, 0.80, 0.001), qw::ProcessError);
    CHECK_THROWS_AS(cz::plan(k, 925, 1.10, 0.15, 0.001), qw::ProcessError);
    CHECK_THROWS_AS(cz::plan(k, 925, 1.10, 0.80, 0.001, 0.10), qw::ProcessError);
    CHECK_THROWS_AS(cz::plan(k, 900, 1.10, 0.80, 0.008), qw::ProcessError);
}

TEST_CASE("an air furnace draws the carbon out of the skin") {
    Composition k = qw::grade("1080").nominal();
    cz::Decarburization d = cz::decarburize(k, 870, 2 * 3600, 0);
    CHECK(d.carbon.surface() < 0.05);
    CHECK(d.total > d.partial);
    CHECK(d.partial > d.complete);
    CHECK(d.complete > 0);
    CHECK(d.scale > 0.00002);
    CHECK(d.scale < 0.0002);
    // the affected depth grows as the root of the time
    cz::Decarburization longer = cz::decarburize(k, 870, 8 * 3600, 0);
    CHECK_THAT(longer.total / d.total, WithinRel(2.0, 0.15));
    // a gas a little under the steel's carbon draws less and scales nothing
    cz::Decarburization gas = cz::decarburize(k, 870, 2 * 3600, 0.6);
    CHECK(gas.complete == 0);
    CHECK(gas.scale == 0);
    CHECK(gas.partial < d.partial);
    CHECK_THROWS_AS(cz::decarburize(k, 870, 3600, 0.9), qw::ProcessError);
    CHECK_THROWS_AS(cz::decarburize(k, 870, 3600, -0.1), qw::ProcessError);
}

TEST_CASE("a low pressure carburizing cycle") {
    Composition k = qw::grade("8620").nominal();
    cz::Cycle v = cz::plan_vacuum(k, 950, 0.75, 0.0010);
    CHECK(v.diffuse_potential == 0);
    CHECK_THAT(v.profile.surface(), WithinAbs(0.75, 0.01));
    CHECK_THAT(v.profile.depth_to(0.40), WithinAbs(0.0010, 0.00003));
    CHECK(v.diffuse > v.boost);
    // the surface held at saturation boosts faster than a gas does at 950 C
    cz::Cycle gas = cz::plan(k, 950, 1.2, 0.75, 0.0010);
    CHECK(v.boost < gas.boost);
    CHECK_THROWS_AS(cz::plan_vacuum(k, 950, 0.15, 0.001), qw::ProcessError);
    CHECK_THROWS_AS(cz::plan_vacuum(k, 950, 1.8, 0.001), qw::ProcessError);
}

TEST_CASE("intergranular oxidation under endothermic gas") {
    Composition k = qw::grade("8620").nominal();
    double eight = cz::oxidation_depth(k, {{925, 8 * 3600, 1.0}});
    CHECK_THAT(eight, WithinRel(17e-6, 0.05));
    // four times as long goes twice as deep, and hotter goes deeper
    CHECK_THAT(cz::oxidation_depth(k, {{925, 32 * 3600, 1.0}}), WithinRel(2 * eight, 1e-9));
    CHECK(cz::oxidation_depth(k, {{955, 8 * 3600, 1.0}}) > eight);
    // a diffuse with no gas and a vacuum cycle add none
    CHECK_THAT(cz::oxidation_depth(k, {{925, 8 * 3600, 1.0}, {925, 4 * 3600, 0}}),
               WithinRel(eight, 1e-12));
    CHECK(cz::oxidation_depth(k, {{925, 8 * 3600, 1.0}}, true) == 0);
    // more chromium and manganese oxidize deeper
    CHECK(cz::oxidation_depth(Composition::parse("0.20C 1.2Mn 1.2Cr"), {{925, 8 * 3600, 1.0}}) >
          eight);
}

TEST_CASE("the nitrogen a carbonitriding gas holds") {
    CHECK_THAT(cz::nitrogen_potential(870, 5), WithinAbs(0.30, 1e-12));
    CHECK(cz::nitrogen_potential(820, 5) > cz::nitrogen_potential(870, 5));
    CHECK(cz::nitrogen_potential(870, 0) == 0);
    CHECK(cz::nitrogen_potential(800, 15) == 0.5);
    CHECK_THROWS_AS(cz::nitrogen_potential(870, -1), qw::InputError);
}
