#include "quenchworks/treat.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/tempering.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::StartsWith;

namespace {

std::string job_text(const std::string& steel, const std::string& size, const std::string& at,
                     const std::string& quench, const std::string& rest) {
    return "[steel]\n" + steel + "\n[part]\nsize = " + size +
           "\n[austenitize]\ntemperature = " + at + "\n[quench]\n" + quench + "\n" + rest;
}

bool has(const std::vector<std::string>& found, const std::string& part) {
    for (const std::string& f : found) {
        if (f.find(part) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace

TEST_CASE("a sound job finds nothing") {
    qw::Job j = qw::read_job(job_text("grade = 4340", "40 mm", "830 C",
                                      "medium = oil\nagitation = moderate",
                                      "[temper]\ntemperature = 540 C\n[temper]\ntemperature = "
                                      "540 C\n"));
    qw::Treated t = qw::treat(j);
    CHECK(t.findings.empty());
    CHECK(t.parameter == qw::tempering::combined({{540, 7200}, {540, 7200}}));
    REQUIRE(t.tempered.size() == t.quenched.points.size());
    for (std::size_t i = 0; i < t.tempered.size(); ++i) {
        CHECK(t.tempered[i] <
              qw::hardness::to_vickers({t.quenched.points[i].hrc, qw::hardness::Scale::hrc}));
    }
    CHECK(t.surface() >= t.centre());
}

TEST_CASE("an austenitize too cold, too hot, or too short") {
    auto found = [](const std::string& at, const std::string& rest = "") {
        qw::Job j = qw::read_job(job_text("grade = 4140", "30 mm", at, "medium = oil",
                                          "[temper]\ntemperature = 550 C\n" + rest));
        return qw::treat(j).findings;
    };
    CHECK(has(found("760 C"), "is under Ac3"));
    CHECK(has(found("780 C"), "is under the 795 C the steel wants"));
    CHECK(has(found("900 C"), "the grain will coarsen"));
    CHECK(found("830 C").empty());
    qw::Job short_soak = qw::read_job(
        "[steel]\ngrade = 4140\n[part]\nsize = 100 mm\n[austenitize]\ntemperature = 845 "
        "C\ntime = 1 h\n[quench]\nmedium = oil\n[temper]\ntemperature = 550 C\n");
    CHECK(has(qw::treat(short_soak).findings, "a soak of 60 min is short for a 100.0 mm section"));
    qw::Job under = qw::read_job(job_text("grade = 4140", "30 mm", "700 C", "medium = oil", ""));
    CHECK_THROWS_AS(qw::treat(under), qw::ProcessError);
}

TEST_CASE("a bath too hot, no temper, and austenite left") {
    qw::Job hot =
        qw::read_job(job_text("grade = 4140", "30 mm", "845 C", "medium = water\nbath = 60 C", ""));
    auto f = qw::treat(hot).findings;
    CHECK(has(f, "a water bath at 60 C is over the 40 C it may run at"));
    CHECK(has(f, "there is no temper"));
    qw::Job bearing = qw::read_job(job_text("grade = 52100", "20 mm", "900 C", "medium = oil",
                                            "[temper]\ntemperature = 180 C\n"));
    CHECK(has(qw::treat(bearing).findings, "of the austenite is left after the quench"));
    qw::Job chilled = qw::read_job(job_text("grade = 52100", "20 mm", "900 C", "medium = oil",
                                            "[cold]\ntemperature = -196 C\n[temper]\n"
                                            "temperature = 180 C\n"));
    CHECK_FALSE(has(qw::treat(chilled).findings, "of the austenite is left"));
}

TEST_CASE("the hardness against what the job asks") {
    qw::Job j = qw::read_job(job_text("grade = 1045", "75 mm", "830 C", "medium = water",
                                      "[temper]\ntemperature = 425 C\n[require]\nsurface = 50-55 "
                                      "HRC\ncore = 40 HRC\n"));
    qw::Treated t = qw::treat(j);
    CHECK(has(t.findings, "the surface comes to "));
    CHECK(has(t.findings, "outside the 50 to 55 HRC asked"));
    CHECK(has(t.findings, "the core comes to "));
    CHECK(has(t.findings, "outside the at least 40 HRC asked"));
    qw::Job soft = qw::read_job(job_text("grade = 4140", "30 mm", "845 C", "medium = oil",
                                         "[temper]\ntemperature = 600 C\n[require]\ncore = 200-300 "
                                         "HB\n"));
    CHECK(qw::treat(soft).findings.empty());
}
