#include "quenchworks/select.hpp"

#include <catch2/catch_test_macros.hpp>

#include "quenchworks/quench.hpp"

namespace c = qw::cooling;

namespace {

c::Run oil_bar(double size) {
    qw::Quench q = qw::make_quench("oil", "good");
    return c::cool(c::Shape::round, size, [q](double s) { return q.h_at(s); }, 850, q.bath);
}

}  // namespace

TEST_CASE("candidates come cheapest first and the cheapest that meets the need is chosen") {
    auto list = qw::candidates(oil_bar(0.050), 35, {qw::Use::through});
    REQUIRE(list.size() >= 5);
    for (std::size_t i = 1; i < list.size(); ++i) {
        CHECK(list[i].grade->price >= list[i - 1].grade->price);
    }
    const qw::Candidate* pick = qw::cheapest(list);
    REQUIRE(pick != nullptr);
    CHECK(pick->meets);
    CHECK(pick->lean_centre >= 35);
    // nothing cheaper meets it
    for (const qw::Candidate& cand : list) {
        if (&cand == pick) {
            break;
        }
        CHECK_FALSE(cand.meets);
    }
    // plain carbon steel does not harden a 50 mm centre in oil
    for (const qw::Candidate& cand : list) {
        if (cand.grade->name == "1045") {
            CHECK_FALSE(cand.meets);
        }
    }
}

TEST_CASE("a bigger section wants a richer steel, and a need too great has none") {
    auto small = qw::candidates(oil_bar(0.025), 40, {qw::Use::through});
    auto big = qw::candidates(oil_bar(0.100), 40, {qw::Use::through});
    const qw::Candidate* a = qw::cheapest(small);
    const qw::Candidate* b = qw::cheapest(big);
    REQUIRE(a != nullptr);
    CHECK((b == nullptr || b->grade->price >= a->grade->price));
    CHECK(qw::cheapest(qw::candidates(oil_bar(0.100), 65, {qw::Use::through})) == nullptr);
    CHECK(qw::candidates(oil_bar(0.025), 40, {}).empty());
}
