// Properties of the furnace, surface and quality models that must hold for any input in range,
// tried from fixed seeds so a failure can be run again.
#include <cmath>
#include <random>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/aging.hpp"
#include "quenchworks/basket.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/grain.hpp"
#include "quenchworks/induction.hpp"
#include "quenchworks/nitride.hpp"
#include "quenchworks/purge.hpp"
#include "quenchworks/relief.hpp"
#include "quenchworks/stats.hpp"

using Catch::Matchers::WithinAbs;

namespace {

double in(std::mt19937& rng, double lo, double hi) {
    return std::uniform_real_distribution<double>(lo, hi)(rng);
}

}  // namespace

TEST_CASE("aging hotter or longer never hardens 17-4 PH") {
    std::mt19937 rng(38201);
    for (int i = 0; i < 200; ++i) {
        double c = in(rng, 470, 640);
        double t = in(rng, 1800, 28800);
        CHECK(qw::aging::aged_hrc(c + 5, t) <= qw::aging::aged_hrc(c, t) + 1e-9);
        CHECK(qw::aging::aged_hrc(c, t * 1.5) <= qw::aging::aged_hrc(c, t) + 1e-9);
        CHECK(qw::aging::aged_tensile(c + 5, t) <= qw::aging::aged_tensile(c, t) + 1e-3);
    }
}

TEST_CASE("a nitrided zone grows with time and heat, and its hardness falls inward") {
    std::mt19937 rng(38202);
    qw::Composition k = qw::grade("4140").nominal();
    for (int i = 0; i < 100; ++i) {
        double c = in(rng, 480, 580);
        double h = in(rng, 4, 60) * 3600;
        double kn = in(rng, 0.2, 8);
        qw::nitride::Result r = qw::nitride::run(k, c, h, kn, 300);
        CHECK(qw::nitride::run(k, c, h * 2, kn, 300).diffusion > r.diffusion);
        CHECK(qw::nitride::run(k, c + 10, h, kn, 300).diffusion > r.diffusion);
        double last = r.surface_hv;
        for (double d = 0; d <= 2 * r.diffusion; d += r.diffusion / 10) {
            CHECK(r.hv_at(d) <= last + 1e-9);
            last = r.hv_at(d);
        }
    }
}

TEST_CASE("relief, purging and a sample's spread behave") {
    std::mt19937 rng(38203);
    for (int i = 0; i < 200; ++i) {
        double p = in(rng, 14000, 20000);
        CHECK(qw::relief::remaining(p + 100) < qw::relief::remaining(p));
        double v = in(rng, 0.5, 20);
        double q = in(rng, 1, 100) / 3600;
        CHECK(qw::purge::time_to(v, q * 2, 0.21, 0.01) < qw::purge::time_to(v, q, 0.21, 0.01));
        // shifting every reading shifts the mean and leaves the spread alone
        std::vector<double> r;
        for (int j = 0; j < 10; ++j) {
            r.push_back(in(rng, 28, 34));
        }
        qw::stats::Summary s = qw::stats::summarize(r);
        for (double& x : r) {
            x += 5;
        }
        qw::stats::Summary shifted = qw::stats::summarize(r);
        CHECK_THAT(shifted.mean, WithinAbs(s.mean + 5, 1e-9));
        CHECK_THAT(shifted.deviation, WithinAbs(s.deviation, 1e-9));
    }
}

TEST_CASE("a bigger basket never holds fewer parts and a hotter hold never shrinks a grain") {
    std::mt19937 rng(38204);
    qw::Composition plain = qw::Composition::parse("0.40C 0.80Mn");
    for (int i = 0; i < 200; ++i) {
        double side = in(rng, 0.3, 0.8);
        // parts that fit the basket one way or the other
        double d = in(rng, 0.01, side * 0.15);
        double l = in(rng, 0.03, side * 0.6);
        int count = qw::basket::fill(side, side * 0.7, side * 0.5, d, l, 0.01).count();
        int bigger = qw::basket::fill(side * 1.2, side * 0.7, side * 0.5, d, l, 0.01).count();
        CHECK(bigger >= count);
        double c = in(rng, 820, 1050);
        double t = in(rng, 600, 36000);
        double g = qw::grain::grow(plain, 20e-6, {{c, t}});
        CHECK(qw::grain::grow(plain, 20e-6, {{c + 20, t}}) >= g);
        CHECK(g >= 20e-6);
    }
}

TEST_CASE("induction: a deeper case takes longer at the same power") {
    std::mt19937 rng(38205);
    qw::Composition k = qw::grade("1045").nominal();
    for (int i = 0; i < 10; ++i) {
        double depth = in(rng, 0.0008, 0.003);
        double f = qw::induction::frequencies(depth).low * 1.5;
        double t = qw::induction::heat(k, 1e7, f, depth).seconds;
        CHECK(qw::induction::heat(k, 1e7, f, depth * 1.3).seconds > t);
    }
}
