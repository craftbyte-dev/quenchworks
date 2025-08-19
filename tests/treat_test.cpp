#include "quenchworks/treat.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/grain.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/report.hpp"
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

TEST_CASE("a carburized job hardens its case and checks its depth") {
    std::string gear =
        "[steel]\ngrade = 8620\n[part]\nshape = plate\nsize = 8 mm\n[carburize]\ntemperature = "
        "925 C\ntime = 5 h\npotential = 1.10\n[carburize]\ntemperature = 925 C\ntime = 2 h\n"
        "potential = 0.85\n[austenitize]\ntemperature = 845 C\n[quench]\nmedium = fast oil\n"
        "agitation = strong\n[temper]\ntemperature = 165 C\n";
    qw::Treated t = qw::treat(qw::read_job(gear + "[require]\ncase = 0.5-1.2 mm\n"));
    REQUIRE(t.carbon.has_value());
    REQUIRE(t.case_quenched.has_value());
    CHECK(t.case_tempered.size() == t.carbon->carbon.size());
    CHECK(t.effective_case > 0.0005);
    CHECK(t.surface() == t.case_tempered.front());
    CHECK(t.surface() > t.centre() + 200);
    CHECK_FALSE(has(t.findings, "effective case"));
    // asked deeper than it comes, and hardened hotter than carburized
    qw::Treated deep = qw::treat(qw::read_job(gear + "[require]\ncase = 1.5-2.0 mm\n"));
    CHECK(has(deep.findings, "the effective case comes to "));
    std::string hot = gear;
    hot.replace(hot.find("845 C"), 5, "960 C");
    CHECK(
        has(qw::treat(qw::read_job(hot)).findings, "hardened from hotter than it was carburized"));
    // a rich potential to the end leaves carbide and austenite at the surface
    std::string rich = gear;
    rich.replace(rich.find("potential = 0.85"), 16, "potential = 1.25");
    qw::Treated r = qw::treat(qw::read_job(rich));
    CHECK(has(r.findings, "over 0.95% leaves carbide"));
}

TEST_CASE("the grain grows through the carburize and the austenitize") {
    std::string base =
        "[part]\nsize = 30 mm\n[austenitize]\ntemperature = 845 C\ntime = 1 h\n"
        "[quench]\nmedium = oil\n[temper]\ntemperature = 550 C\n";
    // a library grade is fine grained: its grain grows only to the pinned limit
    qw::Treated graded = qw::treat(qw::read_job("[steel]\ngrade = 4140\n" + base));
    CHECK(graded.grain >= qw::grain::astm(qw::grain::pinned_limit) - 1e-9);
    CHECK(graded.grain <= 7);
    // a heat with no aluminium held long and hot coarsens
    std::string hot =
        "[steel]\nanalysis = 0.40C 0.85Mn 0.25Si 0.95Cr 0.2Mo\n[part]\nsize = 30 "
        "mm\n[austenitize]\ntemperature = 1050 C\ntime = 4 h\n[quench]\nmedium = "
        "oil\n[temper]\ntemperature = 550 C\n";
    qw::Treated coarse = qw::treat(qw::read_job(hot));
    CHECK(coarse.grain < 4);
    CHECK(has(coarse.findings, "the grain grows to ASTM "));
    // a coarser grain hardens deeper
    CHECK(coarse.quenched.centre() > graded.quenched.centre());
}

TEST_CASE("a water quench of a rich steel risks cracking it, and parts grow") {
    std::string brine =
        "[steel]\ngrade = 4340\n[part]\nsize = 40 mm\n[austenitize]\ntemperature "
        "= 830 C\n[quench]\nmedium = brine\n[temper]\ntemperature = 540 C\n";
    qw::Treated t = qw::treat(qw::read_job(brine));
    CHECK(t.cracking.risk == qw::distortion::Risk::high);
    CHECK(has(t.findings, "the quench risks cracking the part"));
    std::string oil =
        "[steel]\ngrade = 4140\n[part]\nsize = 25 mm\n[austenitize]\ntemperature = "
        "845 C\n[quench]\nmedium = oil\nagitation = good\n";
    qw::Treated q = qw::treat(qw::read_job(oil));
    CHECK(q.growth > 0.0005);
    qw::Treated tempered = qw::treat(qw::read_job(oil + "[temper]\ntemperature = 600 C\n"));
    CHECK(tempered.growth < q.growth);
}

TEST_CASE("a tool steel is hardened and tempered by its makers' data") {
    std::string die =
        "[steel]\ngrade = D2\n[part]\nshape = plate\nsize = 40 mm\n[austenitize]\n"
        "temperature = 1010 C\n[quench]\nmedium = air\n[temper]\ntemperature = "
        "510 C\n[temper]\ntemperature = 510 C\n";
    qw::Treated t = qw::treat(qw::read_job(die));
    CHECK(t.findings.empty());
    for (const qw::ProfilePoint& p : t.quenched.points) {
        CHECK(p.hrc == 63);
    }
    auto hrc = qw::hardness::from_vickers(t.surface(), qw::hardness::Scale::hrc);
    REQUIRE(hrc.has_value());
    CHECK_THAT(*hrc, Catch::Matchers::WithinAbs(58, 0.05));
    // hardened from too cold or too hot for D2
    std::string cold = die;
    cold.replace(cold.find("1010 C"), 6, "930 C");
    CHECK(has(qw::treat(qw::read_job(cold)).findings, "too few carbides dissolve"));
    std::string hot = die;
    hot.replace(hot.find("1010 C"), 6, "1080 C");
    CHECK(has(qw::treat(qw::read_job(hot)).findings, "it keeps austenite and the grain grows"));
}

TEST_CASE("a nitrided job hardens its surface over a tempered core") {
    std::string spindle =
        "[steel]\ngrade = 4140\n[part]\nsize = 40 mm\n[austenitize]\ntemperature "
        "= 845 C\n[quench]\nmedium = oil\nagitation = good\n[temper]\n"
        "temperature = 600 C\n";
    qw::Treated t = qw::treat(qw::read_job(spindle + "[nitride]\ntemperature = 525 C\ntime = 24 "
                                                     "h\nkn = 2\n[require]\ncase = 0.3-0.6 mm\n"));
    REQUIRE(t.nitrided.has_value());
    CHECK(t.surface() == t.nitrided->surface_hv);
    CHECK(t.findings.empty());
    // nitriding hotter than the temper softens the core
    qw::Treated hot =
        qw::treat(qw::read_job(spindle + "[nitride]\ntemperature = 590 C\ntime = 24 h\nkn = 2\n"));
    CHECK(has(hot.findings, "it will soften the core"));
    // a rich potential for long makes a thick white layer
    qw::Treated thick =
        qw::treat(qw::read_job(spindle + "[nitride]\ntemperature = 525 C\ntime = 80 h\nkn = 20\n"));
    CHECK(has(thick.findings, "over 25 um it may spall"));
}

TEST_CASE("a slow transfer lets the skin fall under Ar3") {
    std::string base =
        "[steel]\ngrade = 1045\n[part]\nsize = 8 mm\n[austenitize]\ntemperature = "
        "800 C\n[quench]\nmedium = water\n";
    qw::Treated quick =
        qw::treat(qw::read_job(base + "delay = 3 s\n[temper]\ntemperature = 400 C\n"));
    CHECK_FALSE(has(quick.findings, "ferrite forms in the skin"));
    CHECK(quick.entering < 800);
    qw::Treated slow =
        qw::treat(qw::read_job(base + "delay = 60 s\n[temper]\ntemperature = 400 C\n"));
    CHECK(has(slow.findings, "ferrite forms in the skin"));
    CHECK(slow.entering < quick.entering);
    CHECK_THROWS_AS(qw::read_job(base + "delay = 2 h\n"), qw::InputError);
}

TEST_CASE("a part out of its range is told how to put it right") {
    std::string base =
        "[steel]\ngrade = 4140\n[part]\nsize = 30 mm\n[austenitize]\ntemperature = "
        "845 C\n[quench]\nmedium = oil\nagitation = good\n[temper]\ntemperature = "
        "450 C\n";
    // too hard for 28 to 32 HRC after a temper at 450 C: temper again hotter
    qw::Treated hard = qw::treat(qw::read_job(base + "[require]\nsurface = 28-32 HRC\n"));
    CHECK_THAT(hard.suggestion, StartsWith("temper it again for 2.0 h at "));
    CHECK_THAT(hard.suggestion, ContainsSubstring("to bring the surface to 30.0 HRC"));
    // the temper it names does bring it there
    std::string at = hard.suggestion.substr(std::string("temper it again for 2.0 h at ").size());
    double c = std::stod(at);
    std::string again = base + "[temper]\ntemperature = " + std::to_string(static_cast<int>(c)) +
                        " C\n[require]\nsurface = 28-32 HRC\n";
    CHECK(qw::treat(qw::read_job(again)).suggestion.empty());
    // too soft for 50 HRC: no temper helps
    qw::Treated soft = qw::treat(qw::read_job(base + "[require]\nsurface = 50-55 HRC\n"));
    CHECK(soft.suggestion == "harden it again: no temper makes a part harder");
    // in range: nothing to say
    CHECK(qw::treat(qw::read_job(base + "[require]\nsurface = 35-50 HRC\n")).suggestion.empty());
}

TEST_CASE("a job asks a grain and a retained austenite") {
    std::string bearing =
        "[steel]\ngrade = 52100\n[part]\nsize = 15 mm\n[austenitize]\n"
        "temperature = 845 C\n[quench]\nmedium = oil\nagitation = good\n"
        "[temper]\ntemperature = 175 C\n[temper]\ntemperature = 175 C\n";
    qw::Treated loose = qw::treat(qw::read_job(bearing + "[require]\nretained = 50%\ngrain = 6\n"));
    CHECK_FALSE(has(loose.findings, "austenite is retained"));
    CHECK_FALSE(has(loose.findings, "coarser than"));
    qw::Treated tight = qw::treat(qw::read_job(bearing + "[require]\nretained = 2\ngrain = 10\n"));
    CHECK(has(tight.findings, "austenite is retained, more than the 2% asked"));
    CHECK(has(tight.findings, "coarser than the 10.0 asked"));
    CHECK_THROWS_AS(qw::read_job(bearing + "[require]\nretained = most\n"), qw::InputError);
    CHECK_THROWS_AS(qw::read_job(bearing + "[require]\ngrain = 20\n"), qw::InputError);
}

TEST_CASE("the spread from the leanest heat to the richest") {
    std::string base =
        "[steel]\ngrade = 4140\n[part]\nsize = 40 mm\n[austenitize]\ntemperature = "
        "845 C\n[quench]\nmedium = oil\nagitation = good\n[temper]\ntemperature = "
        "550 C\n";
    qw::Spread sp = qw::spread(qw::read_job(base));
    qw::Treated given = qw::treat(qw::read_job(base));
    CHECK(sp.lean_centre < given.centre());
    CHECK(sp.rich_centre > given.centre());
    CHECK(sp.lean_surface <= sp.rich_surface);
    CHECK_THROWS_AS(qw::spread(qw::read_job("[steel]\nanalysis = 0.4C 0.8Mn\n[part]\nsize = 40 mm\n"
                                            "[austenitize]\ntemperature = 845 C\n[quench]\n"
                                            "medium = oil\n")),
                    qw::InputError);
}

TEST_CASE("an austempered job finishes as bainite") {
    std::string clip =
        "[steel]\ngrade = 5160\n[part]\nshape = plate\nsize = 6 mm\n[austenitize]\n"
        "temperature = 820 C\n[quench]\nmedium = salt\nagitation = good\nbath = "
        "347 C\n";
    qw::Treated t =
        qw::treat(qw::read_job(clip + "[austemper]\ntemperature = 347 C\ntime = 2 h\n"));
    CHECK(t.findings.empty());
    CHECK(t.surface() == t.centre());
    auto hrc = qw::hardness::from_vickers(t.surface(), qw::hardness::Scale::hrc);
    REQUIRE(hrc.has_value());
    CHECK(*hrc > 50);
    CHECK(*hrc < 58);
    // too short a hold leaves martensite to come
    qw::Treated brief =
        qw::treat(qw::read_job(clip + "[austemper]\ntemperature = 347 C\ntime = 10 min\n"));
    CHECK(has(brief.findings, "too short for the bainite to finish"));
    // under Ms it is a martemper gone wrong
    qw::Treated under =
        qw::treat(qw::read_job(clip + "[austemper]\ntemperature = 200 C\ntime = 2 h\n"));
    CHECK(has(under.findings, "is under Ms"));
    CHECK_THROWS_AS(qw::read_job(clip + "[austemper]\ntemperature = 347 C\ntime = 2 h\n[temper]\n"
                                        "temperature = 400 C\n"),
                    qw::InputError);
}

TEST_CASE("a long carburize oxidizes the grain boundaries") {
    std::string gear =
        "[steel]\ngrade = 8620\n[part]\nshape = plate\nsize = 10 mm\n[carburize]\n"
        "temperature = 925 C\ntime = 20 h\npotential = 1.0\n[austenitize]\n"
        "temperature = 845 C\n[quench]\nmedium = fast oil\n[temper]\n"
        "temperature = 165 C\n";
    qw::Treated t = qw::treat(qw::read_job(gear));
    CHECK(t.oxidation > qw::carburize::oxidation_limit);
    CHECK(has(t.findings, "oxidizes the grain boundaries"));
}

TEST_CASE("carbonitriding hardens a shallow case with nitrogen") {
    std::string base =
        "[steel]\ngrade = 1018\n[part]\nshape = plate\nsize = 6 mm\n[carburize]\n"
        "temperature = 850 C\ntime = 3 h\npotential = 0.85\n";
    std::string rest =
        "[austenitize]\ntemperature = 850 C\n[quench]\nmedium = oil\nagitation = "
        "good\n[temper]\ntemperature = 175 C\n";
    qw::Treated carb = qw::treat(qw::read_job(base + rest));
    qw::Treated cn = qw::treat(qw::read_job(base + "ammonia = 5%\n" + rest));
    REQUIRE(cn.nitrogen.has_value());
    CHECK_FALSE(carb.nitrogen.has_value());
    CHECK(cn.nitrogen->surface() > 0.2);
    CHECK(cn.nitrogen->surface() < 0.4);
    // the nitrogen keeps more austenite at the surface
    CHECK(cn.case_quenched->retained.front() > carb.case_quenched->retained.front());
    // too much ammonia makes a porous case
    qw::Treated rich = qw::treat(qw::read_job(base + "ammonia = 12\n" + rest));
    CHECK(has(rich.findings, "turns porous"));
    CHECK_THROWS_AS(qw::read_job(base + "ammonia = 30%\n" + rest), qw::InputError);
}

TEST_CASE("an induction hardened skin over a tempered core") {
    std::string axle =
        "[steel]\ngrade = 1050\n[part]\nsize = 40 mm\n[austenitize]\ntemperature = "
        "830 C\n[quench]\nmedium = polymer\nagitation = good\n[temper]\n"
        "temperature = 550 C\n";
    qw::Treated t = qw::treat(qw::read_job(axle + "[induction]\nfrequency = 30 kHz\ndepth = 2 mm\n"
                                                  "[require]\ncase = 1.8-2.8 mm\n"));
    REQUIRE(t.heated.has_value());
    CHECK(t.surface() == t.skin.front().hv);
    CHECK(t.surface() > t.centre() + 200);
    CHECK(t.findings.empty());
    qw::Treated hot = qw::treat(qw::read_job(axle + "[induction]\nfrequency = 30 kHz\npower = 6\n"
                                                    "depth = 4 mm\n"));
    CHECK(has(hot.findings, "overheats the surface"));
    CHECK_THROWS_AS(qw::read_job(axle + "[induction]\nfrequency = fast\ndepth = 2 mm\n"),
                    qw::InputError);
}

TEST_CASE("a job worked by the kinetics") {
    std::string base = "[steel]\ngrade = 4340\n[part]\nsize = 50 mm\n";
    std::string rest =
        "[austenitize]\ntemperature = 830 C\n[quench]\nmedium = oil\nagitation = "
        "good\n[temper]\ntemperature = 540 C\n";
    qw::Treated lamont = qw::treat(qw::read_job(base + rest));
    qw::Treated kinetic = qw::treat(qw::read_job(base + "method = kinetics\n" + rest));
    CHECK(std::isnan(lamont.quenched.points.front().martensite));
    CHECK(kinetic.quenched.points.front().martensite > 0.5);
    CHECK(kinetic.quenched.points.front().hrc != lamont.quenched.points.front().hrc);
    CHECK_THROWS_AS(qw::read_job(base + "method = guess\n" + rest), qw::InputError);
    // the method is named in the report
    qw::Job job = qw::read_job(base + "method = kinetics\n" + rest);
    CHECK(job.kinetics);
    CHECK(qw::report(job, kinetic).find("from the transformation kinetics") != std::string::npos);
    CHECK_FALSE(qw::read_job(base + "method = lamont\n" + rest).kinetics);
}
