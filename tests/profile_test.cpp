#include "quenchworks/profile.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/quench.hpp"

using Catch::Matchers::WithinAbs;
namespace c = qw::cooling;

TEST_CASE("hardness falls from the surface to the centre") {
    c::Run run = c::cool(c::Shape::round, 0.050, qw::make_quench("oil", "moderate").h(), 850, 60);
    qw::Profile p = qw::as_quenched(qw::grade("4140").nominal(), 7, run);
    REQUIRE(p.points.size() == 11);
    CHECK(p.points.front().depth == 0);
    CHECK_THAT(p.points.back().depth, WithinAbs(0.025, 1e-12));
    for (std::size_t i = 1; i < p.points.size(); ++i) {
        CHECK(p.points[i].hrc <= p.points[i - 1].hrc + 1e-9);
        CHECK(p.points[i].jominy >= p.points[i - 1].jominy);
        CHECK(p.points[i].depth > p.points[i - 1].depth);
    }
    CHECK(p.surface() > p.centre());
    // each point reads its Jominy hardness
    for (const qw::ProfilePoint& pt : p.points) {
        CHECK_THAT(
            pt.hrc,
            WithinAbs(qw::jominy::hardness_at(qw::grade("4140").nominal(), 7, pt.jominy), 1e-12));
    }
}

TEST_CASE("a deep hardening steel holds its hardness through a section a plain one does not") {
    c::Run run = c::cool(c::Shape::round, 0.075, qw::make_quench("oil", "good").h(), 850, 60);
    qw::Profile plain = qw::as_quenched(qw::grade("1045").nominal(), 7, run);
    qw::Profile alloy = qw::as_quenched(qw::grade("4340").nominal(), 7, run);
    CHECK(alloy.centre() > plain.centre() + 15);
    // 4340 keeps 40 HRC deeper in than 1045 does
    auto a = alloy.depth_to(40);
    auto b = plain.depth_to(40);
    REQUIRE(a.has_value());
    CHECK((!b || *a > *b));
}

TEST_CASE("depth to a hardness") {
    qw::Profile p;
    p.points = {{0, 100, 0.002, 55}, {0.005, 50, 0.005, 50}, {0.010, 20, 0.010, 40}};
    CHECK_THAT(*p.depth_to(45), WithinAbs(0.0075, 1e-12));
    CHECK_THAT(*p.depth_to(50), WithinAbs(0.005, 1e-12));
    CHECK(p.depth_to(56) == std::nullopt);
    CHECK(*p.depth_to(30) == 0.010);
    c::Run run = c::cool(c::Shape::round, 0.02, 2000, 850, 25);
    CHECK_THROWS_AS(qw::as_quenched(qw::grade("1045").nominal(), 7, run, 1), qw::InputError);
}

TEST_CASE("the hardness through a bar by the kinetics") {
    c::Run run = c::cool(c::Shape::round, 0.025, qw::make_quench("oil", "good").h(), 850, 60);
    qw::Profile p = qw::by_kinetics(qw::grade("4340").nominal(), 7, run);
    REQUIRE(p.points.size() == 11);
    for (const qw::ProfilePoint& pt : p.points) {
        CHECK(pt.martensite > 0.8);
        CHECK(pt.hrc > 45);
    }
    // a plain carbon steel in a big bar makes little martensite at its centre
    c::Run big = c::cool(c::Shape::round, 0.080, qw::make_quench("oil", "good").h(), 850, 60);
    qw::Profile plain = qw::by_kinetics(qw::grade("1045").nominal(), 7, big);
    CHECK(plain.points.back().martensite < 0.2);
    CHECK(plain.centre() < plain.surface() + 1e-9);
    CHECK(std::isnan(qw::as_quenched(qw::grade("1045").nominal(), 7, big).points[0].martensite));
    CHECK_THROWS_AS(qw::by_kinetics(qw::grade("1045").nominal(), 7, big, 1), qw::InputError);
}
