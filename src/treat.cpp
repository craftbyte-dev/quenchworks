#include "quenchworks/treat.hpp"

#include <algorithm>

#include "quenchworks/error.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/tempering.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw {
namespace {

using units::Kind;

std::string temp(double c) {
    return units::show(c, Kind::temperature);
}

std::string hrc_or_hv(double hv, hardness::Scale scale) {
    auto v = hardness::from_vickers(hv, scale);
    if (!v) {
        return text::fixed(hv, 0) + " HV";
    }
    return hardness::str(*v, scale);
}

void check_austenitize(const Job& job, const Critical& c, std::vector<std::string>& out) {
    if (job.austenitize < c.ac1) {
        throw ProcessError("the austenitize at " + temp(job.austenitize) + " is under Ac1, " +
                           temp(c.ac1) + ", and makes no austenite to harden");
    }
    if (!c.hypereutectoid && job.austenitize < c.ac3) {
        out.push_back("the austenitize at " + temp(job.austenitize) + " is under Ac3, " +
                      temp(c.ac3) + "; ferrite is left and the part will be soft in spots");
    } else if (job.austenitize < c.austenitize_low() - 10) {
        out.push_back("the austenitize at " + temp(job.austenitize) + " is under the " +
                      temp(c.austenitize_low()) + " the steel wants");
    } else if (job.austenitize > c.austenitize_high() + 30) {
        out.push_back("the austenitize at " + temp(job.austenitize) + " is well over the " +
                      temp(c.austenitize_high()) + " the steel needs; the grain will coarsen");
    }
    if (job.soak_given && job.soak < 0.75 * soak_for(job.size)) {
        out.push_back("a soak of " + units::duration(job.soak) + " is short for a " +
                      units::show(job.size, Kind::length) + " section, which wants about " +
                      units::duration(soak_for(job.size)));
    }
}

}  // namespace

Treated treat(const Job& job) {
    Treated t{};
    t.critical = critical(job.composition);
    std::vector<std::string>& out = t.findings;
    check_austenitize(job, t.critical, out);
    if (job.quench.bath > job.quench.medium->hottest) {
        out.push_back("a " + std::string(job.quench.medium->name) + " bath at " +
                      temp(job.quench.bath) + " is over the " + temp(job.quench.medium->hottest) +
                      " it may run at");
    }
    double end = std::max(100.0, job.quench.bath + 20);
    if (job.austenitize <= end + 50) {
        throw ProcessError("the part is austenitized no hotter than its quench ends");
    }
    t.run = cooling::cool(
        job.shape, job.size, [q = job.quench](double surface) { return q.h_at(surface); },
        job.austenitize, job.quench.bath, end);
    t.quenched = as_quenched(job.composition, job.grain, t.run);
    double settled = martensite::settles_at(job.quench.bath);
    double cold = job.cold.value_or(settled);
    t.martensite = martensite::transform(job.composition, job.austenitize, settled, cold);

    std::vector<tempering::Step> steps;
    for (const Temper& tp : job.tempers) {
        steps.push_back({tp.celsius, tp.seconds});
    }
    t.parameter = steps.empty() ? 0 : tempering::combined(steps);
    for (const ProfilePoint& p : t.quenched.points) {
        double hv = p.hrc >= 20
                        ? hardness::to_vickers({std::min(p.hrc, 68.0), hardness::Scale::hrc})
                        : hardness::to_vickers({20, hardness::Scale::hrc}) * p.hrc / 20;
        t.tempered.push_back(steps.empty() ? hv
                                           : tempering::tempered(job.composition, hv, t.parameter));
    }

    for (const std::string& c : tempering::cautions(job.composition, steps)) {
        out.push_back(c);
    }
    if (steps.empty() && job.composition.carbon() >= 0.3) {
        out.push_back("there is no temper; martensite of " +
                      text::fixed(job.composition.carbon(), 2) +
                      "% carbon is brittle as quenched and should be tempered at once");
    }
    double retained = job.cold ? t.martensite.retained_after_cold() : t.martensite.retained();
    if (retained > 0.15 && steps.size() < 2) {
        out.push_back(text::fixed(100 * retained, 0) +
                      "% of the austenite is left after the quench; a cold treatment or a "
                      "second temper would turn it");
    }
    if (job.surface && !job.surface->met(t.surface())) {
        out.push_back("the surface comes to " + hrc_or_hv(t.surface(), job.surface->scale) +
                      ", outside the " + job.surface->str() + " asked");
    }
    if (job.core && !job.core->met(t.centre())) {
        out.push_back("the core comes to " + hrc_or_hv(t.centre(), job.core->scale) +
                      ", outside the " + job.core->str() + " asked");
    }
    return t;
}

}  // namespace qw
