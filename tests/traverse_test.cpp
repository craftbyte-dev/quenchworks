#include "quenchworks/traverse.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::WithinAbs;
namespace tv = qw::traverse;

namespace {

std::vector<tv::Reading> gear() {
    return {{0.0001, 720}, {0.0003, 712}, {0.0005, 690}, {0.0007, 640},
            {0.0009, 570}, {0.0011, 500}, {0.0013, 440}, {0.0015, 400},
            {0.0020, 380}, {0.0025, 375}, {0.0030, 376}};
}

}  // namespace

TEST_CASE("a carburized traverse read for its case") {
    tv::Result r = tv::evaluate(gear());
    CHECK(r.surface == 720);
    CHECK_THAT(r.core, WithinAbs((380.0 + 375 + 376) / 3, 1e-9));
    // 550 HV falls between 570 at 0.9 mm and 500 at 1.1 mm
    CHECK_THAT(r.effective, WithinAbs(0.0009 + 20.0 / 70 * 0.0002, 1e-12));
    CHECK(r.total > r.effective);
    CHECK(r.doubtful.empty());
    // to 513 HV, the SAE J423 50 HRC, the case reads deeper
    CHECK(tv::evaluate(gear(), 513).effective > r.effective);
    CHECK(tv::evaluate(gear(), 800).effective == 0);
}

TEST_CASE("a reading off its neighbours is doubted, and traverses that cannot be read") {
    auto odd = gear();
    odd[4].hv = 680;
    tv::Result r = tv::evaluate(odd);
    REQUIRE(r.doubtful.size() == 1);
    CHECK(r.doubtful[0].depth == 0.0009);
    CHECK_THROWS_AS(tv::evaluate({{0.1, 700}, {0.2, 600}, {0.3, 500}}), qw::InputError);
    CHECK_THROWS_AS(tv::evaluate({{0.1, 700}, {0.1, 600}, {0.3, 500}, {0.4, 400}}), qw::InputError);
    qw::csv::Table t = qw::csv::parse("depth,hv\n0.1,700\n-0.1,600\n");
    CHECK_THROWS_AS(tv::readings(t, 0.001), qw::InputError);
    auto read = tv::readings(qw::csv::parse("depth,hv\n0.1,700\n0.3,650\n"), 0.001);
    REQUIRE(read.size() == 2);
    CHECK_THAT(read[1].depth, WithinAbs(0.0003, 1e-15));
}
