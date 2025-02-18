#include "quenchworks/band.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/hardenability.hpp"
#include "quenchworks/jominy.hpp"

using Catch::Matchers::WithinAbs;
using qw::Composition;

TEST_CASE("a grade's band runs from its leanest heat to its richest") {
    const qw::Grade& g = qw::grade("4140");
    qw::Band b = qw::band(g);
    CHECK(b.grain_fine == 8);
    CHECK(b.grain_coarse == 5);
    CHECK_THAT(b.di_low, WithinAbs(qw::ideal_diameter(g.minimum(), 8).di, 1e-12));
    CHECK_THAT(b.di_high, WithinAbs(qw::ideal_diameter(g.maximum(), 5).di, 1e-12));
    CHECK(b.di_high > 1.5 * b.di_low);
    REQUIRE(b.points.size() == 21);
    for (const qw::BandPoint& p : b.points) {
        INFO(p.distance);
        CHECK(p.high >= p.low);
    }
    // the band is narrow at the quenched end, where only carbon counts, and widest part way
    double at_end = b.points.front().high - b.points.front().low;
    double at_15 = b.points[6].high - b.points[6].low;
    CHECK(at_end < 4);
    CHECK(at_15 > 3 * at_end);
}

TEST_CASE("the nominal heat sits inside its band") {
    for (const qw::Grade& g : qw::grades()) {
        INFO(g.name);
        for (double d : {0.003, 0.010, 0.025}) {
            double place = qw::place_in_band(g, g.nominal(), d);
            CHECK(place >= -1e-9);
            CHECK(place <= 1 + 1e-9);
        }
        CHECK(qw::outside(g, g.nominal()).empty());
        CHECK(qw::outside(g, g.minimum()).empty());
        CHECK(qw::outside(g, g.maximum()).empty());
    }
}

TEST_CASE("a heat off its grade's chemistry is named element by element") {
    const qw::Grade& g = qw::grade("4140");
    Composition heat = Composition::parse("0.44C 0.90Mn 0.25Si 1.15Cr 0.12Mo 0.020P 0.010S");
    auto found = qw::outside(g, heat);
    REQUIRE(found.size() == 3);
    CHECK(found[0] == "C 0.44% is over the 0.43% the grade allows");
    CHECK(found[1] == "Cr 1.15% is over the 1.10% the grade allows");
    CHECK(found[2] == "Mo 0.12% is under the 0.15% the grade asks for");
    // an element the grade does not allow at all
    auto nickel = qw::outside(g, Composition::parse("0.40C 0.85Mn 0.25Si 0.95Cr 0.2Mo 0.5Ni"));
    REQUIRE(nickel.size() == 1);
    CHECK(nickel[0] == "Ni 0.50% is over the 0.00% the grade allows");
    // a certificate rounds, so a hair past the end is let by
    CHECK(qw::outside(g, Composition::parse("0.431C 0.85Mn 0.25Si 0.95Cr 0.2Mo")).empty());
    auto boron = qw::outside(qw::grade("10B21"), Composition::parse("0.20C 0.85Mn 0.0002B"));
    REQUIRE(boron.size() == 1);
    CHECK(boron[0] == "B 0.0002% is under the 0.0005% the grade asks for");
}

TEST_CASE("a rich heat sits high in the band and a lean one low") {
    const qw::Grade& g = qw::grade("8620");
    double rich = qw::place_in_band(g, g.maximum(), 0.010);
    double lean = qw::place_in_band(g, g.minimum(), 0.010);
    CHECK(rich > 0.5);
    CHECK(lean < 0.5);
    // a heat with more chromium than the grade allows hardens past the top of the band
    Composition over = Composition::parse("0.23C 0.90Mn 0.35Si 0.70Ni 1.5Cr 0.25Mo");
    CHECK(qw::place_in_band(g, over, 0.010) > 1);
}
