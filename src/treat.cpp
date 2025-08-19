#include "quenchworks/treat.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>

#include "quenchworks/austemper.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/grain.hpp"
#include "quenchworks/hardenability.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/tempering.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/toolsteel.hpp"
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

}  // namespace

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

Spread spread(const Job& job) {
    if (job.grade.empty()) {
        throw InputError("a job given by its analysis alone has no range to spread over");
    }
    const Grade& g = grade(job.grade);
    Job lean = job;
    lean.composition = g.minimum();
    lean.grain = std::min(job.grain + 1, 12.0);
    Job rich = job;
    rich.composition = g.maximum();
    rich.grain = std::max(job.grain - 2, 1.0);
    Treated a = treat(lean);
    Treated b = treat(rich);
    return {a.surface(), a.centre(), b.surface(), b.centre()};
}

Treated treat(const Job& job) {
    Treated t{};
    t.critical = critical(job.composition);
    std::vector<std::string>& out = t.findings;
    std::optional<toolsteel::Data> tool;
    if (!job.grade.empty()) {
        tool = toolsteel::find(job.grade);
    }
    if (tool) {
        check_tool_austenitize(job, *tool, out);
    } else {
        check_austenitize(job, t.critical, out);
    }
    if (job.quench.bath > job.quench.medium->hottest) {
        out.push_back("a " + std::string(job.quench.medium->name) + " bath at " +
                      temp(job.quench.bath) + " is over the " + temp(job.quench.medium->hottest) +
                      " it may run at");
    }
    double end = std::max(100.0, job.quench.bath + 20);
    if (job.austenitize <= end + 50) {
        throw ProcessError("the part is austenitized no hotter than its quench ends");
    }
    // a grade from the library is made to a fine grained practice; a certificate says for itself
    Composition practice = job.composition;
    if (!job.grade.empty() && !grain::fine_grained(practice)) {
        practice.set(Element::Al, 0.025);
    }
    std::vector<grain::Hold> holds;
    for (const CaseStage& c : job.carburize) {
        holds.push_back({c.celsius, c.seconds});
    }
    holds.push_back({job.austenitize, job.soak});
    if (tool && job.austenitize <= tool->high + 15) {
        // undissolved carbide pins a tool steel's grain through its own hardening range
        holds.clear();
    }
    t.grain = grain::astm(grain::grow(practice, grain::diameter(job.grain), holds));
    if (t.grain < 5 && t.grain < job.grain - 0.5) {
        out.push_back("the grain grows to ASTM " + text::fixed(t.grain, 1) +
                      " before the quench; a coarse grain hardens deeper but is less tough");
    }
    t.entering = job.austenitize;
    if (job.delay > 0) {
        Quench air = make_quench("air", "none");
        cooling::Run carried =
            cooling::cool_for(job.shape, job.size, air.h(), job.austenitize, 25, job.delay);
        t.entering = carried.temps.back()[carried.surface()];
        double ar3 = t.critical.ac3 - 30;
        if (!t.critical.hypereutectoid && t.entering < ar3) {
            out.push_back("the surface falls to " + temp(t.entering) + " in the " +
                          units::duration(job.delay) + " to the quench, under Ar3 near " +
                          temp(ar3) + "; ferrite forms in the skin and it will be soft");
        }
    }
    t.run = cooling::cool(
        job.shape, job.size, [q = job.quench](double surface) { return q.h_at(surface); },
        job.austenitize, job.quench.bath, end);
    t.quenched = job.kinetics ? by_kinetics(job.composition, t.grain, t.run)
                              : as_quenched(job.composition, t.grain, t.run);
    if (tool) {
        // an air hardening tool steel hardens through any section a die is made of; the rest
        // follow their Jominy curve but never pass the hardness their makers give
        bool air = std::string_view(tool->quench).substr(0, 3) == "air";
        for (ProfilePoint& p : t.quenched.points) {
            p.hrc = air && job.size <= 0.1 ? tool->quenched : std::min(p.hrc, tool->quenched);
        }
    }
    double settled = martensite::settles_at(job.quench.bath);
    double cold = job.cold.value_or(settled);
    if (tool) {
        // most of a tool steel's carbon and chromium stay in carbide, so the austenite that
        // turns to martensite holds no more than 0.6% carbon and 5% chromium
        Composition matrix = job.composition;
        matrix.set(Element::C, std::min(matrix.carbon(), 0.6));
        matrix.set(Element::Cr, std::min(matrix[Element::Cr], 5.0));
        double from = std::max(job.austenitize, critical(matrix).ac3 + 10);
        t.martensite = martensite::transform(matrix, from, settled, cold);
    } else {
        t.martensite = martensite::transform(job.composition, job.austenitize, settled, cold);
    }

    std::vector<tempering::Step> steps;
    for (const Temper& tp : job.tempers) {
        steps.push_back({tp.celsius, tp.seconds});
    }
    t.parameter = steps.empty() ? 0 : tempering::combined(steps);
    for (const ProfilePoint& p : t.quenched.points) {
        double hv = p.hrc >= 20
                        ? hardness::to_vickers({std::min(p.hrc, 68.0), hardness::Scale::hrc})
                        : hardness::to_vickers({20, hardness::Scale::hrc}) * p.hrc / 20;
        if (tool && !steps.empty()) {
            // what the curve gives, less what the point fell short of full hardness by
            double hrc = toolsteel::tempered(*tool, t.parameter) - (tool->quenched - p.hrc);
            hv = hrc >= 20 ? hardness::to_vickers({std::min(hrc, 68.0), hardness::Scale::hrc})
                           : hardness::to_vickers({20, hardness::Scale::hrc}) * hrc / 20;
            t.tempered.push_back(hv);
            continue;
        }
        t.tempered.push_back(steps.empty() ? hv
                                           : tempering::tempered(job.composition, hv, t.parameter));
    }

    if (!job.carburize.empty()) {
        carburize_case(job, t, steps, out);
    }
    if (job.austemper) {
        austempered(job, t, out);
    }
    if (job.nitride) {
        const NitrideCycle& n = *job.nitride;
        t.nitrided = nitride::run(job.composition, n.celsius, n.seconds, n.kn, t.tempered.front());
        double hottest_temper = 0;
        for (const Temper& tp : job.tempers) {
            hottest_temper = std::max(hottest_temper, tp.celsius);
        }
        if (job.tempers.empty() || n.celsius > hottest_temper - 25) {
            out.push_back("the nitriding at " + temp(n.celsius) +
                          " is not 25 degrees under the temper; it will soften the core");
        }
        if (t.nitrided->compound > 25e-6) {
            out.push_back("the compound layer comes to " +
                          text::fixed(t.nitrided->compound * 1e6, 0) +
                          " um; over 25 um it may spall, so lower the potential");
        }
        if (t.nitrided->surface_hv < 500) {
            out.push_back("the steel holds too few nitride formers for a hard nitrided case");
        }
        if (job.case_depth && !job.case_depth->met(t.nitrided->diffusion)) {
            out.push_back("the diffusion zone comes to " +
                          units::show(t.nitrided->diffusion, Kind::length) + ", outside the " +
                          job.case_depth->str() + " asked");
        }
    }
    if (job.induction) {
        const InductionPass& ip = *job.induction;
        t.heated = induction::heat(job.composition, ip.power, ip.frequency, ip.depth);
        t.skin = induction::hardness_profile(job.composition, *t.heated, t.tempered.front());
        if (t.heated->surface > 1150) {
            out.push_back("the induction pass overheats the surface to " + temp(t.heated->surface) +
                          "; take less power or a lower frequency");
        }
        if (job.case_depth && !job.case_depth->met(t.heated->hardened)) {
            out.push_back("the induction hardened depth comes to " +
                          units::show(t.heated->hardened, Kind::length) + ", outside the " +
                          job.case_depth->str() + " asked");
        }
    }
    for (const std::string& c : tempering::cautions(job.composition, steps)) {
        out.push_back(c);
    }
    if (steps.empty() && !job.austemper && job.composition.carbon() >= 0.3) {
        out.push_back("there is no temper; martensite of " +
                      text::fixed(job.composition.carbon(), 2) +
                      "% carbon is brittle as quenched and should be tempered at once");
    }
    double retained = job.cold ? t.martensite.retained_after_cold() : t.martensite.retained();
    // a tool steel's carbon is mostly in carbide, so its bulk analysis says nothing of the
    // austenite it keeps
    if (!tool && retained > 0.15 && steps.size() < 2) {
        out.push_back(text::fixed(100 * retained, 0) +
                      "% of the austenite is left after the quench; a cold treatment or a "
                      "second temper would turn it");
    }
    t.cracking = distortion::cracking(job.composition, job.quench.severity(), t.martensite.ms,
                                      ideal_diameter(job.composition, t.grain).di, job.size);
    // a part held in a bath above Ms makes no martensite there, so the quench cannot crack it
    if (job.austemper || job.quench.bath > t.martensite.ms) {
        t.cracking = {distortion::Risk::low, ""};
    }
    if (t.cracking.risk == distortion::Risk::high) {
        out.push_back("the quench risks cracking the part: " + t.cracking.reason +
                      "; a slower quench or a martemper is safer");
    }
    // the share of the section that hardened, from where its hardness stands between annealed
    // and martensite, sets how much of it grows
    double full = hardness::to_vickers(
        {std::clamp(jominy::martensite_hrc(job.composition.carbon()), 20.0, 68.0),
         hardness::Scale::hrc});
    double soft = tempering::annealed(job.composition);
    double hardened = 0;
    for (const ProfilePoint& p : t.quenched.points) {
        double hv = p.hrc >= 20
                        ? hardness::to_vickers({std::min(p.hrc, 68.0), hardness::Scale::hrc})
                        : soft;
        hardened += std::clamp((hv - soft) / std::max(full - soft, 1.0), 0.0, 1.0);
    }
    hardened /= static_cast<double>(t.quenched.points.size());
    double kept =
        (job.cold ? t.martensite.retained_after_cold() : t.martensite.retained()) * hardened;
    t.growth = distortion::growth(job.composition.carbon(), hardened - kept, kept, t.parameter);
    if (job.grain_at_least && t.grain < *job.grain_at_least - 0.05) {
        out.push_back("the grain comes to ASTM " + text::fixed(t.grain, 1) + ", coarser than the " +
                      text::fixed(*job.grain_at_least, 1) + " asked");
    }
    double left = job.cold ? t.martensite.retained_after_cold() : t.martensite.retained();
    if (job.retained_at_most && left > *job.retained_at_most) {
        out.push_back(text::fixed(100 * left, 0) + "% austenite is retained, more than the " +
                      text::fixed(100 * *job.retained_at_most, 0) + "% asked");
    }
    if (job.surface && !job.surface->met(t.surface())) {
        out.push_back("the surface comes to " + hrc_or_hv(t.surface(), job.surface->scale) +
                      ", outside the " + job.surface->str() + " asked");
    }
    if (job.core && !job.core->met(t.centre())) {
        out.push_back("the core comes to " + hrc_or_hv(t.centre(), job.core->scale) +
                      ", outside the " + job.core->str() + " asked");
    }
    suggest(job, t, tool);
    return t;
}

}  // namespace qw
