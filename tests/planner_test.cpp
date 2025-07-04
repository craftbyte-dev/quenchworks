#include "quenchworks/planner.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/treat.hpp"

using Catch::Matchers::ContainsSubstring;
namespace pl = qw::planner;
using qw::cooling::Shape;

TEST_CASE("a plan for a through hardened shaft") {
    auto c = pl::choose("4140", Shape::round, 0.040, qw::parse_requirement("28-34 HRC"),
                        qw::parse_requirement("25 HRC"));
    REQUIRE(c.has_value());
    CHECK(c->job.tempers.size() == 1);
    CHECK(c->job.quench.medium->name != std::string("air"));
    // the job it writes reads back and checks clean
    std::string text = pl::write(c->job);
    CHECK_THAT(text, ContainsSubstring("[quench]\nmedium = "));
    CHECK_THAT(text, ContainsSubstring("surface = 28 to 34 HRC"));
    qw::Treated t = qw::treat(qw::read_job(text));
    CHECK(t.findings.empty());
}

TEST_CASE("the plan takes the gentlest quench that does it") {
    // a small 4340 part hardens in plain oil; a big 1045 one needs water
    auto nickel = pl::choose("4340", Shape::round, 0.025, qw::parse_requirement("38-44 HRC"));
    REQUIRE(nickel.has_value());
    CHECK(nickel->job.quench.medium->name == std::string("oil"));
    auto plain = pl::choose("1045", Shape::round, 0.020, qw::parse_requirement("30-40 HRC"));
    REQUIRE(plain.has_value());
    CHECK(plain->job.quench.severity() > nickel->job.quench.severity());
    // a tool steel that hardens in air is quenched in air
    auto die = pl::choose("A2", Shape::plate, 0.030, qw::parse_requirement("58-60 HRC"));
    REQUIRE(die.has_value());
    CHECK(die->job.quench.medium->name == std::string("air"));
}

TEST_CASE("a plan nothing can meet") {
    CHECK_FALSE(
        pl::choose("1018", Shape::round, 0.100, qw::parse_requirement("55-60 HRC")).has_value());
    CHECK_THROWS_AS(pl::choose("4104", Shape::round, 0.02, qw::parse_requirement("30-40 HRC")),
                    qw::InputError);
}
