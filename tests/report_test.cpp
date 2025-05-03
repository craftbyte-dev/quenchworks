#include "quenchworks/report.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/units.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::StartsWith;

namespace {

std::string example(const std::string& name) {
    return std::string(QUENCHWORKS_EXAMPLES) + "/" + name;
}

}  // namespace

TEST_CASE("a through hardened job written up") {
    qw::Job job = qw::load_job(example("pinion-shafts.ini"));
    std::string r = qw::report(job, qw::treat(job));
    CHECK_THAT(r, StartsWith("# pinion shafts, order 4471\n\n4140, a 45.0 mm round bar.\n"));
    CHECK_THAT(r, ContainsSubstring("## The steel\n\n| C | Mn | Si | Cr | Mo | Al | P | S |"));
    CHECK_THAT(r, ContainsSubstring("1. Austenitize at 845 C for 2.0 h.\n2. Quench in oil, good, "
                                    "at 60 C.\n3. Temper 2.0 h at 540 C.\n"));
    CHECK_THAT(r, ContainsSubstring("| depth mm | as quenched HRC | finished HRC |"));
    CHECK_THAT(r, ContainsSubstring("Nothing was found."));
    CHECK_THAT(r, ContainsSubstring("Worked by quenchworks "));
    CHECK(r.find("## The case") == std::string::npos);
}

TEST_CASE("a carburized job has its case and a short job its findings") {
    qw::Job gear = qw::load_job(example("ring-gear.ini"));
    std::string r = qw::report(gear, qw::treat(gear));
    CHECK_THAT(r, ContainsSubstring("1. Carburize 5.0 h at 925 C at 1.10% carbon potential."));
    CHECK_THAT(r, ContainsSubstring("## The case\n\n| depth mm | carbon % | finished HV |"));
    CHECK_THAT(r, ContainsSubstring("The effective case to 550 HV is "));
    qw::Job axle = qw::load_job(example("trailer-axle.ini"));
    std::string a = qw::report(axle, qw::treat(axle));
    CHECK_THAT(a, ContainsSubstring("## Findings\n\n- the core comes to "));
    qw::units::ShowIn us(qw::units::System::us);
    std::string in_us = qw::report(axle, qw::treat(axle));
    CHECK_THAT(in_us, ContainsSubstring("| depth in |"));
    CHECK_THAT(in_us, ContainsSubstring("Austenitize at 1526 F"));
}
