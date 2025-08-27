#include "treat_steps.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>

#include "quenchworks/austemper.hpp"
#include "quenchworks/carburize.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/martensite.hpp"
#include "quenchworks/nitride.hpp"
#include "quenchworks/tempering.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::steps {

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

// a tool steel is austenitized where its makers say, not where its critical temperatures put it
void check_tool_austenitize(const Job& job, const toolsteel::Data& d,
                            std::vector<std::string>& out) {
    if (job.austenitize < d.low - 10) {
        out.push_back("the austenitize at " + temp(job.austenitize) + " is under the " +
                      temp(d.low) + " to " + temp(d.high) + " " + std::string(d.grade) +
                      " is hardened from; too few carbides dissolve");
    } else if (job.austenitize > d.high + 15) {
        out.push_back("the austenitize at " + temp(job.austenitize) + " is over the " +
                      temp(d.low) + " to " + temp(d.high) + " " + std::string(d.grade) +
                      " is hardened from; it keeps austenite and the grain grows");
    }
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

void carburize_case(const Job& job, Treated& t, const std::vector<tempering::Step>& steps,
                    std::vector<std::string>& out) {
    std::vector<carburize::Stage> stages;
    for (const CaseStage& c : job.carburize) {
        stages.push_back({c.celsius, c.seconds, c.potential});
    }
    double deepest = job.case_depth ? job.case_depth->most : 0.0015;
    double room = std::min(std::max(0.003, 3 * deepest), job.size / 2);
    t.carbon = carburize::run(job.composition, stages, {carburize::endothermic_beta}, room);
    // nitrogen spreads in austenite much as carbon does, and in the martensite counts as carbon
    // for hardness and for Ms
    carburize::Profile hardening = *t.carbon;
    bool ammonia = false;
    for (const CaseStage& c : job.carburize) {
        ammonia = ammonia || c.ammonia > 0;
    }
    if (ammonia) {
        Composition none = job.composition;
        none.set(Element::C, 0);
        std::vector<carburize::Stage> nitriding;
        for (const CaseStage& c : job.carburize) {
            nitriding.push_back(
                {c.celsius, c.seconds, carburize::nitrogen_potential(c.celsius, c.ammonia)});
        }
        t.nitrogen = carburize::run(none, nitriding, {carburize::endothermic_beta}, room);
        for (std::size_t i = 0; i < hardening.carbon.size(); ++i) {
            hardening.carbon[i] += t.nitrogen->carbon[i];
        }
        if (t.nitrogen->surface() > 0.4) {
            out.push_back("the case holds " + text::fixed(t.nitrogen->surface(), 2) +
                          "% nitrogen at the surface; over 0.4% it turns porous and keeps "
                          "austenite");
        }
    }
    double j = t.quenched.points.front().jominy;
    double settled = martensite::settles_at(job.quench.bath);
    t.case_quenched = carburize::harden(job.composition, t.grain, hardening, j,
                                        std::min(settled, job.cold.value_or(settled)));
    t.case_tempered.clear();
    for (std::size_t i = 0; i < t.case_quenched->hv.size(); ++i) {
        double hv = t.case_quenched->hv[i];
        if (!steps.empty()) {
            Composition local = job.composition;
            local.set(Element::C, std::min(t.carbon->carbon[i], most(Element::C)));
            hv = tempering::tempered(local, hv, t.parameter);
        }
        t.case_tempered.push_back(hv);
    }
    carburize::CaseHardness after = *t.case_quenched;
    after.hv = t.case_tempered;
    t.effective_case = after.effective();
    t.oxidation = carburize::oxidation_depth(job.composition, stages);
    if (t.oxidation > carburize::oxidation_limit) {
        out.push_back("the gas oxidizes the grain boundaries " + text::fixed(t.oxidation * 1e6, 0) +
                      " um deep, which weakens the skin; grind it off, shot peen, or carburize "
                      "in vacuum");
    }
    double surface_carbon = t.carbon->surface();
    if (surface_carbon > 0.95) {
        out.push_back("the case ends at " + text::fixed(surface_carbon, 2) +
                      "% carbon at the surface; over 0.95% leaves carbide and austenite there");
    }
    if (t.case_quenched->retained.front() > 0.30) {
        out.push_back(text::fixed(100 * t.case_quenched->retained.front(), 0) +
                      "% of the case's surface is austenite after the quench; lower the potential "
                      "or chill the part");
    }
    if (job.case_depth && !job.case_depth->met(t.effective_case)) {
        out.push_back("the effective case comes to " + units::show(t.effective_case, Kind::length) +
                      ", outside the " + job.case_depth->str() + " asked");
    }
    if (job.austenitize > job.carburize.back().celsius + 10) {
        out.push_back(
            "the part is hardened from hotter than it was carburized; the case will "
            "coarsen and hold more austenite");
    }
}

// what to do about a through hardened part whose surface came out of its range: a part too hard
// is tempered again hotter, one too soft must be hardened again, as no temper hardens it
void suggest(const Job& job, Treated& t, const std::optional<toolsteel::Data>& tool) {
    if (!job.surface || job.surface->met(t.surface()) || t.carbon || t.nitrided) {
        return;
    }
    const Requirement& r = *job.surface;
    if (t.surface() < r.least) {
        t.suggestion = "harden it again: no temper makes a part harder";
        return;
    }
    double want = std::isinf(r.most) ? r.least : (r.least + r.most) / 2;
    if (tool) {
        auto hrc = hardness::from_vickers(want, hardness::Scale::hrc);
        auto c = hrc ? toolsteel::temperature_for(*tool, *hrc) : std::nullopt;
        if (c) {
            t.suggestion = "temper it twice more for 2.0 h at " + temp(*c);
        }
        return;
    }
    double quenched = hardness::to_vickers(
        {std::clamp(t.quenched.points.front().hrc, 20.0, 68.0), hardness::Scale::hrc});
    auto p = tempering::parameter_for(job.composition, quenched, want);
    if (!p) {
        return;
    }
    // a second temper adds to what the first did, so find the one that brings the total there
    double c = tempering::temperature_for(*p, 7200);
    if (!job.tempers.empty()) {
        double lo = 150;
        double hi = 720;
        std::vector<tempering::Step> steps;
        for (const Temper& tp : job.tempers) {
            steps.push_back({tp.celsius, tp.seconds});
        }
        for (int i = 0; i < 50; ++i) {
            double mid = (lo + hi) / 2;
            steps.push_back({mid, 7200});
            (tempering::combined(steps) < *p ? lo : hi) = mid;
            steps.pop_back();
        }
        c = (lo + hi) / 2;
    }
    if (c < t.critical.ac1 - 30) {
        t.suggestion = "temper it again for 2.0 h at " + temp(c) + " to bring the surface to " +
                       hrc_or_hv(want, r.scale);
    }
}

// a part quenched into salt above Ms and held: it is the bainite the bath makes, when the
// section reaches the bath before pearlite and the hold lets the bainite finish
void austempered(const Job& job, Treated& t, std::vector<std::string>& out) {
    const AustemperHold& a = *job.austemper;
    austemper::Plan p = austemper::plan(job.composition, t.grain, job.shape, job.size, a.celsius,
                                        job.austenitize, job.quench.severity());
    if (a.celsius <= p.ms) {
        out.push_back("the austemper at " + temp(a.celsius) + " is under Ms, " + temp(p.ms) +
                      "; the part makes martensite in the bath");
    } else if (a.celsius >= p.bs) {
        out.push_back("the austemper at " + temp(a.celsius) + " is over Bs, " + temp(p.bs) +
                      "; no bainite forms there");
    }
    if (p.on_the_way > 0.05) {
        out.push_back(text::fixed(100 * p.on_the_way, 0) +
                      "% of the centre turns to ferrite and pearlite before it reaches the bath; "
                      "the section is too heavy to austemper");
    }
    double held = a.seconds - p.equalized;
    if (!(held >= p.bainite_ends)) {
        out.push_back("the hold of " + units::duration(a.seconds) +
                      " is too short for the bainite "
                      "to finish, which takes " +
                      units::duration(p.bainite_ends + p.equalized) +
                      "; what is left turns to fresh martensite on cooling");
    }
    double hv = hardness::to_vickers({std::clamp(p.hardness, 20.0, 68.0), hardness::Scale::hrc});
    for (double& v : t.tempered) {
        v = hv;
    }
}

}  // namespace qw::steps
