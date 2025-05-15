#include "quenchworks/anneal.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/critical.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"

using Catch::Matchers::WithinAbs;
namespace an = qw::anneal;
using an::Cycle;
using qw::cooling::Shape;

TEST_CASE("cycles by name") {
    CHECK(an::cycle("Normalize") == Cycle::normalize);
    CHECK(an::cycle("anneal") == Cycle::full);
    CHECK(an::label(Cycle::spheroidize) == "spheroidize");
    CHECK_THROWS_AS(an::cycle("bake"), qw::InputError);
}

TEST_CASE("each cycle's temperature from the critical temperatures") {
    qw::Composition k = qw::grade("1045").nominal();
    qw::Critical c = qw::critical(k);
    CHECK_THAT(an::plan(k, 7, Cycle::normalize, Shape::round, 0.05).celsius,
               WithinAbs(c.ac3 + 55, 1e-9));
    CHECK_THAT(an::plan(k, 7, Cycle::full, Shape::round, 0.05).celsius,
               WithinAbs(c.ac3 + 30, 1e-9));
    CHECK_THAT(an::plan(k, 7, Cycle::spheroidize, Shape::round, 0.05).celsius,
               WithinAbs(c.ac1 - 20, 1e-9));
    CHECK_THAT(an::plan(k, 7, Cycle::subcritical, Shape::round, 0.05).celsius,
               WithinAbs(c.ac1 - 50, 1e-9));
    // past the eutectoid, a full anneal starts from Ac1 and a normalize from Acm, held at 950 C
    qw::Composition bearing = qw::grade("52100").nominal();
    qw::Critical b = qw::critical(bearing);
    CHECK_THAT(an::plan(bearing, 8, Cycle::full, Shape::round, 0.05).celsius,
               WithinAbs(b.ac1 + 30, 1e-9));
    CHECK(an::plan(bearing, 8, Cycle::normalize, Shape::round, 0.05).celsius <= 950);
}

TEST_CASE("a normalized part is harder than an annealed one and a spheroidized one softest") {
    qw::Composition k = qw::grade("4140").nominal();
    an::Plan norm = an::plan(k, 7, Cycle::normalize, Shape::round, 0.05);
    an::Plan full = an::plan(k, 7, Cycle::full, Shape::round, 0.05);
    an::Plan sph = an::plan(k, 7, Cycle::spheroidize, Shape::round, 0.05);
    CHECK(norm.rate > full.rate);
    CHECK(norm.hv > full.hv);
    CHECK(sph.hv < full.hv);
    CHECK(sph.hold >= 8 * 3600);
    // a thin section normalizes harder than a thick one
    CHECK(an::plan(k, 7, Cycle::normalize, Shape::round, 0.015).hv >= norm.hv);
}
