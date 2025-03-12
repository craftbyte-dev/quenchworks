#include "quenchworks/job.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;

namespace {

const char* shafts =
    "[job]\n"
    "name = pinion shafts, order 4471\n"
    "[steel]\n"
    "grade = 4140\n"
    "[part]\n"
    "shape = round\n"
    "size = 45 mm\n"
    "length = 300 mm\n"
    "[austenitize]\n"
    "temperature = 845 C\n"
    "time = 90 min\n"
    "[quench]\n"
    "medium = oil\n"
    "agitation = moderate\n"
    "[temper]\n"
    "temperature = 550 C\n"
    "time = 2 h\n"
    "[temper]\n"
    "temperature = 540 C\n"
    "[require]\n"
    "surface = 28-34 HRC\n"
    "core = 25 HRC\n";

std::string message(const std::string& text) {
    try {
        qw::read_job(text, "shafts.ini");
    } catch (const qw::InputError& e) {
        return e.what();
    }
    return "";
}

}  // namespace

TEST_CASE("a job file read in full") {
    qw::Job j = qw::read_job(shafts, "shafts.ini");
    CHECK(j.name == "pinion shafts, order 4471");
    CHECK(j.grade == "4140");
    CHECK(j.composition == qw::grade("4140").nominal());
    CHECK(j.grain == 7);
    CHECK(j.shape == qw::cooling::Shape::round);
    CHECK_THAT(j.size, WithinAbs(0.045, 1e-15));
    CHECK_THAT(j.length, WithinAbs(0.3, 1e-15));
    CHECK(j.austenitize == 845);
    CHECK(j.soak == 5400);
    CHECK(j.soak_given);
    CHECK(j.quench.medium->name == "oil");
    CHECK(j.quench.agitation == qw::Agitation::moderate);
    CHECK(j.quench.bath == 60);
    REQUIRE(j.tempers.size() == 2);
    CHECK(j.tempers[1].celsius == 540);
    CHECK(j.tempers[1].seconds == 7200);
    REQUIRE(j.surface.has_value());
    CHECK(j.surface->str() == "28 to 34 HRC");
    CHECK(j.core->str() == "at least 25 HRC");
    CHECK_FALSE(j.cold.has_value());
}

TEST_CASE("what a job leaves out is worked out") {
    qw::Job j = qw::read_job(
        "[steel]\nanalysis = 0.45C 0.75Mn\n[part]\nsize = 2 in\n[austenitize]\ntemperature = "
        "1550 F\n[quench]\nmedium = water\nbath = 30 C\n[cold]\ntemperature = -80 C\n");
    CHECK(j.grade.empty());
    CHECK(j.grain == 7);
    CHECK(j.name == "the job");
    CHECK_THAT(j.soak, WithinAbs(3600 * 0.0508 / 0.025, 1e-9));
    CHECK_FALSE(j.soak_given);
    CHECK(j.quench.agitation == qw::Agitation::none);
    CHECK(j.quench.bath == 30);
    CHECK(j.cold == -80);
    CHECK(j.tempers.empty());
    CHECK_THAT(j.austenitize, WithinAbs(843.333, 0.001));
}

TEST_CASE("the soak rule") {
    CHECK(qw::soak_for(0.010) == 1800);
    CHECK(qw::soak_for(0.025) == 3600);
    CHECK(qw::soak_for(0.100) == 14400);
}

TEST_CASE("requirements as they are written") {
    qw::Requirement r = qw::parse_requirement("45 to 50 HRC");
    CHECK(r.least == qw::hardness::to_vickers({45, qw::hardness::Scale::hrc}));
    CHECK(r.met(r.least));
    CHECK_FALSE(r.met(r.most + 1));
    CHECK(qw::parse_requirement("300-350 HB").str() == "300 to 350 HB");
    CHECK(std::isinf(qw::parse_requirement("58 HRC").most));
    CHECK_THROWS_AS(qw::parse_requirement("50-45 HRC"), qw::InputError);
    CHECK_THROWS_AS(qw::parse_requirement("45-50"), qw::InputError);
    CHECK_THROWS_AS(qw::parse_requirement("45-90 HRC"), qw::InputError);
}

TEST_CASE("mistakes in a job file name the file and the line") {
    std::string base = shafts;
    CHECK(message("[steel]\ngrade = 4140\n") == "shafts.ini: a job needs a [part] section");
    CHECK_THAT(message(base + "[tempre]\ntemperature = 500\n"),
               ContainsSubstring("line 23: no section [tempre]; did you mean [temper]?"));
    CHECK_THAT(message(base + "[steel]\ngrade = 4340\n"),
               ContainsSubstring("line 23: [steel] is given twice"));
    std::string bad_grade = base;
    bad_grade.replace(bad_grade.find("grade = 4140"), 12, "grade = 4104");
    CHECK_THAT(message(bad_grade), ContainsSubstring("shafts.ini, line 4: no grade called 4104"));
    std::string bad_size = base;
    bad_size.replace(bad_size.find("45 mm"), 5, "45 kg");
    CHECK_THAT(message(bad_size), ContainsSubstring("line 7: size: kg is not a unit of length"));
    std::string no_temp = base;
    no_temp.replace(no_temp.find("temperature = 845 C\n"), 20, "");
    CHECK_THAT(message(no_temp), ContainsSubstring("[austenitize] needs temperature"));
    std::string bad_req = base;
    bad_req.replace(bad_req.find("25 HRC"), 6, "25 HRZ");
    CHECK_THAT(message(bad_req), ContainsSubstring("line 22: core: a hardness is a number"));
    CHECK_THAT(message("[steel]\n[part]\nsize = 10mm\n[austenitize]\ntemperature = 850\n[quench]\n"
                       "medium = oil\n"),
               ContainsSubstring("line 1: [steel] needs a grade or an analysis"));
    CHECK_THAT(message(base + "[cold]\nhow = deep\n"), ContainsSubstring("[cold] has no key how"));
    CHECK_THROWS_AS(qw::load_job("no/such/job.ini"), qw::InputError);
}
