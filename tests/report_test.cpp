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
    CHECK_THAT(r, ContainsSubstring("read off the Jominy curve by Lamont's method"));
    CHECK_THAT(r, ContainsSubstring("Worked by quenchworks "));
    CHECK(r.find("## The case") == std::string::npos);
}

TEST_CASE("a carburized job has its case and a short job its findings") {
    qw::Job gear = qw::load_job(example("ring-gear.ini"));
    std::string r = qw::report(gear, qw::treat(gear));
    CHECK_THAT(r, ContainsSubstring("1. Carburize 5.0 h at 925 C at 1.10% carbon potential."));
    CHECK_THAT(r, ContainsSubstring("## The case\n\n| depth mm | carbon % | finished HV |"));
    CHECK_THAT(r, ContainsSubstring("The effective case to 550 HV is "));
    CHECK_THAT(r, ContainsSubstring("the carburizing gas oxidizes the grain boundaries "));
    qw::Job axle = qw::load_job(example("trailer-axle.ini"));
    std::string a = qw::report(axle, qw::treat(axle));
    CHECK_THAT(a, ContainsSubstring("## Findings\n\n- the core comes to "));
    qw::units::ShowIn us(qw::units::System::us);
    std::string in_us = qw::report(axle, qw::treat(axle));
    CHECK_THAT(in_us, ContainsSubstring("| depth in |"));
    CHECK_THAT(in_us, ContainsSubstring("Austenitize at 1526 F"));
}

TEST_CASE("a report says what the job asks") {
    qw::Job gear = qw::load_job(example("ring-gear.ini"));
    std::string r = qw::report(gear, qw::treat(gear));
    CHECK_THAT(r, ContainsSubstring("## What the job asks\n\n| of | asked |\n| --- | --- |\n"
                                    "| surface | 56 to 63 HRC |\n| core | 25 to 45 HRC |\n"
                                    "| effective case | 0.5 to 1.2 mm |\n"));
    qw::Job asked = qw::read_job(
        "[steel]\ngrade = 52100\n[part]\nsize = 15 mm\n[austenitize]\ntemperature = 845 C\n"
        "[quench]\nmedium = oil\n[temper]\ntemperature = 175 C\n[require]\ngrain = 7\n"
        "retained = 20%\n");
    std::string a = qw::report(asked, qw::treat(asked));
    CHECK_THAT(a, ContainsSubstring("| grain | ASTM 7.0 or finer |"));
    CHECK_THAT(a, ContainsSubstring("| retained austenite | at most 20% |"));
    qw::Job none = qw::read_job(
        "[steel]\ngrade = 4140\n[part]\nsize = 30 mm\n[austenitize]\n"
        "temperature = 845 C\n[quench]\nmedium = oil\n");
    CHECK(qw::report(none, qw::treat(none)).find("## What the job asks") == std::string::npos);
}

TEST_CASE("a report of a nitrided, an austempered and a too hard job") {
    qw::Job spindle = qw::load_job(example("spindle-nitrided.ini"));
    std::string n = qw::report(spindle, qw::treat(spindle));
    CHECK_THAT(n,
               ContainsSubstring("## The nitrided case\n\n| at the surface | compound layer um |"));
    CHECK_THAT(n, ContainsSubstring("| gamma prime Fe4N |"));
    qw::Job clips = qw::load_job(example("austempered-clips.ini"));
    std::string a = qw::report(clips, qw::treat(clips));
    CHECK_THAT(a, ContainsSubstring("The part is austempered 2.0 h at 347 C and finishes as lower "
                                    "bainite."));
    qw::Job hard = qw::read_job(
        "[steel]\ngrade = 4140\n[part]\nsize = 30 mm\n[austenitize]\ntemperature = 845 C\n"
        "[quench]\nmedium = oil\nagitation = good\n[temper]\ntemperature = 450 C\n[require]\n"
        "surface = 28-32 HRC\n");
    std::string h = qw::report(hard, qw::treat(hard));
    CHECK_THAT(h, ContainsSubstring("## To put it right\n\ntemper it again for 2.0 h at "));
}
