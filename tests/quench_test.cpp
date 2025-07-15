#include "quenchworks/quench.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/furnace.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;

TEST_CASE("severity rises with agitation in every medium") {
    for (const qw::Quenchant& q : qw::quenchants()) {
        INFO(q.name);
        for (std::size_t i = 1; i < q.severity.size(); ++i) {
            CHECK(q.severity[i] > q.severity[i - 1]);
        }
        CHECK(q.hottest > q.bath);
        CHECK_FALSE(q.description.empty());
    }
}

TEST_CASE("the media in order of how fast they quench") {
    auto still = [](const char* name) { return qw::quenchant(name).severity[0]; };
    CHECK(still("air") < still("oil"));
    CHECK(still("oil") < still("fast oil"));
    CHECK(still("fast oil") < still("polymer"));
    CHECK(still("polymer") < still("water"));
    CHECK(still("water") < still("brine"));
    CHECK(qw::quenchant("Water").severity[0] == 0.95);
}

TEST_CASE("severity and the heat transfer coefficient") {
    // H = h / 2k, so an H of 1 per inch is 2 x 25 / 0.0254 W/m2K
    CHECK_THAT(qw::coefficient(1), WithinAbs(1968.503937, 1e-6));
    CHECK_THAT(qw::severity_of(qw::coefficient(0.35)), WithinAbs(0.35, 1e-12));
    qw::Quench q = qw::make_quench("oil", "moderate");
    CHECK(q.severity() == 0.37);
    CHECK_THAT(q.h(), WithinAbs(qw::coefficient(0.37), 1e-9));
    CHECK(q.bath == 60);
    CHECK(q.str() == "oil, moderate, at 60 C");
}

TEST_CASE("names and words that mean nothing") {
    CHECK(qw::agitation(" Violent ") == qw::Agitation::violent);
    CHECK(qw::label(qw::Agitation::good) == "good");
    try {
        qw::agitation("shaken");
        FAIL("read shaken");
    } catch (const qw::InputError& e) {
        CHECK_THAT(e.what(), ContainsSubstring("try none, mild, moderate"));
    }
    try {
        qw::quenchant("brien");
        FAIL("found brien");
    } catch (const qw::InputError& e) {
        CHECK_THAT(e.what(), ContainsSubstring("did you mean brine?"));
    }
    CHECK_THROWS_AS(qw::quenchant("mercury"), qw::InputError);
    CHECK(qw::quenchant_names().size() == qw::quenchants().size());
}

TEST_CASE("a medium not used at an agitation is refused") {
    qw::Quenchant odd{
        "test", "a medium only stirred", {0, 0.5, 0.6, 0.7, 0.8, 0.9}, 20, 50, {}, 1000, 4000};
    qw::Quench q{&odd, qw::Agitation::none, 20};
    CHECK_THROWS_AS(q.severity(), qw::InputError);
    q.agitation = qw::Agitation::mild;
    CHECK(q.severity() == 0.5);
}

TEST_CASE("a liquid's boiling curve") {
    qw::Quench oil = qw::make_quench("oil", "none");
    double mean = oil.h();
    // under the vapour blanket, at the peak of boiling, and in convection
    CHECK_THAT(oil.h_at(820), WithinAbs(0.5 * mean, 1e-9));
    CHECK_THAT(oil.h_at(600), WithinAbs(2.2 * mean, 1e-9));
    CHECK_THAT(oil.h_at(200), WithinAbs(0.45 * mean, 1e-9));
    // half way down from the blanket to the peak
    CHECK_THAT(oil.h_at(690), WithinAbs(mean * (0.5 + 0.5 * 1.7), 1e-9));
    // agitation breaks the blanket at a hotter surface
    qw::Quench stirred = qw::make_quench("oil", "good");
    CHECK(stirred.h_at(800) > stirred.h() * 0.5 + 1e-9);
    // air and salt draw heat evenly
    qw::Quench air = qw::make_quench("air", "none");
    CHECK(air.h_at(800) == air.h());
    CHECK(air.h_at(100) == air.h());
    for (const qw::Quenchant& q : qw::quenchants()) {
        INFO(q.name);
        if (q.stages.none()) {
            continue;
        }
        CHECK(q.stages.leidenfrost > q.stages.peak_at);
        CHECK(q.stages.peak_at > q.stages.boiling);
        CHECK(q.stages.peak > 1);
        CHECK(q.stages.vapour < 1);
    }
}

TEST_CASE("how far a load warms its tank") {
    const qw::Quenchant& oil = qw::quenchant("oil");
    // 500 kg from 845 C into 4000 litres of oil at 60 C
    double heat = 500 * qw::furnace::heat_per_kilogram(60, 845);
    double rise = qw::bath_rise(oil, 500, 845, 60, 4000);
    CHECK_THAT(rise, WithinAbs(heat / (4 * 870 * 2000), 1e-9));
    CHECK(rise > 25);
    CHECK(rise < 40);
    // water takes more than twice the heat a litre that oil does
    CHECK(qw::bath_rise(qw::quenchant("water"), 500, 845, 25, 4000) < rise / 2);
    // the litres for a rise give that rise back
    double litres = qw::litres_for(oil, 500, 845, 60, 10);
    CHECK_THAT(qw::bath_rise(oil, 500, 845, 60, litres), WithinAbs(10, 1e-9));
    CHECK_THROWS_AS(qw::bath_rise(qw::quenchant("air"), 500, 845, 25, 1000), qw::InputError);
    CHECK_THROWS_AS(qw::bath_rise(oil, 500, 845, 60, 0), qw::InputError);
    CHECK_THROWS_AS(qw::litres_for(oil, 500, 845, 60, 0), qw::InputError);
    for (const qw::Quenchant& q : qw::quenchants()) {
        INFO(q.name);
        CHECK((q.name == "air") == (q.density == 0));
    }
}

TEST_CASE("a polymer's concentration") {
    CHECK(qw::concentration_factor(15) == 1);
    CHECK(qw::concentration_factor(5) > 1);
    CHECK(qw::concentration_factor(25) < 1);
    CHECK_THROWS_AS(qw::concentration_factor(40), qw::InputError);
    qw::Quench q = qw::make_quench("polymer", "moderate");
    double usual = q.severity();
    q.concentration = 25;
    CHECK(q.severity() < usual);
    CHECK(q.str() == "polymer at 25%, moderate, at 35 C");
    // a weak solution quenches nearly as hard as water
    q.concentration = 5;
    CHECK(q.severity() > usual);
    CHECK(q.severity() < qw::make_quench("water", "moderate").severity() * 1.5);
    // the concentration means nothing to oil
    qw::Quench oil = qw::make_quench("oil", "moderate");
    oil.concentration = 25;
    CHECK(oil.severity() == 0.37);
}
