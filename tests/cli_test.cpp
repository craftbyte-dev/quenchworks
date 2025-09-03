#include "quenchworks/cli.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <sstream>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "commands.hpp"
#include "quenchworks/version.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::StartsWith;

namespace {

struct Ran {
    int code;
    std::string out;
    std::string err;
};

Ran run(std::vector<std::string> words, const std::string& input = "") {
    std::istringstream in(input);
    std::ostringstream out;
    std::ostringstream err;
    int code = qw::cli::run(words, in, out, err);
    return {code, out.str(), err.str()};
}

}  // namespace

TEST_CASE("no words shows the overview and is a usage error") {
    Ran r = run({});
    CHECK(r.code == qw::cli::usage);
    CHECK_THAT(r.err, StartsWith("usage: quenchworks COMMAND"));
    for (const std::string& name : qw::cli::all_commands()) {
        CHECK_THAT(r.err, ContainsSubstring("  " + name + " "));
    }
    CHECK(run({"help"}).code == qw::cli::ok);
}

TEST_CASE("the overview lists every command once, in its group") {
    std::vector<std::string> listed = qw::cli::listed_commands();
    std::vector<std::string> all = qw::cli::all_commands();
    std::sort(listed.begin(), listed.end());
    std::sort(all.begin(), all.end());
    CHECK(listed == all);
    CHECK(std::adjacent_find(listed.begin(), listed.end()) == listed.end());
    Ran r = run({"help"});
    CHECK_THAT(r.out, ContainsSubstring("\nthe steel:\n  grades "));
    CHECK_THAT(r.out, ContainsSubstring("\nsurfaces:\n  carburize "));
    CHECK_THAT(r.out, ContainsSubstring("\njobs:\n  plan "));
}

TEST_CASE("the version and each command's help") {
    CHECK(run({"--version"}).out == std::string("quenchworks ") + qw::version + "\n");
    for (const std::string& name : qw::cli::all_commands()) {
        INFO(name);
        Ran a = run({"help", name});
        Ran b = run({name, "--help"});
        CHECK(a.code == qw::cli::ok);
        CHECK(a.out == b.out);
        CHECK_THAT(a.out, StartsWith("usage: quenchworks " + name));
    }
    CHECK(run({"help", "bake"}).code == qw::cli::usage);
}

TEST_CASE("a mistyped command is answered with the one meant") {
    Ran r = run({"critcal", "4140"});
    CHECK(r.code == qw::cli::usage);
    CHECK_THAT(r.err, StartsWith("quenchworks: no command critcal; did you mean critical?"));
}

TEST_CASE("grades lists the library and one use of it") {
    Ran all = run({"grades"});
    CHECK(all.code == qw::cli::ok);
    CHECK_THAT(all.out, ContainsSubstring("4340"));
    CHECK_THAT(all.out, ContainsSubstring("D2"));
    Ran tool = run({"grades", "--use", "tool"});
    CHECK_THAT(tool.out, ContainsSubstring("H13"));
    CHECK_FALSE(tool.out.find("4140") != std::string::npos);
    Ran carb = run({"grades", "--use", "carb"});
    CHECK_THAT(carb.out, ContainsSubstring("8620"));
    Ran none = run({"grades", "--use", "cast"});
    CHECK(none.code == qw::cli::usage);
    CHECK_THAT(none.err, ContainsSubstring("no grades for the use cast"));
}

TEST_CASE("one grade in full") {
    Ran r = run({"grade", "4140"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("4140: chromium molybdenum steel"));
    CHECK_THAT(r.out, ContainsSubstring("Cr          0.80    1.10        0.95"));
    CHECK_THAT(r.out, ContainsSubstring("Ac3, the last ferrite goes"));
    CHECK_THAT(r.out, ContainsSubstring("ideal critical diameter"));
    Ran bearing = run({"grade", "52100"});
    CHECK_THAT(bearing.out, ContainsSubstring("Acm, the last cementite dissolves"));
    Ran missing = run({"grade", "4104"});
    CHECK(missing.code == qw::cli::failed);
    CHECK_THAT(missing.err, ContainsSubstring("no grade called 4104"));
    CHECK(run({"grade"}).code == qw::cli::usage);
}

TEST_CASE("critical temperatures of a grade or an analysis, in either units") {
    Ran r = run({"critical", "--analysis", "0.45C 0.75Mn"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("the analysis given: 0.45C 0.75Mn"));
    CHECK_THAT(r.out, ContainsSubstring("harden from 780 C to 810 C"));
    Ran us = run({"critical", "--analysis", "0.45C 0.75Mn", "--us"});
    CHECK_THAT(us.out, ContainsSubstring("harden from 1436 F to 1490 F"));
    CHECK(run({"critical", "--us", "--si", "1045"}).code == qw::cli::usage);
    Ran d2 = run({"critical", "D2"});
    CHECK_THAT(d2.out, ContainsSubstring("expect austenite to be left"));
    Ran neither = run({"critical"});
    CHECK(neither.code == qw::cli::usage);
    CHECK_THAT(neither.err, ContainsSubstring("name a grade or give --analysis"));
    CHECK(run({"critical", "4140", "--grain", "15"}).code == qw::cli::usage);
    CHECK(run({"critical", "--analysis", "0.4C 0.4C"}).code == qw::cli::failed);
}

TEST_CASE("hardenability shows each factor") {
    Ran r = run({"hardenability", "4140"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring("Mn 0.88%"));
    CHECK_THAT(r.out, ContainsSubstring("ideal critical diameter 122."));
    Ran boron = run({"hardenability", "10B21"});
    CHECK_THAT(boron.out, ContainsSubstring("boron"));
    Ran coarse = run({"hardenability", "1045", "--grain", "5"});
    CHECK_THAT(coarse.out, ContainsSubstring("grain size"));
    Ran d2 = run({"hardenability", "D2"});
    CHECK_THAT(d2.out, ContainsSubstring("note: Cr over 1.75%"));
    // a heat's own certificate for a grade
    Ran heat = run({"hardenability", "4140", "--analysis", "0.41C 0.90Mn 1.0Cr 0.22Mo"});
    CHECK_THAT(heat.out, StartsWith("4140: 0.41C 0.90Mn 1.00Cr 0.22Mo"));
}

TEST_CASE("a hardness reading on every scale") {
    Ran r = run({"hardness", "50", "HRC"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("50.0 HRC is\n"));
    CHECK_THAT(r.out, ContainsSubstring("HV     513"));
    CHECK_THAT(r.out, ContainsSubstring("HB     481"));
    CHECK_THAT(r.out, ContainsSubstring("HRB    off scale"));
    CHECK_THAT(r.out, ContainsSubstring("tensile strength about 1693 MPa"));
    Ran soft = run({"hardness", "88HRB"});
    CHECK_THAT(soft.out, ContainsSubstring("HRC    off scale"));
    CHECK(soft.out.find("tensile") == std::string::npos);
    Ran bad = run({"hardness", "75", "HRC"});
    CHECK(bad.code == qw::cli::failed);
    CHECK_THAT(bad.err, ContainsSubstring("off the scale"));
    CHECK(run({"hardness"}).code == qw::cli::usage);
}

TEST_CASE("the Jominy curve of a grade") {
    Ran r = run({"jominy", "4140", "--to", "10mm"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("4140: "));
    CHECK_THAT(r.out, ContainsSubstring(" 1.5        0.9  56.3"));
    CHECK_THAT(r.out, ContainsSubstring("half martensite 42."));
    CHECK_THAT(r.out, ContainsSubstring("reached at "));
    Ran held = run({"jominy", "4340", "--hardness", "45"});
    CHECK_THAT(held.out, ContainsSubstring("45.0 HRC is held to "));
    Ran soft = run({"jominy", "1018", "--hardness", "60"});
    CHECK(soft.code == qw::cli::findings);
    CHECK_THAT(soft.out, ContainsSubstring("not even the quenched end reaches 60.0 HRC"));
    Ran low = run({"jominy", "4340", "--hardness", "10"});
    CHECK_THAT(low.out, ContainsSubstring("the whole bar holds 10.0 HRC"));
    Ran us = run({"jominy", "1045", "--us"});
    CHECK_THAT(us.out, ContainsSubstring(" in  J 1/16 in  HRC"));
    CHECK_THAT(us.out, ContainsSubstring("<20"));
    CHECK(run({"jominy", "4140", "--to", "200mm"}).code == qw::cli::usage);
    CHECK(run({"jominy", "4140", "--step", "0.1mm"}).code == qw::cli::usage);
}

TEST_CASE("a grade's band and a heat in it") {
    Ran r = run({"band", "4140", "--to", "20mm"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("4140 hardenability band, grain 8 to 5"));
    CHECK_THAT(r.out, ContainsSubstring("least HRC  most HRC"));
    Ran heat = run({"band", "4140", "--analysis", "0.41C 0.90Mn 0.25Si 1.0Cr 0.2Mo"});
    CHECK(heat.code == qw::cli::ok);
    CHECK_THAT(heat.out, ContainsSubstring("heat HRC"));
    CHECK_THAT(heat.out, ContainsSubstring("the heat is within 4140; it sits "));
    Ran off = run({"band", "4140", "--analysis", "0.44C 0.90Mn 0.25Si 1.15Cr 0.2Mo"});
    CHECK(off.code == qw::cli::findings);
    CHECK_THAT(off.out, ContainsSubstring("Cr 1.15% is over the 1.10% the grade allows"));
    CHECK(run({"band"}).code == qw::cli::usage);
    CHECK(run({"band", "4140", "--step", "30mm", "--to", "20mm"}).code == qw::cli::usage);
}

TEST_CASE("the quenchants, and at one agitation") {
    Ran r = run({"quenchants"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring("water      0.95  1.05      1.25  1.45    1.80     4.00"));
    Ran mod = run({"quenchants", "--agitation", "moderate"});
    CHECK_THAT(mod.out, StartsWith("Grossmann's severity with moderate agitation"));
    CHECK_THAT(mod.out, ContainsSubstring("oil"));
    CHECK_THAT(mod.out, ContainsSubstring("728"));
    CHECK(run({"quenchants", "--agitation", "shaken"}).code == qw::cli::failed);
}

TEST_CASE("how a bar cools in its quench") {
    Ran r = run({"cool", "--size", "25mm", "--quench", "water", "--agitation", "none"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("a 25.0 mm round bar from 850 C in water, none, at 25 C"));
    CHECK_THAT(r.out, ContainsSubstring("centre"));
    CHECK_THAT(r.out, ContainsSubstring("t8/5"));
    Ran plate = run({"cool", "--size", "1in", "--shape", "plate", "--h", "1500", "--us"});
    CHECK_THAT(plate.out, StartsWith("a 1.000 in plate from 1562 F in h 264.2 Btu/hft2F"));
    Ran hot = run({"cool", "--size", "40mm", "--quench", "oil", "--bath", "180C"});
    CHECK_THAT(hot.out, ContainsSubstring("oil, moderate, at 180 C"));
    CHECK(run({"cool"}).code == qw::cli::usage);
    CHECK(run({"cool", "--size", "25mm", "--shape", "cube"}).code == qw::cli::usage);
    CHECK(run({"cool", "--size", "25mm", "--h", "900", "--quench", "oil"}).code == qw::cli::usage);
    CHECK(run({"cool", "--size", "25mm", "--bath", "820C"}).code == qw::cli::usage);
    CHECK(run({"cool", "--size", "25mm", "--quench", "lava"}).code == qw::cli::failed);
}

TEST_CASE("the hardness through a quenched bar") {
    Ran r = run({"bar", "4140", "--size", "50mm", "--quench", "oil"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("4140, a 50.0 mm round bar quenched from 850 C in oil, moderate"));
    CHECK_THAT(r.out, ContainsSubstring("depth mm  Jominy mm"));
    Ran nickel = run({"bar", "4340", "--size", "50mm", "--quench", "oil"});
    CHECK_THAT(nickel.out, ContainsSubstring("half martensite, 42.7 HRC, reaches"));
    Ran deep = run({"bar", "4340", "--size", "25mm", "--quench", "oil", "--core", "45"});
    CHECK(deep.code == qw::cli::ok);
    CHECK_THAT(deep.out, ContainsSubstring("reaches the centre"));
    Ran short_core = run(
        {"bar", "1045", "--size", "60mm", "--quench", "water", "--core", "40", "--surface", "65"});
    CHECK(short_core.code == qw::cli::findings);
    CHECK_THAT(short_core.out, ContainsSubstring("the centre comes to "));
    CHECK_THAT(short_core.out, ContainsSubstring("short of 65.0"));
    Ran lean = run({"bar", "1018", "--size", "100mm", "--quench", "oil"});
    CHECK_THAT(lean.out, ContainsSubstring("not even the surface reaches half martensite"));
    Ran kin = run({"bar", "4340", "--size", "50mm", "--quench", "oil", "--method", "kinetics"});
    CHECK(kin.code == qw::cli::ok);
    CHECK_THAT(kin.out, ContainsSubstring("martensite %"));
    CHECK(run({"bar", "4340", "--size", "50mm", "--method", "guess"}).code == qw::cli::usage);
    CHECK(run({"bar", "4140"}).code == qw::cli::usage);
}

TEST_CASE("the austenite a quench leaves") {
    Ran r = run({"retained", "4140"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("4140 austenitized at 795 C"));
    CHECK_THAT(r.out, ContainsSubstring("carbon in the austenite 0.41% of 0.41%"));
    CHECK_THAT(r.out, ContainsSubstring("% austenite retained"));
    Ran bearing = run({"retained", "52100", "--austenitize", "860C", "--cold", "-80C"});
    CHECK_THAT(bearing.out, ContainsSubstring("after -80 C: "));
    Ran d2 = run({"retained", "D2", "--austenitize", "1010C"});
    CHECK(d2.code == qw::cli::findings);
    CHECK_THAT(d2.out, ContainsSubstring("more than 15% austenite is left"));
    CHECK(run({"retained", "4140", "--austenitize", "600C"}).code == qw::cli::failed);
}

TEST_CASE("tempering a grade, and the temper for a hardness") {
    Ran r = run({"temper", "4140", "--at", "550C", "--for", "2h"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("4140 from 56.3 HRC as quenched"));
    CHECK_THAT(r.out, ContainsSubstring("2.0 h at 550 C: parameter 16711"));
    CHECK_THAT(r.out, ContainsSubstring("tempered to "));
    CHECK_THAT(r.out, ContainsSubstring("at 575 C"));
    Ran twice = run({"temper", "4140", "--at", "550C", "--times", "2"});
    CHECK_THAT(twice.out, ContainsSubstring("2 tempers of 2.0 h at 550 C"));
    Ran want = run({"temper", "4140", "--hardness", "32", "--from", "54"});
    CHECK(want.code == qw::cli::ok);
    CHECK_THAT(want.out, ContainsSubstring("temper 2.0 h at "));
    Ran harder = run({"temper", "4140", "--hardness", "58"});
    CHECK(harder.code == qw::cli::findings);
    CHECK_THAT(harder.out, ContainsSubstring("no harder as quenched"));
    Ran tool = run({"temper", "H13", "--at", "560C"});
    CHECK_THAT(tool.out, StartsWith("H13 from 53.0 HRC as quenched"));
    CHECK_THAT(tool.out, ContainsSubstring("read off the tempering curve H13's makers publish"));
    Ran d2 = run({"temper", "D2", "--hardness", "58"});
    CHECK_THAT(d2.out, ContainsSubstring("temper twice for 2.0 h at 510 C for 58.0 HRC"));
    CHECK(run({"temper", "D2", "--hardness", "64"}).code == qw::cli::findings);
    Ran grade_d2 = run({"grade", "D2"});
    CHECK_THAT(grade_d2.out, ContainsSubstring("harden from 980 C to 1025 C and quench in air"));
    Ran brittle = run({"temper", "4340", "--at", "315C"});
    CHECK(brittle.code == qw::cli::findings);
    CHECK_THAT(brittle.out, ContainsSubstring("tempered martensite turns brittle"));
    CHECK(run({"temper", "4140"}).code == qw::cli::usage);
    CHECK(run({"temper", "4140", "--at", "500C", "--hardness", "40"}).code == qw::cli::usage);
    CHECK(run({"temper", "4140", "--at", "500C", "--times", "9"}).code == qw::cli::usage);
}

TEST_CASE("documents for scripts") {
    Ran c = run({"critical", "52100", "--json"});
    CHECK(c.code == qw::cli::ok);
    CHECK_THAT(c.out, StartsWith("{\n  \"generator\": \"quenchworks "));
    CHECK_THAT(c.out, ContainsSubstring("\"kind\": \"critical\""));
    CHECK_THAT(c.out, ContainsSubstring("\"acm_c\": "));
    CHECK_THAT(c.out, ContainsSubstring("\"hypereutectoid\": true"));
    CHECK_THAT(c.out, ContainsSubstring("\"Cr\": 1.45"));
    Ran h = run({"hardenability", "D2", "--json"});
    CHECK_THAT(h.out, ContainsSubstring("\"factors\": {\n    \"Mn\": "));
    CHECK_THAT(h.out, ContainsSubstring("\"Cr over 1.75% is taken at 1.75%\""));
    Ran j = run({"jominy", "4140", "--to", "5mm", "--json"});
    CHECK_THAT(j.out, ContainsSubstring("\"distance_m\": 0.0015,\n      \"hrc\": "));
    Ran b = run({"bar", "4340", "--size", "40mm", "--json", "--core", "60"});
    CHECK(b.code == qw::cli::findings);
    CHECK_THAT(b.out, ContainsSubstring("\"kind\": \"bar\""));
    CHECK_THAT(b.out, ContainsSubstring("\"rate_700_k_s\": "));
}

TEST_CASE("check works a job through") {
    std::string shafts = std::string(QUENCHWORKS_EXAMPLES) + "/pinion-shafts.ini";
    Ran r = run({"check", shafts});
    INFO(r.out << r.err);
    CHECK_THAT(r.out, StartsWith("pinion shafts, order 4471\n4140 0.41C 0.88Mn"));
    CHECK_THAT(r.out, ContainsSubstring("a 45.0 mm round bar"));
    CHECK_THAT(r.out, ContainsSubstring("austenitize 845 C for 2.0 h; quench oil, good, at 60 C; "
                                        "temper 2.0 h at 540 C"));
    CHECK_THAT(r.out, ContainsSubstring("depth mm  quenched HRC  tempered HRC"));
    CHECK_THAT(r.out, ContainsSubstring("grain ASTM 6.8 at the quench; Ms "));
    CHECK_THAT(r.out, ContainsSubstring("% austenite retained"));
    CHECK_THAT(r.out, ContainsSubstring("quench cracking risk low; grows "));
    Ran j = run({"check", shafts, "--json"});
    CHECK_THAT(j.out, ContainsSubstring("\"cracking_risk\": \"low\""));
    CHECK_THAT(j.out, ContainsSubstring("\"grain_astm\": 6.8"));
    CHECK_THAT(j.out, ContainsSubstring("\"kind\": \"check\""));
    CHECK_THAT(j.out, ContainsSubstring("\"final_hv\": "));
    CHECK(j.code == r.code);
    Ran missing = run({"check", "no-such-job.ini"});
    CHECK(missing.code == qw::cli::failed);
    CHECK_THAT(missing.err, ContainsSubstring("cannot read no-such-job.ini"));
    CHECK(run({"check"}).code == qw::cli::usage);
}

TEST_CASE("the carbon and hardness through a carburized case") {
    Ran r = run({"carburize", "8620", "--stage", "925C,4h,1.05", "--stage", "925C,2h,0.8"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("8620 carburized 4.0 h at 925 C at 1.05% C, then 2.0 h at 925 C "
                                 "at 0.80% C"));
    CHECK_THAT(r.out, ContainsSubstring("depth mm   C %"));
    CHECK_THAT(r.out, ContainsSubstring("0.40% C at "));
    Ran hard = run({"carburize", "8620", "--at", "925C", "--for", "6h", "--potential", "0.9",
                    "--size", "40mm", "--quench", "oil", "--agitation", "good"});
    CHECK(hard.code == qw::cli::ok);
    CHECK_THAT(hard.out, ContainsSubstring("austenite %"));
    CHECK_THAT(hard.out, ContainsSubstring("effective case depth to 550 HV "));
    CHECK_THAT(hard.out, ContainsSubstring("the gas oxidizes the grain boundaries "));
    Ran vac =
        run({"carburize", "9310", "--stage", "950C,1h,1.2", "--stage", "950C,3h,0", "--held"});
    CHECK_THAT(vac.out, ContainsSubstring("3.0 h at 950 C with no gas"));
    CHECK(run({"carburize", "8620"}).code == qw::cli::usage);
    CHECK(run({"carburize", "8620", "--at", "925C"}).code == qw::cli::usage);
    CHECK(run({"carburize", "8620", "--stage", "925C,4h"}).code == qw::cli::usage);
    CHECK(run({"carburize", "8620", "--stage", "925C,4h,lots"}).code == qw::cli::usage);
    CHECK(run({"carburize", "8620", "--stage", "925C,4h,1.0", "--at", "925C"}).code ==
          qw::cli::usage);
    CHECK(run({"carburize", "8620", "--stage", "925C,4h,1.8"}).code == qw::cli::failed);
}

TEST_CASE("Harris's rule from the command line") {
    Ran r = run({"harris", "--for", "4h", "--at", "927C"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("4.0 h at 927 C gives a total case of 1.3 mm"));
    CHECK_THAT(r.out, ContainsSubstring("the same case takes"));
    Ran depth = run({"harris", "--case", "1.5mm"});
    CHECK_THAT(depth.out, StartsWith("a total case of 1.5 mm takes "));
    CHECK(run({"harris"}).code == qw::cli::usage);
    CHECK(run({"harris", "--for", "4h", "--case", "1mm"}).code == qw::cli::usage);
    CHECK(run({"harris", "--for", "4h", "--at", "800C"}).code == qw::cli::usage);
}

TEST_CASE("a boost and diffuse cycle from the command line") {
    Ran r = run({"cycle", "8620", "--case", "1mm"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("8620 to 0.80% C at the surface and 0.40% C at 1.0 mm, at 925 C"));
    CHECK_THAT(r.out, ContainsSubstring("boost"));
    CHECK_THAT(r.out, ContainsSubstring("diffuse"));
    CHECK_THAT(r.out, ContainsSubstring("it ends at 0.8"));
    CHECK(run({"cycle", "8620"}).code == qw::cli::usage);
    CHECK(run({"cycle", "8620", "--case", "9mm"}).code == qw::cli::usage);
    CHECK(run({"cycle", "8620", "--case", "1mm", "--boost", "0.7"}).code == qw::cli::failed);
}

TEST_CASE("an atmosphere's carbon potential") {
    Ran r = run({"potential", "--dew-point", "0C"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("carbon activity 0."));
    CHECK_THAT(r.out, ContainsSubstring("at 925 C: a potential of 0.8"));
    Ran alloy = run({"potential", "8620", "--probe", "1140"});
    CHECK_THAT(alloy.out, ContainsSubstring("8620 takes "));
    Ran co2 = run({"potential", "--co2", "0.2", "--at", "930C"});
    CHECK(co2.code == qw::cli::ok);
    Ran soot = run({"potential", "--dew-point", "-20C"});
    CHECK(soot.code == qw::cli::findings);
    CHECK_THAT(soot.out, ContainsSubstring("past saturation"));
    Ran dew = run({"potential", "--carbon", "0.9"});
    CHECK_THAT(dew.out, StartsWith("a potential of 0.90% C at 925 C wants a dew point of "));
    CHECK(run({"potential"}).code == qw::cli::usage);
    CHECK(run({"potential", "--dew-point", "0C", "--probe", "1100"}).code == qw::cli::usage);
    CHECK(run({"potential", "--carbon", "1.6"}).code == qw::cli::failed);
}

TEST_CASE("the TTT and CCT tables") {
    Ran ttt = run({"ttt", "4140"});
    CHECK(ttt.code == qw::cli::ok);
    CHECK_THAT(ttt.out, StartsWith("4140, ASTM grain 7.0: Ae3 "));
    CHECK_THAT(ttt.out, ContainsSubstring("pearlite starts"));
    CHECK_THAT(ttt.out, ContainsSubstring("starts at 1% and ends at 99%"));
    Ran cct = run({"cct", "1045"});
    CHECK(cct.code == qw::cli::ok);
    CHECK_THAT(cct.out, ContainsSubstring("martensite %"));
    CHECK_THAT(cct.out, ContainsSubstring("Maynier, Jungmann and Dollet"));
    CHECK(run({"ttt", "4140", "--step", "1"}).code == qw::cli::usage);
    CHECK(run({"cct"}).code == qw::cli::usage);
}

TEST_CASE("how the austenite grain grows") {
    Ran r = run({"grain", "4140", "--at", "870C", "--for", "2h"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("4140 from ASTM 7.0, 28 um, held 2.0 h at 870 C: ASTM 6.5"));
    CHECK_THAT(r.out, ContainsSubstring("not fine grained"));
    Ran fine = run({"grain", "4140", "--at", "980C", "--for", "8h", "--fine"});
    CHECK_THAT(fine.out, ContainsSubstring("fine grained, pinned up to 1000 C"));
    Ran coarse = run({"grain", "4140", "--at", "1100C", "--for", "4h"});
    CHECK(coarse.code == qw::cli::findings);
    CHECK_THAT(coarse.out, ContainsSubstring("coarsens past ASTM 5"));
    Ran doc = run({"grain", "4140", "--at", "1100C", "--for", "4h", "--json"});
    CHECK(doc.code == qw::cli::findings);
    CHECK_THAT(doc.out, ContainsSubstring("\"kind\": \"grain\""));
    CHECK_THAT(doc.out, ContainsSubstring("\"fine_grained\": false"));
    CHECK_THAT(doc.out, ContainsSubstring("\"after\": [\n    {\n      \"hours\": 0.5,"));
    Ran killed = run({"grain", "4140", "--at", "900C", "--for", "1h", "--fine", "--json"});
    CHECK(killed.code == qw::cli::ok);
    CHECK_THAT(killed.out, ContainsSubstring("\"coarsening_c\": 1000.0"));
    CHECK(run({"grain", "4140", "--at", "870C"}).code == qw::cli::usage);
}

TEST_CASE("how deep a furnace draws carbon out") {
    Ran r = run({"decarburize", "1080", "--at", "870C", "--for", "2h"});
    CHECK(r.code == qw::cli::findings);
    CHECK_THAT(r.out, StartsWith("1080 held 2.0 h at 870 C in air"));
    CHECK_THAT(r.out, ContainsSubstring("lost to scale"));
    CHECK_THAT(r.out, ContainsSubstring("a side to grind off"));
    Ran gas = run({"decarburize", "1080", "--at", "870C", "--for", "2h", "--atmosphere", "0.7"});
    CHECK(gas.code == qw::cli::ok);
    CHECK_THAT(gas.out, ContainsSubstring("in 0.70% C gas"));
    CHECK(run({"decarburize", "1080", "--at", "870C"}).code == qw::cli::usage);
    CHECK(
        run({"decarburize", "1080", "--at", "870C", "--for", "1h", "--atmosphere", "argon"}).code ==
        qw::cli::usage);
    CHECK(run({"decarburize", "1080", "--at", "870C", "--for", "1h", "--atmosphere", "0.9"}).code ==
          qw::cli::failed);
}

TEST_CASE("how long a part takes to come up to temperature") {
    Ran r = run({"heatup", "--size", "50mm", "--at", "845C"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("a 50.0 mm round bar into a furnace at 845 C from 20 C"));
    CHECK_THAT(r.out, ContainsSubstring("centre within 10 degrees"));
    CHECK_THAT(r.out, ContainsSubstring("soak once the surface is there  2.0 h"));
    Ran load = run({"heatup", "--size", "50mm", "--at", "845C", "--length", "1m", "--count", "40"});
    CHECK_THAT(load.out, ContainsSubstring("40 parts of 15.4 kg, 616.5 kg in all, take "));
    CHECK(run({"heatup", "--size", "50mm"}).code == qw::cli::usage);
    CHECK(run({"heatup", "--size", "50mm", "--at", "845C", "--shape", "ring"}).code ==
          qw::cli::usage);
    CHECK(run({"heatup", "--size", "50mm", "--at", "845C", "--emissivity", "2"}).code ==
          qw::cli::failed);
}

TEST_CASE("how far a load warms its tank, from the command line") {
    Ran r = run({"tank", "--load", "500kg", "--litres", "6000"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("500.0 kg from 845 C into oil at 60 C\na tank of 6000 litres "
                                 "warms by 22 K, to 82 C"));
    Ran need = run({"tank", "--load", "1t", "--rise", "10K", "--quench", "polymer"});
    CHECK_THAT(need.out, ContainsSubstring("litres a kilogram of load"));
    Ran hot = run({"tank", "--load", "2t", "--litres", "2000"});
    CHECK(hot.code == qw::cli::findings);
    CHECK_THAT(hot.out, ContainsSubstring("a bigger tank, a smaller load or a cooler"));
    CHECK(run({"tank", "--litres", "2000"}).code == qw::cli::usage);
    CHECK(run({"tank", "--load", "1t"}).code == qw::cli::usage);
    CHECK(run({"tank", "--load", "1t", "--litres", "100", "--quench", "air"}).code ==
          qw::cli::failed);
}

TEST_CASE("the case nitriding puts on") {
    Ran r = run({"nitride", "4140", "--for", "24h", "--kn", "3"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("4140 nitrided 24.0 h at 525 C, KN 3.00 (ammonia "));
    CHECK_THAT(r.out, ContainsSubstring("at the surface: gamma prime Fe4N"));
    CHECK_THAT(r.out, ContainsSubstring("diffusion zone 0.4"));
    Ran split = run({"nitride", "135M", "--for", "40h", "--dissociation", "30", "--at", "510C"});
    CHECK_THAT(split.out, ContainsSubstring("KN "));
    CHECK_THAT(split.out, ContainsSubstring("1100"));
    Ran plain = run({"nitride", "1045", "--for", "24h", "--kn", "3"});
    CHECK(plain.code == qw::cli::findings);
    CHECK_THAT(plain.out, ContainsSubstring("too little chromium, aluminium or molybdenum"));
    CHECK(run({"nitride", "4140", "--kn", "3"}).code == qw::cli::usage);
    CHECK(run({"nitride", "4140", "--for", "24h"}).code == qw::cli::usage);
    CHECK(run({"nitride", "4140", "--for", "24h", "--kn", "3", "--at", "700C"}).code ==
          qw::cli::failed);
}

TEST_CASE("induction hardening from the command line") {
    Ran r = run({"induction", "1045", "--case", "2mm"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("1045 hardened 2.0 mm deep at "));
    CHECK_THAT(r.out, ContainsSubstring("a case this deep suits "));
    CHECK_THAT(r.out, ContainsSubstring("heat for "));
    Ran scan =
        run({"induction", "4140", "--case", "3mm", "--frequency", "10kHz", "--coil", "25mm"});
    CHECK_THAT(scan.out, ContainsSubstring("scans at "));
    Ran off = run({"induction", "1045", "--case", "1mm", "--frequency", "3kHz"});
    CHECK(off.code == qw::cli::findings);
    CHECK_THAT(off.out, ContainsSubstring("outside the band"));
    Ran hot = run({"induction", "1045", "--case", "4mm", "--power", "8"});
    CHECK(hot.code == qw::cli::findings);
    CHECK_THAT(hot.out, ContainsSubstring("overheats"));
    CHECK(run({"induction", "1045"}).code == qw::cli::usage);
    CHECK(run({"induction", "1045", "--case", "2mm", "--frequency", "fast"}).code ==
          qw::cli::usage);
    CHECK(run({"induction", "1045", "--case", "2mm", "--power", "50"}).code == qw::cli::usage);
}

TEST_CASE("Jominy curves and bands drawn as SVG") {
    std::string path = "quenchworks-test-jominy.svg";
    Ran r = run({"jominy", "4140", "--svg", path});
    CHECK(r.code == qw::cli::ok);
    std::ifstream in(path);
    std::stringstream text;
    text << in.rdbuf();
    CHECK_THAT(text.str(), StartsWith("<svg "));
    CHECK_THAT(text.str(), ContainsSubstring("Jominy curve of 4140"));
    CHECK_THAT(text.str(), ContainsSubstring("half martensite"));
    in.close();
    Ran band =
        run({"band", "4140", "--analysis", "0.41C 0.90Mn 0.25Si 1.0Cr 0.2Mo", "--svg", path});
    CHECK(band.code == qw::cli::ok);
    std::ifstream again(path);
    std::stringstream drawn;
    drawn << again.rdbuf();
    CHECK_THAT(drawn.str(), ContainsSubstring("4140 hardenability band"));
    CHECK_THAT(drawn.str(), ContainsSubstring(">heat</text>"));
    again.close();
    std::remove(path.c_str());
    CHECK(run({"jominy", "4140", "--svg", "no/such/dir/x.svg"}).code == qw::cli::failed);
}

TEST_CASE("cooling curves and the TTT diagram drawn as SVG") {
    auto drawn = [](const std::vector<std::string>& words, const std::string& path) {
        Ran r = run(words);
        CHECK(r.code == qw::cli::ok);
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        in.close();
        std::remove(path.c_str());
        return text.str();
    };
    std::string curves =
        drawn({"cool", "--size", "50mm", "--quench", "water", "--svg", "quenchworks-test-cool.svg"},
              "quenchworks-test-cool.svg");
    CHECK_THAT(curves, ContainsSubstring(">centre</text>"));
    CHECK_THAT(curves, ContainsSubstring("temperature, C"));
    std::string ttt =
        drawn({"ttt", "4140", "--svg", "quenchworks-test-ttt.svg"}, "quenchworks-test-ttt.svg");
    CHECK_THAT(ttt, ContainsSubstring("isothermal transformation of 4140"));
    CHECK_THAT(ttt, ContainsSubstring(">bainite starts</text>"));
    CHECK_THAT(ttt, ContainsSubstring(">Ms</text>"));
}

TEST_CASE("the cheapest grade for a section") {
    Ran r =
        run({"select", "--size", "50mm", "--core", "35", "--quench", "oil", "--agitation", "good"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("a 50.0 mm round bar in oil, good, at 60 C, the centre at least "
                                 "35.0 HRC as quenched"));
    CHECK_THAT(r.out, ContainsSubstring("is the cheapest whose every heat makes it"));
    Ran none = run({"select", "--size", "150mm", "--core", "60"});
    CHECK(none.code == qw::cli::findings);
    CHECK_THAT(none.out, ContainsSubstring("no grade brings even its leanest heat's centre"));
    Ran carb = run({"select", "--size", "25mm", "--core", "30", "--uses", "carb"});
    CHECK_THAT(carb.out, ContainsSubstring("8620"));
    CHECK(run({"select", "--size", "50mm"}).code == qw::cli::usage);
    CHECK(run({"select", "--size", "50mm", "--core", "30", "--uses", "cast"}).code ==
          qw::cli::usage);
}

TEST_CASE("grades side by side") {
    Ran r = run({"compare", "4140", "4340", "8620"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("                   4140               4340"));
    CHECK_THAT(r.out, ContainsSubstring("ideal diameter mm"));
    CHECK_THAT(r.out, ContainsSubstring("2 h at 550 C HRC"));
    CHECK_THAT(r.out, ContainsSubstring(
                          "use                through hardening  through hardening  carburizing"));
    CHECK(run({"compare", "4140"}).code == qw::cli::usage);
    CHECK(run({"compare", "4140", "AISI 4140"}).code == qw::cli::usage);
    CHECK(run({"compare", "4140", "4104"}).code == qw::cli::failed);
}

TEST_CASE("a job written up from the command line") {
    std::string shafts = std::string(QUENCHWORKS_EXAMPLES) + "/pinion-shafts.ini";
    Ran r = run({"report", shafts});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("# pinion shafts, order 4471"));
    std::string path = "quenchworks-test-report.md";
    Ran saved = run({"report", shafts, "--out", path});
    CHECK(saved.out == "wrote " + path + "\n");
    std::ifstream in(path);
    std::stringstream text;
    text << in.rdbuf();
    in.close();
    std::remove(path.c_str());
    CHECK(text.str() == r.out);
    std::string axle = std::string(QUENCHWORKS_EXAMPLES) + "/trailer-axle.ini";
    CHECK(run({"report", axle}).code == qw::cli::findings);
    CHECK(run({"report"}).code == qw::cli::usage);
}

TEST_CASE("austempering and martempering from the command line") {
    Ran r = run({"austemper", "5160", "--size", "6mm", "--shape", "plate"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("5160, a 6.0 mm plate into an austempering bath at 347 C"));
    CHECK_THAT(r.out, ContainsSubstring("for lower bainite of "));
    Ran mar = run({"austemper", "4340", "--size", "25mm", "--martemper"});
    CHECK_THAT(mar.out, ContainsSubstring("into a martempering bath at "));
    CHECK_THAT(mar.out, ContainsSubstring("cool it in air to martensite"));
    Ran heavy = run({"austemper", "1080", "--size", "60mm"});
    CHECK(heavy.code == qw::cli::findings);
    CHECK_THAT(heavy.out, ContainsSubstring("the section is too heavy for the bath"));
    Ran under = run({"austemper", "5160", "--size", "6mm", "--shape", "plate", "--at", "150C"});
    Ran never = run({"austemper", "52100", "--size", "10mm"});
    CHECK_THAT(never.out, ContainsSubstring("bainite starts after over 100 days"));
    CHECK_THAT(under.out, ContainsSubstring("the bath is under Ms"));
    CHECK(run({"austemper", "1080"}).code == qw::cli::usage);
    CHECK(run({"austemper", "1080", "--size", "4mm", "--shape", "disc"}).code == qw::cli::usage);
}

TEST_CASE("a stress relief from the command line") {
    Ran r = run({"relieve", "4140", "--thickness", "50mm"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("4140, 50.0 mm thick, relieved 2.0 h at 678 C"));
    CHECK_THAT(r.out, ContainsSubstring("no faster than 111 C an hour"));
    CHECK_THAT(r.out, ContainsSubstring("of the residual stress goes"));
    Ran soft =
        run({"relieve", "4140", "--thickness", "50mm", "--at", "620C", "--tempered-at", "600C"});
    CHECK(soft.code == qw::cli::findings);
    CHECK_THAT(soft.out, ContainsSubstring("the part will soften"));
    CHECK_THAT(soft.out, ContainsSubstring("outside the range"));
    Ran brief = run({"relieve", "1018", "--thickness", "75mm", "--for", "1h"});
    CHECK_THAT(brief.out, ContainsSubstring("shorter than the codes ask"));
    CHECK(run({"relieve", "4140"}).code == qw::cli::usage);
}

TEST_CASE("softening cycles from the command line") {
    Ran r = run({"anneal", "4140", "--size", "50mm"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("4140, a 50.0 mm round bar, full"));
    CHECK_THAT(r.out, ContainsSubstring("cool in the furnace at 20 K an hour to 650 C"));
    CHECK_THAT(r.out, ContainsSubstring(" HB"));
    Ran sph = run({"anneal", "52100", "--size", "30mm", "--cycle", "spheroidize"});
    CHECK_THAT(sph.out, ContainsSubstring("spheroidize"));
    Ran air = run({"anneal", "4340", "--size", "20mm", "--cycle", "normalize"});
    CHECK(air.code == qw::cli::findings);
    CHECK_THAT(air.out, ContainsSubstring("air hardens past 300 HV"));
    CHECK(run({"anneal", "4140"}).code == qw::cli::usage);
    CHECK(run({"anneal", "4140", "--size", "50mm", "--cycle", "bake"}).code == qw::cli::failed);
    CHECK(run({"anneal", "4140", "--size", "50mm", "--shape", "ring"}).code == qw::cli::usage);
}

TEST_CASE("a uniformity survey from the command line") {
    std::string file = std::string(QUENCHWORKS_EXAMPLES) + "/furnace-4-survey.csv";
    Ran r = run({"survey", file, "--setpoint", "845C", "--from", "6"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("survey at 845 C, 8 readings from minute 6"));
    CHECK_THAT(r.out, ContainsSubstring("hottest 850.0 C at top centre, coldest 840.0 C at door"));
    CHECK_THAT(r.out, ContainsSubstring("meets AMS 2750 class 2, plus or minus 6 K"));
    Ran tight = run({"survey", file, "--setpoint", "845C", "--from", "6", "--class", "1"});
    CHECK(tight.code == qw::cli::findings);
    CHECK_THAT(tight.out, ContainsSubstring("it does not meet class 1"));
    Ran warm = run({"survey", file, "--setpoint", "845C"});
    CHECK(warm.code == qw::cli::findings);
    CHECK_THAT(warm.out, ContainsSubstring("meets no AMS 2750 class"));
    Ran us = run({"survey", file, "--setpoint", "1553F", "--from", "6", "--us"});
    CHECK(us.code == qw::cli::findings);
    CHECK(run({"survey", file}).code == qw::cli::usage);
    CHECK(run({"survey", file, "--setpoint", "845C", "--class", "9"}).code == qw::cli::usage);
}

TEST_CASE("a system accuracy test from the command line") {
    Ran r = run({"sat", "--control", "845", "--test", "846", "--control-correction", "-0.3",
                 "--test-correction", "0.4"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("control 844.7 C corrected, test 846.4 C corrected: the system "
                                 "reads 1.7 C low"));
    CHECK_THAT(r.out, ContainsSubstring("good for AMS 2750 class 2, plus or minus 1.7 C"));
    Ran tight = run({"sat", "--control", "845", "--test", "847", "--class", "2"});
    CHECK(tight.code == qw::cli::findings);
    CHECK_THAT(tight.out, ContainsSubstring("not good enough for class 2"));
    Ran off = run({"sat", "--control", "845", "--test", "855"});
    CHECK(off.code == qw::cli::findings);
    Ran us = run({"sat", "--control", "1553", "--test", "1555", "--us"});
    CHECK_THAT(us.out, ContainsSubstring("reads 2.0 F low"));
    CHECK(run({"sat", "--control", "845"}).code == qw::cli::usage);
}

TEST_CASE("a microhardness traverse from the command line") {
    std::string file = std::string(QUENCHWORKS_EXAMPLES) + "/ring-gear-traverse.csv";
    Ran r = run({"traverse", file, "--case", "0.8-1.2mm", "--surface", "56-63 HRC"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("15 readings from 0.05 to 3.20 mm"));
    CHECK_THAT(r.out, ContainsSubstring("surface 701 HV, 60.2 HRC; core 387 HV"));
    CHECK_THAT(r.out, ContainsSubstring("effective case to 550 HV 0.99 mm"));
    Ran shallow = run({"traverse", file, "--case", "1.2-1.6mm"});
    CHECK(shallow.code == qw::cli::findings);
    CHECK_THAT(shallow.out,
               ContainsSubstring("the effective case is outside the 1.2 to 1.6 mm asked"));
    Ran j423 = run({"traverse", file, "--threshold", "513"});
    CHECK_THAT(j423.out, ContainsSubstring("effective case to 513 HV 1.1"));
    CHECK(run({"traverse"}).code == qw::cli::usage);
    CHECK(run({"traverse", "no-such.csv"}).code == qw::cli::failed);
}

TEST_CASE("a hardness test piece from the command line") {
    Ran r = run({"testpiece", "60", "HRC", "--thickness", "1mm", "--diameter", "6.4mm"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("60.0 HRC on a piece 1.0 mm thick"));
    CHECK_THAT(r.out, ContainsSubstring("the indenter goes 80 um deep"));
    CHECK_THAT(r.out, ContainsSubstring("add 1.5: 61.5 HRC flat"));
    Ran thin = run({"testpiece", "30 HRC", "--thickness", "1mm"});
    CHECK(thin.code == qw::cli::findings);
    CHECK_THAT(thin.out, ContainsSubstring("it is too thin"));
    Ran hv = run({"testpiece", "600", "HV10", "--thickness", "0.5mm"});
    CHECK_THAT(hv.out, ContainsSubstring("under 10 kgf the diagonal is 176 um"));
    CHECK(run({"testpiece", "60", "HRC"}).code == qw::cli::usage);
    CHECK(run({"testpiece", "300", "HB", "--thickness", "10mm"}).code == qw::cli::failed);
}

TEST_CASE("a carburized case and a nitrided case as JSON") {
    Ran c = run({"carburize", "8620", "--at", "925C", "--for", "6h", "--potential", "0.9", "--size",
                 "30mm", "--quench", "oil", "--json"});
    CHECK(c.code == qw::cli::ok);
    CHECK_THAT(c.out, StartsWith("{\n  \"generator\": \"quenchworks "));
    CHECK_THAT(c.out, ContainsSubstring("\"stages\": [\n    {\n      \"temperature_c\": 925.0"));
    CHECK_THAT(c.out, ContainsSubstring("\"effective_case_m\": "));
    CHECK_THAT(c.out, ContainsSubstring("\"hv\": "));
    Ran n = run({"nitride", "4140", "--for", "24h", "--kn", "3", "--json"});
    CHECK(n.code == qw::cli::ok);
    CHECK_THAT(n.out, ContainsSubstring("\"surface_layer\": \"gamma prime Fe4N\""));
    CHECK(run({"nitride", "1045", "--for", "24h", "--kn", "3", "--json"}).code ==
          qw::cli::findings);
}

TEST_CASE("a temper as JSON") {
    Ran r = run({"temper", "4140", "--at", "550C", "--json"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring("\"kind\": \"temper\""));
    CHECK_THAT(r.out, StartsWith("{\n  \"generator\": \"quenchworks "));
    CHECK_THAT(r.out, ContainsSubstring("\"parameter\": 16710.79"));
    CHECK_THAT(r.out, ContainsSubstring("\"from_makers_curve\": false"));
    CHECK_THAT(r.out, ContainsSubstring("\"cautions\": []"));
    Ran brittle = run({"temper", "4340", "--at", "315C", "--json"});
    CHECK(brittle.code == qw::cli::findings);
    CHECK_THAT(brittle.out, ContainsSubstring("turns brittle"));
    Ran tool = run({"temper", "D2", "--at", "510C", "--times", "2", "--json"});
    CHECK_THAT(tool.out, ContainsSubstring("\"from_makers_curve\": true"));
}

TEST_CASE("the program explains its methods") {
    Ran list = run({"explain"});
    CHECK(list.code == qw::cli::ok);
    CHECK_THAT(list.out, StartsWith("topics:\n  hardenability\n"));
    for (const char* topic :
         {"hardenability", "jominy", "lamont", "quench", "tempering", "kinetics", "carburizing",
          "potential", "nitriding", "grain", "cracking", "toolsteel", "austemper", "relief",
          "induction", "statistics", "purge", "survey"}) {
        INFO(topic);
        Ran r = run({"explain", topic});
        CHECK(r.code == qw::cli::ok);
        CHECK(r.out.size() > 150);
        CHECK(r.out.find("  ") == std::string::npos);
    }
    Ran near = run({"explain", "tempring"});
    CHECK(near.code == qw::cli::usage);
    CHECK_THAT(near.err, ContainsSubstring("did you mean tempering?"));
    CHECK(run({"explain", "LAMONT"}).code == qw::cli::ok);
}

TEST_CASE("jobs that can and cannot share a load") {
    std::string dir = std::string(QUENCHWORKS_EXAMPLES) + "/";
    Ran apart =
        run({"batch", dir + "pinion-shafts.ini", dir + "ring-gear.ini", dir + "blanking-die.ini"});
    CHECK(apart.code == qw::cli::findings);
    CHECK_THAT(apart.out, ContainsSubstring("one furnace holds one setpoint"));
    CHECK_THAT(apart.out, ContainsSubstring("ring gear, 41 teeth is carburized"));
    std::string a = "quenchworks-test-a.ini";
    std::string b = "quenchworks-test-b.ini";
    for (const auto& [path, size] : {std::pair{a, "30 mm"}, std::pair{b, "60 mm"}}) {
        std::ofstream out(path);
        out << "[job]\nname = part " << size << "\n[steel]\ngrade = 4140\n[part]\nsize = " << size
            << "\n[austenitize]\ntemperature = 845 C\n[quench]\nmedium = oil\nagitation = good\n"
               "[temper]\ntemperature = 550 C\n";
    }
    Ran together = run({"batch", a, b});
    CHECK(together.code == qw::cli::ok);
    CHECK_THAT(together.out,
               ContainsSubstring("soak the load 2.4 h, for its heaviest section, 60.0 mm"));
    CHECK_THAT(together.out, ContainsSubstring("the jobs can share a load"));
    std::remove(a.c_str());
    std::remove(b.c_str());
    CHECK(run({"batch", dir + "ring-gear.ini"}).code == qw::cli::usage);
}

TEST_CASE("a quench calibrated from a probe") {
    Ran r = run({"calibrate", "--size", "12.5mm", "--took", "9s"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out,
               StartsWith("a 12.5 mm round probe whose centre took 9.0 s from 700 C to 300 C"));
    CHECK_THAT(r.out, ContainsSubstring("a Grossmann severity of "));
    CHECK_THAT(r.out, ContainsSubstring("nearest in Grossmann's table: "));
    CHECK(run({"calibrate", "--size", "12.5mm"}).code == qw::cli::usage);
    CHECK(run({"calibrate", "--size", "12.5mm", "--took", "1ms"}).code != qw::cli::ok);
}

TEST_CASE("an atmosphere's readings one from another") {
    Ran r = run({"potential", "--dew-point", "0C"});
    CHECK_THAT(r.out, ContainsSubstring("an oxygen probe reads "));
    CHECK(r.out.find("its dew point is") == std::string::npos);
    Ran p = run({"potential", "--probe", "1080", "--carrier", "methanol"});
    CHECK_THAT(p.out, ContainsSubstring("its dew point is "));
    CHECK(run({"potential", "--dew-point", "0C", "--carrier", "argon"}).code == qw::cli::failed);
}

TEST_CASE("the spring steels listed together") {
    Ran r = run({"grades", "--use", "spring"});
    for (const char* name : {"1060", "1080", "1095", "5160", "9260", "6150"}) {
        INFO(name);
        CHECK_THAT(r.out, ContainsSubstring(std::string(name) + "  spring"));
    }
    CHECK(r.out.find("4140") == std::string::npos);
}

TEST_CASE("the library as JSON") {
    Ran r = run({"grades", "--json"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring("\"kind\": \"grades\""));
    CHECK_THAT(r.out, ContainsSubstring("\"name\": \"300M\""));
    CHECK_THAT(r.out, ContainsSubstring("\"least\": {\n        \"C\": 0.15,"));
    Ran tool = run({"grades", "--use", "tool", "--json"});
    CHECK_THAT(tool.out, ContainsSubstring("\"name\": \"D2\""));
    CHECK(tool.out.find("\"name\": \"4140\"") == std::string::npos);
}

TEST_CASE("aging 17-4 PH") {
    Ran r = run({"age", "--condition", "H1025"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("17-4 PH, solution treated at 1040 C, aged 4.0 h at 552 C"));
    CHECK_THAT(r.out, ContainsSubstring("about 35.0 HRC and 1070 MPa"));
    Ran between = run({"age", "--at", "565C"});
    CHECK_THAT(between.out, ContainsSubstring("about 33."));
    Ran over = run({"age", "--at", "700C"});
    CHECK(over.code == qw::cli::findings);
    CHECK(run({"age"}).code == qw::cli::usage);
    CHECK(run({"age", "--condition", "H1000"}).code == qw::cli::usage);
}

TEST_CASE("a furnace's power, the cost of the heat, and the heat up as JSON") {
    Ran r = run({"heatup", "--size", "50mm", "--at", "845C", "--length", "1m", "--count", "40",
                 "--power", "60kW", "--price", "0.15"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring("its power, not the steel, sets the heat up"));
    CHECK_THAT(r.out, ContainsSubstring("at 0.15 a kWh and six tenths reaching the work, "));
    Ran small =
        run({"heatup", "--size", "50mm", "--at", "845C", "--length", "1m", "--power", "200kW"});
    CHECK_THAT(small.out, ContainsSubstring("the steel, not its power, sets the heat up"));
    Ran j = run({"heatup", "--size", "50mm", "--at", "845C", "--length", "1m", "--power", "60kW",
                 "--json"});
    CHECK_THAT(j.out, ContainsSubstring("\"kind\": \"heatup\""));
    CHECK_THAT(j.out, ContainsSubstring("\"power_limited_s\": "));
}

TEST_CASE("a quench tank through a shift of loads") {
    Ran keeps = run({"tank", "--load", "500kg", "--litres", "6000", "--loads-per-hour", "2",
                     "--cooler", "150kW"});
    CHECK(keeps.code == qw::cli::ok);
    CHECK_THAT(keeps.out, ContainsSubstring("2.0 loads an hour bring "));
    CHECK_THAT(keeps.out, ContainsSubstring("keeps up"));
    Ran short_of = run({"tank", "--load", "500kg", "--litres", "6000", "--loads-per-hour", "4",
                        "--cooler", "100kW"});
    CHECK(short_of.code == qw::cli::findings);
    CHECK_THAT(short_of.out, ContainsSubstring("the cooler is short by "));
    CHECK_THAT(short_of.out, ContainsSubstring(" an hour until it is stopped"));
    Ran none = run({"tank", "--load", "500kg", "--rise", "10K", "--loads-per-hour", "1"});
    CHECK(none.code == qw::cli::findings);
    CHECK(run({"tank", "--load", "500kg", "--rise", "10K", "--loads-per-hour", "0"}).code ==
          qw::cli::usage);
}

TEST_CASE("a quench tank as JSON") {
    Ran r = run({"tank", "--load", "500kg", "--litres", "6000", "--json"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring("\"kind\": \"tank\""));
    CHECK_THAT(r.out, ContainsSubstring("\"litres\": 6000.0"));
    Ran shift = run({"tank", "--load", "500kg", "--litres", "6000", "--loads-per-hour", "4",
                     "--cooler", "100kW", "--json"});
    CHECK(shift.code == qw::cli::findings);
    CHECK_THAT(shift.out, ContainsSubstring("\"cooler_w\": 100000.0"));
}

TEST_CASE("a low pressure carburizing cycle from the command line") {
    Ran r = run({"cycle", "8620", "--case", "1mm", "--at", "950C", "--vacuum"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring("boost at saturation"));
    CHECK_THAT(r.out, ContainsSubstring("diffuse in vacuum"));
    CHECK(run({"cycle", "8620", "--case", "1mm", "--vacuum", "--boost", "1.1"}).code ==
          qw::cli::usage);
}

TEST_CASE("a plan from the command line") {
    Ran r = run({"plan", "4140", "--size", "40mm", "--surface", "28-34 HRC", "--core", "25 HRC"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("[job]\nname = a plan for 4140\n"));
    CHECK_THAT(r.out, ContainsSubstring("; the surface comes to "));
    Ran none = run({"plan", "1018", "--size", "100mm", "--surface", "55-60 HRC"});
    CHECK(none.code == qw::cli::findings);
    CHECK(run({"plan", "4140", "--size", "40mm"}).code == qw::cli::usage);
}

TEST_CASE("four more drawings") {
    auto drawn = [](std::vector<std::string> words, const std::string& title) {
        std::string path = "quenchworks-test-drawing.svg";
        words.push_back("--svg");
        words.push_back(path);
        Ran r = run(words);
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        in.close();
        std::remove(path.c_str());
        CHECK_THAT(text.str(), StartsWith("<svg "));
        CHECK_THAT(text.str(), ContainsSubstring(title));
        return r.code;
    };
    std::string traverse = std::string(QUENCHWORKS_EXAMPLES) + "/ring-gear-traverse.csv";
    CHECK(drawn({"cct", "4140"}, "4140 cooled at steady rates") == qw::cli::ok);
    CHECK(drawn({"bar", "4340", "--size", "50mm"}, "half martensite") == qw::cli::ok);
    CHECK(drawn({"carburize", "8620", "--at", "925C", "--for", "6h", "--potential", "0.9", "--size",
                 "30mm", "--quench", "oil"},
                "550 HV") == qw::cli::ok);
    CHECK(drawn({"traverse", traverse}, "microhardness traverse") == qw::cli::ok);
}

TEST_CASE("a polymer's concentration on the command line") {
    Ran r = run({"cool", "--size", "25mm", "--quench", "polymer", "--concentration", "25"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring("in polymer at 25%, moderate, at 35 C"));
    CHECK(run({"cool", "--size", "25mm", "--quench", "oil", "--concentration", "25"}).code ==
          qw::cli::usage);
    CHECK(run({"cool", "--size", "25mm", "--quench", "polymer", "--concentration", "50"}).code ==
          qw::cli::failed);
}

TEST_CASE("an induction hardened skin's hardness") {
    Ran r = run({"induction", "1045", "--case", "2mm", "--core", "22"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring("depth mm   HV"));
    Ran j = run({"induction", "1045", "--case", "2mm", "--json"});
    CHECK_THAT(j.out, ContainsSubstring("\"kind\": \"induction\""));
    CHECK_THAT(j.out, ContainsSubstring("\"hardness\": [\n    {\n      \"depth_m\": 0.0,"));
}

TEST_CASE("purging a furnace from the command line") {
    Ran r = run({"purge", "--volume", "2m3", "--flow", "20m3/h"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("a 2.00 m3 chamber purged at 20.0 m3/h from 21.0% to 1.0%"));
    CHECK_THAT(r.out, ContainsSubstring("3.0 volume changes"));
    CHECK_THAT(r.out, ContainsSubstring("wants 10.0 m3/h"));
    Ran cold = run({"purge", "--volume", "2m3", "--flow", "20m3/h", "--at", "650C"});
    CHECK(cold.code == qw::cli::findings);
    CHECK_THAT(cold.out, ContainsSubstring("too cool to let in endothermic gas"));
    CHECK(run({"purge", "--volume", "2m3"}).code == qw::cli::usage);
    CHECK(run({"purge", "--volume", "big", "--flow", "20m3/h"}).code == qw::cli::usage);
}

TEST_CASE("hardness readings summed up") {
    std::string file = std::string(QUENCHWORKS_EXAMPLES) + "/shaft-hardness-checks.csv";
    Ran r = run({"stats", file, "--column", "hrc", "--range", "28-36 HRC"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("20 readings of HRC: mean 31.55, standard deviation 0.6"));
    CHECK_THAT(r.out, ContainsSubstring("against 28 to 36 HRC: Cp "));
    CHECK_THAT(r.out, ContainsSubstring("; 0 outside"));
    Ran tight = run({"stats", file, "--column", "hrc", "--range", "31-33 HRC"});
    CHECK(tight.code == qw::cli::findings);
    CHECK_THAT(tight.out, ContainsSubstring("not capable of the range"));
    CHECK(run({"stats", file}).code == qw::cli::failed);
    CHECK(run({"stats", file, "--column", "hrc", "--range", "300-350 HB"}).code == qw::cli::usage);
}

TEST_CASE("loading a basket from the command line") {
    Ran r = run({"load", "--basket", "600x400x300mm", "--diameter", "30mm", "--length", "100mm",
                 "--gap", "10mm", "--fixture", "40kg"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out,
               StartsWith("350 parts, laid down: 10 across, 5 along, 7 high, 10.0 mm apart"));
    CHECK_THAT(r.out, ContainsSubstring(" with the basket"));
    Ran heavy = run({"load", "--basket", "600x400x300mm", "--diameter", "30mm", "--length", "100mm",
                     "--most", "100kg"});
    CHECK(heavy.code == qw::cli::findings);
    CHECK_THAT(heavy.out, ContainsSubstring("load no more than "));
    CHECK(run({"load", "--basket", "600x400"}).code == qw::cli::usage);
    CHECK(run({"load", "--basket", "600x400mm", "--diameter", "30mm", "--length", "1"}).code ==
          qw::cli::usage);
}

TEST_CASE("temper and hardness tables") {
    Ran t = run({"temper", "4140", "--table"});
    CHECK(t.code == qw::cli::ok);
    CHECK_THAT(t.out, StartsWith("4140 from 56.3 HRC as quenched, HRC after"));
    CHECK_THAT(t.out, ContainsSubstring("30 min"));
    CHECK_THAT(t.out, ContainsSubstring("\n650"));
    Ran tool = run({"temper", "D2", "--table"});
    CHECK_THAT(tool.out, StartsWith("D2 from 63.0 HRC as quenched"));
    Ran h = run({"hardness", "--table"});
    CHECK(h.code == qw::cli::ok);
    CHECK_THAT(h.out, ContainsSubstring("ASTM E140 for steel"));
    CHECK_THAT(h.out, ContainsSubstring("50  513  481  75.9  1693"));
    CHECK(run({"hardness", "--table", "50", "HRC"}).code == qw::cli::usage);
}

TEST_CASE("a hardness reading as JSON") {
    Ran r = run({"hardness", "50", "HRC", "--json"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring("\"reading\": \"50.0 HRC\""));
    CHECK_THAT(r.out, ContainsSubstring("\"hv\": 513.0"));
    CHECK_THAT(r.out, ContainsSubstring("\"tensile_pa\": "));
    CHECK(r.out.find("\"hrb\"") == std::string::npos);
}

TEST_CASE("tables for a spreadsheet") {
    Ran j = run({"jominy", "4140", "--to", "5mm", "--csv"});
    CHECK(j.code == qw::cli::ok);
    CHECK_THAT(j.out, StartsWith("mm,J 1/16 in,HRC\n1.5,0.9,56.3\n"));
    Ran b = run({"band", "4140", "--to", "5mm", "--csv"});
    CHECK_THAT(b.out, StartsWith("mm,least HRC,most HRC\n"));
    Ran t = run({"ttt", "4140", "--csv"});
    CHECK_THAT(t.out, StartsWith("C,ferrite starts,pearlite starts"));
    Ran c = run({"cct", "4140", "--csv"});
    CHECK_THAT(c.out, StartsWith("C/s at 700,ferrite %,"));
}

TEST_CASE("check over the spread of heats") {
    std::string shafts = std::string(QUENCHWORKS_EXAMPLES) + "/pinion-shafts.ini";
    Ran r = run({"check", shafts, "--spread"});
    CHECK_THAT(r.out, ContainsSubstring("from heat to heat of 4140:"));
    CHECK_THAT(r.out, ContainsSubstring("leanest"));
    CHECK_THAT(r.out, ContainsSubstring("richest"));
    std::string gear = std::string(QUENCHWORKS_EXAMPLES) + "/ring-gear.ini";
    Ran g = run({"check", gear, "--spread"});
    CHECK_THAT(g.out, ContainsSubstring("from heat to heat of 8620:"));
}

TEST_CASE("a quench calibrated from a logged curve") {
    std::string file = std::string(QUENCHWORKS_EXAMPLES) + "/oil-probe-curve.csv";
    Ran r = run({"calibrate", "--size", "12.5mm", "--file", file});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("the curve cools fastest at 10"));
    CHECK_THAT(r.out, ContainsSubstring("a Grossmann severity of "));
    CHECK(run({"calibrate", "--size", "12.5mm", "--file", file, "--took", "8s"}).code ==
          qw::cli::usage);
}

TEST_CASE("a grade, a comparison and a choice as JSON") {
    Ran g = run({"grade", "D2", "--json"});
    CHECK(g.code == qw::cli::ok);
    CHECK_THAT(g.out, ContainsSubstring("\"kind\": \"grade\""));
    CHECK_THAT(g.out, ContainsSubstring("\"harden_from_c\": 980.0"));
    CHECK_THAT(g.out, ContainsSubstring("\"quench\": \"air\""));
    Ran plain = run({"grade", "4140", "--json"});
    CHECK_THAT(plain.out, ContainsSubstring("\"harden_from_c\": 795.0"));
    Ran c = run({"compare", "4140", "4340", "--json"});
    CHECK_THAT(c.out, ContainsSubstring("\"grades\": [\n    {\n      \"name\": \"4140\""));
    Ran s = run({"select", "--size", "50mm", "--core", "35", "--quench", "oil", "--agitation",
                 "good", "--json"});
    CHECK(s.code == qw::cli::ok);
    CHECK_THAT(s.out, ContainsSubstring("\"cheapest\": "));
    Ran none = run({"select", "--size", "150mm", "--core", "60", "--json"});
    CHECK(none.code == qw::cli::findings);
}

TEST_CASE("a job as a route sheet") {
    std::string gear = std::string(QUENCHWORKS_EXAMPLES) + "/ring-gear.ini";
    Ran r = run({"traveler", gear});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out,
               StartsWith("traveler: ring gear, 41 teeth\n\n[ ] 1. receive the steel as 8620"));
    CHECK_THAT(r.out,
               ContainsSubstring("[ ] 3. carburize 5.0 h at 925 C at 1.10% carbon potential"));
    CHECK_THAT(r.out, ContainsSubstring("temper 2.0 h at 165 C, within two hours of the quench"));
    CHECK_THAT(r.out, ContainsSubstring("read a microhardness traverse for the case"));
    CHECK_THAT(r.out, ContainsSubstring("sign off and file the furnace charts"));
    std::string axle = std::string(QUENCHWORKS_EXAMPLES) + "/trailer-axle.ini";
    Ran short_of = run({"traveler", axle});
    CHECK(short_of.code == qw::cli::findings);
    CHECK_THAT(short_of.out, ContainsSubstring("before running it:"));
    std::string clips = std::string(QUENCHWORKS_EXAMPLES) + "/austempered-clips.ini";
    CHECK_THAT(run({"traveler", clips}).out, ContainsSubstring("hold in the salt 2.0 h at 347 C"));
}

TEST_CASE("every topic at once") {
    Ran r = run({"explain", "--all"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, StartsWith("hardenability\n\n"));
    CHECK_THAT(r.out, ContainsSubstring("\n\npurge\n\n"));
    CHECK_THAT(r.out, ContainsSubstring("\n\nsurvey\n\n"));
    CHECK(run({"explain", "--all", "grain"}).code == qw::cli::usage);
}

TEST_CASE("every topic as JSON") {
    Ran r = run({"explain", "--json"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring("\"kind\": \"explain\""));
    CHECK_THAT(r.out, ContainsSubstring("\"toolsteel\": \"A tool steel keeps much of its carbon"));
    CHECK(r.out.find("\\n") == std::string::npos);
    CHECK(run({"explain", "--json", "grain"}).code == qw::cli::usage);
}

TEST_CASE("every command speaks Fahrenheit and inches when asked") {
    std::string dir = std::string(QUENCHWORKS_EXAMPLES) + "/";
    auto us = [](std::vector<std::string> words) {
        words.push_back("--us");
        Ran r = run(words);
        INFO(r.out << r.err);
        CHECK(r.code != qw::cli::failed);
        CHECK(r.code != qw::cli::usage);
        // no temperature in Celsius and no length in millimetres slips through: a figure followed
        // by C or mm and then no more letters
        for (const std::string unit : {" C", " mm"}) {
            for (std::size_t at = r.out.find(unit); at != std::string::npos;
                 at = r.out.find(unit, at + 1)) {
                bool figure = at > 0 && std::isdigit(static_cast<unsigned char>(r.out[at - 1]));
                std::size_t next = at + unit.size();
                bool word_ends =
                    next >= r.out.size() || !std::isalpha(static_cast<unsigned char>(r.out[next]));
                INFO(r.out.substr(at > 20 ? at - 20 : 0, 40));
                CHECK_FALSE((figure && word_ends));
            }
        }
        return r.out;
    };
    CHECK_THAT(us({"check", dir + "ring-gear.ini"}), ContainsSubstring("0.315 in plate"));
    CHECK_THAT(us({"check", dir + "spindle-nitrided.ini"}), ContainsSubstring(" F"));
    CHECK_THAT(us({"report", dir + "pinion-shafts.ini"}), ContainsSubstring("| depth in |"));
    CHECK_THAT(us({"traveler", dir + "ring-gear.ini"}), ContainsSubstring("1697 F"));
    CHECK_THAT(us({"anneal", "4140", "--size", "50mm"}),
               ContainsSubstring("at 36 F an hour to 1202 F"));
    CHECK_THAT(us({"nitride", "4140", "--for", "24h", "--kn", "3"}), ContainsSubstring("depth in"));
    CHECK_THAT(us({"induction", "1045", "--case", "2mm"}), ContainsSubstring(" in "));
    CHECK_THAT(us({"decarburize", "1080", "--at", "870C", "--for", "2h", "--atmosphere", "0.7"}),
               ContainsSubstring("1598 F"));
    CHECK_THAT(us({"relieve", "4140", "--thickness", "50mm"}), ContainsSubstring(" F an hour"));
    CHECK_THAT(us({"heatup", "--size", "50mm", "--at", "845C"}), ContainsSubstring("1553 F"));
    CHECK_THAT(us({"grain", "4140", "--at", "870C", "--for", "2h"}), ContainsSubstring("1598 F"));
    CHECK_THAT(us({"cycle", "8620", "--case", "1mm"}), ContainsSubstring("0.039 in"));
    CHECK_THAT(us({"austemper", "5160", "--size", "6mm", "--shape", "plate"}),
               ContainsSubstring(" F"));
    CHECK_THAT(us({"load", "--basket", "600x400x300mm", "--diameter", "30mm", "--length", "100mm"}),
               ContainsSubstring(" lb"));
    CHECK_THAT(us({"carburize", "8620", "--at", "925C", "--for", "6h", "--potential", "0.9"}),
               ContainsSubstring("depth in"));
    CHECK_THAT(us({"tank", "--load", "500kg", "--litres", "6000"}), ContainsSubstring("1102.3 lb"));
    CHECK_THAT(us({"age", "--condition", "H1025"}), ContainsSubstring("1026 F"));
    CHECK_THAT(us({"testpiece", "60", "HRC", "--thickness", "1mm"}), ContainsSubstring("0.039 in"));
    CHECK_THAT(us({"bar", "4140", "--size", "2in", "--quench", "oil"}),
               ContainsSubstring("depth in"));
    CHECK_THAT(us({"cool", "--size", "2in", "--quench", "oil"}), ContainsSubstring("F/s at 1292"));
    CHECK_THAT(us({"cct", "1045"}), ContainsSubstring("F/s at 1292"));
    CHECK_THAT(us({"critical", "4140"}), ContainsSubstring("harden from 1463 F"));
    CHECK_THAT(us({"jominy", "4140", "--to", "1in"}), ContainsSubstring(" in  J 1/16 in"));
    CHECK_THAT(us({"select", "--size", "2in", "--core", "35"}),
               ContainsSubstring("2.000 in round bar"));
    CHECK_THAT(us({"temper", "4140", "--at", "1000F"}), ContainsSubstring("at 1000 F"));
    CHECK_THAT(us({"retained", "52100"}), ContainsSubstring("quenched to 77 F"));
    CHECK_THAT(us({"purge", "--volume", "2m3", "--flow", "20m3/h"}), ContainsSubstring("m3/h"));
}

TEST_CASE("the version as JSON") {
    Ran r = run({"--version", "--json"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring(std::string("\"version\": \"") + qw::version + "\""));
    CHECK_THAT(r.out, ContainsSubstring("\"commands\": " +
                                        std::to_string(qw::cli::all_commands().size())));
}

TEST_CASE("check by the kinetics") {
    std::string path = "quenchworks-test-kinetics.ini";
    {
        std::ofstream out(path);
        out << "[steel]\ngrade = 4340\n[part]\nsize = 50 mm\nmethod = kinetics\n[austenitize]\n"
               "temperature = 830 C\n[quench]\nmedium = oil\nagitation = good\n[temper]\n"
               "temperature = 540 C\n";
    }
    Ran r = run({"check", path});
    std::remove(path.c_str());
    CHECK_THAT(r.out, ContainsSubstring("martensite %"));
    CHECK_THAT(r.out, ContainsSubstring("hardness from the transformation kinetics"));
    std::string shafts = std::string(QUENCHWORKS_EXAMPLES) + "/pinion-shafts.ini";
    CHECK_THAT(run({"check", shafts, "--json"}).out, ContainsSubstring("\"method\": \"lamont\""));
}

TEST_CASE("quenchants, retained austenite and cooling as JSON") {
    Ran q = run({"quenchants", "--json"});
    CHECK_THAT(q.out, ContainsSubstring("\"name\": \"oil\""));
    CHECK_THAT(q.out, ContainsSubstring("\"moderate\": 0.37"));
    Ran r = run({"retained", "52100", "--cold", "-80C", "--json"});
    CHECK_THAT(r.out, ContainsSubstring("\"retained_after_cold\": "));
    Ran d2 = run({"retained", "D2", "--austenitize", "1010C", "--json"});
    CHECK(d2.code == qw::cli::findings);
    Ran c = run({"cool", "--size", "25mm", "--quench", "water", "--json"});
    CHECK_THAT(c.out, ContainsSubstring("\"kind\": \"cool\""));
    CHECK_THAT(c.out, ContainsSubstring("\"from_centre\": 1.0"));
    CHECK_THAT(c.out, ContainsSubstring("\"from_centre\": 0.0"));
    CHECK_THAT(c.out, ContainsSubstring("\"rate_700_k_s\": "));
    CHECK_THAT(c.out, ContainsSubstring("\"jominy_m\": "));
    CHECK_THAT(q.out, ContainsSubstring("\"name\": \"caustic\""));
    CHECK_THAT(q.out, ContainsSubstring("\"hottest_c\": 90.0"));
    CHECK_THAT(r.out, ContainsSubstring("\"ms_c\": "));
    CHECK_THAT(r.out, ContainsSubstring("\"cold_c\": -80.0"));
    Ran plain = run({"retained", "4140", "--json"});
    CHECK(plain.code == qw::cli::ok);
    CHECK(plain.out.find("cold_c") == std::string::npos);
}

TEST_CASE("a heat's measured end quench against the prediction") {
    std::string file = std::string(QUENCHWORKS_EXAMPLES) + "/heat-4471-jominy.csv";
    Ran r =
        run({"jominy", "4140", "--analysis", "0.41C 0.88Mn 0.24Si 0.98Cr 0.21Mo", "--file", file});
    CHECK(r.code != qw::cli::failed);
    CHECK_THAT(r.out, StartsWith("4140: 11 readings against Just's regression"));
    CHECK_THAT(r.out, ContainsSubstring("measured HRC  predicted HRC"));
    CHECK_THAT(r.out, ContainsSubstring(" than predicted on average, "));
    CHECK(run({"jominy", "4140", "--file", "no-such.csv"}).code == qw::cli::failed);
}

TEST_CASE("several jobs and a batch as JSON") {
    std::string dir = std::string(QUENCHWORKS_EXAMPLES) + "/";
    Ran several = run({"check", dir + "pinion-shafts.ini", dir + "trailer-axle.ini", "--json"});
    CHECK(several.code == qw::cli::findings);
    CHECK_THAT(
        several.out,
        ContainsSubstring("\"jobs\": [\n    {\n      \"job\": \"pinion shafts, order 4471\""));
    CHECK_THAT(several.out, ContainsSubstring("the core comes to"));
    Ran batch = run({"batch", dir + "pinion-shafts.ini", dir + "ring-gear.ini", "--json"});
    CHECK(batch.code == qw::cli::findings);
    CHECK_THAT(batch.out, ContainsSubstring("\"share\": false"));
    CHECK_THAT(batch.out, ContainsSubstring("\"soak_s\": "));
    CHECK_THAT(several.out, ContainsSubstring("\"surface_hv\": "));
    CHECK_THAT(several.out, ContainsSubstring("\"file\": \"" + dir + "trailer-axle.ini\""));
    Ran pins = run({"check", dir + "carbonitrided-pins.ini"});
    CHECK(pins.code == qw::cli::ok);
}

TEST_CASE("heat up curves drawn") {
    std::string path = "quenchworks-test-heatup.svg";
    Ran r = run({"heatup", "--size", "50mm", "--at", "845C", "--svg", path});
    CHECK(r.code == qw::cli::ok);
    std::ifstream in(path);
    std::stringstream text;
    text << in.rdbuf();
    in.close();
    std::remove(path.c_str());
    CHECK_THAT(text.str(), ContainsSubstring("into a furnace at 845 C"));
    CHECK_THAT(text.str(), ContainsSubstring(">centre</text>"));
    CHECK_THAT(text.str(), ContainsSubstring(">furnace</text>"));
    Ran j = run({"heatup", "--size", "50mm", "--at", "845C", "--json"});
    CHECK_THAT(j.out, ContainsSubstring("\"curve\": [\n    {\n      \"seconds\": 0.0,"));
    CHECK_THAT(j.out, ContainsSubstring("\"centre_c\": 20.0"));
    CHECK_THAT(j.out, ContainsSubstring("\"surface_c\": "));
    CHECK_THAT(j.out, ContainsSubstring("\"kind\": \"heatup\""));
    CHECK_THAT(j.out, ContainsSubstring("\"soak_s\": 7200.0"));
    std::size_t points = 0;
    for (std::size_t at = j.out.find("\"seconds\""); at != std::string::npos;
         at = j.out.find("\"seconds\"", at + 1)) {
        ++points;
    }
    CHECK(points >= 20);
    CHECK(points <= 90);
}

TEST_CASE("what was found, told") {
    std::ostringstream none;
    CHECK(qw::cli::tell({}, none) == qw::cli::ok);
    CHECK(none.str().empty());
    std::ostringstream some;
    CHECK(qw::cli::tell({"one", "two"}, some, "- ", "before running it:") == qw::cli::findings);
    CHECK(some.str() == "\nbefore running it:\n- one\n- two\n");
    std::ostringstream tight;
    qw::cli::tell({"one"}, tight, "", "", false);
    CHECK(tight.str() == "one\n");
}

TEST_CASE("a bar's hardness tempered") {
    Ran r = run({"bar", "4140", "--size", "40mm", "--quench", "oil", "--agitation", "good",
                 "--temper", "550C"});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring("tempered HRC"));
    Ran j =
        run({"bar", "4140", "--size", "40mm", "--temper", "550C", "--temper-for", "4h", "--json"});
    CHECK_THAT(j.out, ContainsSubstring("\"tempered_hv\": "));
    Ran plain = run({"bar", "4140", "--size", "40mm", "--json"});
    CHECK(plain.out.find("tempered_hv") == std::string::npos);
    // a core met as quenched may fall short once tempered
    Ran hard = run({"bar", "4340", "--size", "40mm", "--core", "45"});
    Ran soft = run({"bar", "4340", "--size", "40mm", "--core", "45", "--temper", "600C"});
    CHECK(hard.code == qw::cli::ok);
    CHECK(soft.code == qw::cli::findings);
    CHECK_THAT(soft.out, ContainsSubstring("HRC after the temper, short of 45.0"));
    std::string path = "quenchworks-test-bar.svg";
    run({"bar", "4140", "--size", "40mm", "--temper", "550C", "--svg", path});
    std::ifstream in(path);
    std::stringstream text;
    text << in.rdbuf();
    in.close();
    std::remove(path.c_str());
    CHECK_THAT(text.str(), ContainsSubstring(">tempered</text>"));
}
