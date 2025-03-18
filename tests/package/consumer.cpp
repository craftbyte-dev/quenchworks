// Works a job through the installed headers and library alone, checking the answers, so a package
// that installs but cannot be used fails CI: a grade's chemistry, its critical temperatures and
// hardenability, a job read from text and treated, and a temper.
#include <cmath>
#include <cstdio>
#include <string>

#include "quenchworks/critical.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/hardenability.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/tempering.hpp"
#include "quenchworks/treat.hpp"
#include "quenchworks/version.hpp"

namespace {

int failures = 0;

void expect(bool ok, const char* what) {
    if (!ok) {
        std::printf("failed: %s\n", what);
        ++failures;
    }
}

}  // namespace

int main() {
    const qw::Grade& g = qw::grade("4140");
    qw::Composition k = g.nominal();
    expect(std::abs(k.carbon() - 0.405) < 1e-12, "4140 is taken at 0.405% carbon");

    qw::Critical c = qw::critical(k);
    expect(c.ac1 < c.ac3, "Ac1 comes before Ac3");
    expect(c.ms > 250 && c.ms < 400, "Ms of 4140 lies between 250 and 400 C");

    double di = qw::ideal_diameter(k).di;
    expect(di > 0.10 && di < 0.15, "4140 has an ideal diameter between 100 and 150 mm");

    qw::Job job = qw::read_job(
        "[steel]\ngrade = 4140\n[part]\nsize = 30 mm\n[austenitize]\ntemperature = 845 C\n"
        "[quench]\nmedium = oil\nagitation = good\n[temper]\ntemperature = 550 C\n");
    qw::Treated t = qw::treat(job);
    expect(t.findings.empty(), "a sound 4140 job finds nothing");
    expect(t.surface() >= t.centre(), "the surface is at least as hard as the centre");

    double p = qw::tempering::parameter(550, 7200);
    expect(std::abs(p - 823.15 * (20 + std::log10(2.0))) < 1e-9, "the tempering parameter");

    auto hrc = qw::hardness::from_vickers(513, qw::hardness::Scale::hrc);
    expect(hrc && std::abs(*hrc - 50) < 1e-9, "513 HV is 50 HRC");

    std::printf("quenchworks %s: %s\n", qw::version, failures ? "FAILED" : "all checks pass");
    return failures ? 1 : 0;
}
