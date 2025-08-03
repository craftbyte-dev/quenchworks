// The paths through the readers and commands that the main tests pass by: options written with
// an equals sign, mistakes in a job file's steel and part, a carburized job's case on the command
// line and in its document, and a tool steel told how to put a hardness right.
#include <sstream>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "args.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/treat.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::StartsWith;

namespace {

struct Ran {
    int code;
    std::string out;
    std::string err;
};

Ran run(std::vector<std::string> words) {
    std::istringstream in;
    std::ostringstream out;
    std::ostringstream err;
    int code = qw::cli::run(words, in, out, err);
    return {code, out.str(), err.str()};
}

std::string example(const std::string& name) {
    return std::string(QUENCHWORKS_EXAMPLES) + "/" + name;
}

std::string refusal(const std::string& text) {
    try {
        qw::read_job(text);
    } catch (const qw::InputError& e) {
        return e.what();
    }
    return "";
}

}  // namespace

TEST_CASE("options written with an equals sign, and options that want a value") {
    qw::cli::Args a({"--size=30mm", "--grain", "6", "--flag"});
    CHECK(a.option("size") == "30mm");
    CHECK(a.whole("grain", 1, 12) == 6);
    CHECK(a.flag("flag"));
    CHECK(a.finish(0, 0).empty());
    qw::cli::Args empty({"--size="});
    CHECK_THROWS_AS(empty.option("size"), qw::cli::UsageError);
    qw::cli::Args last({"--size"});
    CHECK_THROWS_AS(last.option("size"), qw::cli::UsageError);
    qw::cli::Args bad({"--grain", "6.5"});
    CHECK_THROWS_AS(bad.whole("grain", 1, 12), qw::cli::UsageError);
    qw::cli::Args word({"--grain", "fine"});
    CHECK_THROWS_AS(word.number("grain"), qw::cli::UsageError);
    qw::cli::Args left({"--colour", "red"});
    CHECK_THROWS_AS(left.finish(0, 2), qw::cli::UsageError);
    qw::cli::Args many({"a", "b", "c"});
    CHECK_THROWS_AS(many.finish(0, 2), qw::cli::UsageError);
    CHECK(run({"bar", "4140", "--size=40mm"}).code == qw::cli::ok);
}

TEST_CASE("mistakes in a job's steel and part") {
    std::string rest = "\n[austenitize]\ntemperature = 845 C\n[quench]\nmedium = oil\n";
    CHECK_THAT(refusal("[steel]\nanalysis = 0.4C 0.4C\n[part]\nsize = 30 mm" + rest),
               ContainsSubstring("line 2: analysis: C is given twice"));
    CHECK_THAT(refusal("[steel]\ngrade = 4140\ngrain = 15\n[part]\nsize = 30 mm" + rest),
               ContainsSubstring("line 3: grain is an ASTM grain size from 1 to 12"));
    CHECK_THAT(refusal("[steel]\ngrade = 4140\n[part]\nshape = ring\nsize = 30 mm" + rest),
               ContainsSubstring("line 4: shape is round or plate, not ring"));
    CHECK_THAT(refusal("[steel]\ngrade = 4140\n[part]\nsize = 3 m" + rest),
               ContainsSubstring("line 4: size runs from 1 mm to 1 m"));
    qw::Job j = qw::read_job(
        "[steel]\ngrade = 4140\ngrain = 5\n[part]\nsize = 30 mm\nlength = "
        "1 m" +
        rest);
    CHECK(j.grain == 5);
    CHECK(j.length == 1);
}

TEST_CASE("a carburized job's case in check and in its document") {
    Ran r = run({"check", example("ring-gear.ini")});
    CHECK(r.code == qw::cli::ok);
    CHECK_THAT(r.out, ContainsSubstring("case mm   C %  quenched HV  final HV"));
    CHECK_THAT(r.out, ContainsSubstring("effective case to 550 HV "));
    CHECK_THAT(r.out, StartsWith("ring gear, 41 teeth\n8620 "));
    CHECK_THAT(r.out, ContainsSubstring("carburize 5.0 h at 925 C at 1.10% C, 2.0 h at 925 C at "
                                        "0.85% C; austenitize"));
    Ran j = run({"check", example("ring-gear.ini"), "--json"});
    CHECK_THAT(j.out, ContainsSubstring("\"case\": [\n    {\n      \"depth_m\": 0.0,"));
    CHECK_THAT(j.out, ContainsSubstring("\"effective_case_m\": "));
    CHECK_THAT(j.out, ContainsSubstring("\"oxidation_m\": "));
    CHECK_THAT(r.out, ContainsSubstring("grain boundaries oxidized "));
    Ran n = run({"check", example("spindle-nitrided.ini")});
    CHECK_THAT(n.out, ContainsSubstring("; nitride 30.0 h at 525 C, KN 2.00"));
    CHECK_THAT(n.out, ContainsSubstring("nitrided: gamma prime Fe4N at the surface"));
    Ran cold = run({"check", example("bearing-races.ini")});
    CHECK_THAT(cold.out, ContainsSubstring("; cold -80 C; temper"));
}

TEST_CASE("a tool steel out of its range is told how to put it right") {
    std::string die =
        "[steel]\ngrade = D2\n[part]\nshape = plate\nsize = 40 mm\n[austenitize]\n"
        "temperature = 1010 C\n[quench]\nmedium = air\n[temper]\ntemperature = "
        "200 C\n[require]\nsurface = 57-59 HRC\n";
    qw::Treated t = qw::treat(qw::read_job(die));
    CHECK_THAT(t.suggestion, StartsWith("temper it twice more for 2.0 h at "));
    std::string soft = die;
    soft.replace(soft.find("200 C"), 5, "650 C");
    CHECK(qw::treat(qw::read_job(soft)).suggestion ==
          "harden it again: no temper makes a part harder");
}
