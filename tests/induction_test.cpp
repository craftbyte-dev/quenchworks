#include "quenchworks/induction.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/critical.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace in = qw::induction;

TEST_CASE("the reference depth hot and cold") {
    // hot steel at 10 kHz: 503 sqrt(1.2e-6 / 1e4) = 5.5 mm
    CHECK_THAT(in::reference_depth(900, 10000), WithinRel(503 * std::sqrt(1.2e-10), 1e-12));
    // cold and magnetic it is far shallower
    CHECK(in::reference_depth(20, 10000) < in::reference_depth(900, 10000) / 10);
    // a quarter of the frequency doubles it
    CHECK_THAT(in::reference_depth(900, 2500) / in::reference_depth(900, 10000),
               WithinRel(2.0, 1e-12));
    CHECK(in::permeability(800) == 1);
    CHECK(in::resistivity(2000) == in::resistivity(in::curie));
    CHECK_THROWS_AS(in::reference_depth(900, 0), qw::InputError);
}

TEST_CASE("the frequencies that suit a case") {
    in::Band one = in::frequencies(0.001);
    in::Band three = in::frequencies(0.003);
    CHECK(one.low < one.high);
    // a deeper case wants a lower frequency, by the square of the depth
    CHECK_THAT(one.high / three.high, WithinRel(9.0, 1e-12));
    // a millimetre wants some tens to hundreds of kilohertz
    CHECK(one.low > 50000);
    CHECK(one.high < 400000);
    CHECK_THAT(in::reference_depth(900, one.high), WithinRel(0.0012, 1e-9));
    CHECK_THROWS_AS(in::frequencies(0), qw::InputError);
}

TEST_CASE("heating a surface to harden it") {
    qw::Composition k = qw::grade("1045").nominal();
    in::Heating h = in::heat(k, 1.5e7, 30000, 0.002);
    CHECK_THAT(h.austenitize, WithinAbs(qw::critical(k).ac3 + 100, 1e-9));
    CHECK(h.seconds > 0.2);
    CHECK(h.seconds < 20);
    CHECK(h.surface > h.austenitize);
    CHECK(h.hardened >= 0.002);
    // more power gets there sooner with a hotter surface
    in::Heating hard = in::heat(k, 3e7, 30000, 0.002);
    CHECK(hard.seconds < h.seconds);
    CHECK(hard.surface > h.surface);
    // a deeper case takes longer
    CHECK(in::heat(k, 1.5e7, 30000, 0.004).seconds > h.seconds);
    // too little power never gets there
    CHECK_THROWS_AS(in::heat(k, 5e4, 30000, 0.004), qw::ProcessError);
    CHECK_THROWS_AS(in::heat(k, 0, 30000, 0.002), qw::InputError);
    CHECK_THROWS_AS(in::heat(k, 1e7, 30000, 0.05), qw::InputError);
}

TEST_CASE("the hardness through an induction hardened skin") {
    qw::Composition k = qw::grade("1045").nominal();
    in::Heating h = in::heat(k, 1e7, 30000, 0.002);
    auto layers = in::hardness_profile(k, h, 250);
    REQUIRE(layers.size() == 16);
    CHECK(layers.front().depth == 0);
    CHECK(layers.front().hv > 650);
    CHECK(layers.back().hv == 250);
    for (std::size_t i = 1; i < layers.size(); ++i) {
        CHECK(layers[i].hv <= layers[i - 1].hv);
    }
    CHECK_THROWS_AS(in::hardness_profile(k, h, 250, 1), qw::InputError);
}
