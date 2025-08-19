#include "quenchworks/report.hpp"

#include "quenchworks/hardness.hpp"
#include "quenchworks/nitride.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"
#include "quenchworks/version.hpp"

namespace qw {
namespace {

using units::Kind;

std::string temp(double c) {
    return units::show(c, Kind::temperature);
}

std::string hrc(double hv) {
    return hardness::hrc_text(hv, "under 20");
}

// a Markdown table from a heading and its rows
std::string table(const std::vector<std::string>& head,
                  const std::vector<std::vector<std::string>>& rows) {
    std::string out = "|";
    std::string rule = "|";
    for (const std::string& h : head) {
        out += " " + h + " |";
        rule += " --- |";
    }
    out += "\n" + rule + "\n";
    for (const auto& r : rows) {
        out += "|";
        for (const std::string& c : r) {
            out += " " + c + " |";
        }
        out += "\n";
    }
    return out;
}

}  // namespace

std::string report(const Job& job, const Treated& t) {
    std::string out = "# " + job.name + "\n\n";
    std::string steel = job.grade.empty() ? "a steel of the analysis given" : job.grade;
    out += steel + ", a " + units::show(job.size, Kind::length) + " " +
           std::string(cooling::label(job.shape)) +
           (job.shape == cooling::Shape::round ? " bar" : "") + ".\n\n";

    out += "## The steel\n\n";
    std::vector<std::string> head;
    std::vector<std::string> row;
    for (std::size_t i = 0; i < element_count; ++i) {
        auto e = static_cast<Element>(i);
        if (job.composition[e] > 0 || e == Element::C) {
            head.emplace_back(symbol(e));
            row.push_back(text::fixed(job.composition[e], job.composition[e] < 0.1 ? 3 : 2));
        }
    }
    out += table(head, {row}) + "\n";
    const Critical& c = t.critical;
    out += table({"Ac1", c.hypereutectoid ? "Acm" : "Ac3", "Ms", "hardened from"},
                 {{temp(c.ac1), temp(c.hypereutectoid ? c.acm : c.ac3), temp(t.martensite.ms),
                   temp(c.austenitize_low()) + " to " + temp(c.austenitize_high())}}) +
           "\n";

    out += "## The steps\n\n";
    int n = 1;
    for (const CaseStage& s : job.carburize) {
        out += std::to_string(n++) + ". Carburize " + units::duration(s.seconds) + " at " +
               temp(s.celsius) +
               (s.potential > 0 ? " at " + text::fixed(s.potential, 2) + "% carbon potential"
                                : " with no gas") +
               ".\n";
    }
    out += std::to_string(n++) + ". Austenitize at " + temp(job.austenitize) + " for " +
           units::duration(job.soak) + (job.soak_given ? "" : " by the shop rule") + ".\n";
    out += std::to_string(n++) + ". Quench in " + job.quench.str() + ".\n";
    if (job.cold) {
        out += std::to_string(n++) + ". Cold treat at " + temp(*job.cold) + ".\n";
    }
    for (const Temper& tp : job.tempers) {
        out += std::to_string(n++) + ". Temper " + units::duration(tp.seconds) + " at " +
               temp(tp.celsius) + ".\n";
    }
    out += "\n";

    out += "## Hardness through the part\n\n";
    std::vector<std::vector<std::string>> rows;
    for (std::size_t i = 0; i < t.tempered.size(); ++i) {
        const ProfilePoint& p = t.quenched.points[i];
        rows.push_back({units::figure(p.depth, Kind::length),
                        p.hrc < 20 ? "under 20" : text::fixed(p.hrc, 1), hrc(t.tempered[i])});
    }
    out += table({"depth " + std::string(units::unit_of(Kind::length)), "as quenched HRC",
                  "finished HRC"},
                 rows) +
           "\n";
    out += std::string(
        job.kinetics ? "The hardness is worked from the transformation kinetics and Maynier's "
                       "formulas.\n\n"
                     : "The hardness is read off the Jominy curve by Lamont's method.\n\n");
    out += "The austenite grain is ASTM " + text::fixed(t.grain, 1) + " at the quench, and " +
           text::fixed(
               100 * (job.cold ? t.martensite.retained_after_cold() : t.martensite.retained()), 0) +
           "% of the austenite is retained.\n\n";

    if (t.carbon) {
        out += "## The case\n\n";
        std::vector<std::vector<std::string>> layers;
        double last = -1;
        for (std::size_t i = 0; i < t.case_tempered.size(); ++i) {
            double d = t.carbon->depths[i];
            if (d - last < 0.0002 - 1e-12 || d > 2.5 * std::max(t.effective_case, 0.0005)) {
                continue;
            }
            last = d;
            layers.push_back({units::figure(d, Kind::length), text::fixed(t.carbon->carbon[i], 2),
                              text::fixed(t.case_tempered[i], 0)});
        }
        out +=
            table({"depth " + std::string(units::unit_of(Kind::length)), "carbon %", "finished HV"},
                  layers) +
            "\nThe effective case to 550 HV is " + units::show(t.effective_case, Kind::length) +
            ", and the carburizing gas oxidizes the grain boundaries " +
            text::fixed(t.oxidation * 1e6, 0) + " um deep.\n\n";
    }

    if (t.nitrided) {
        const nitride::Result& nr = *t.nitrided;
        out += "## The nitrided case\n\n";
        out += table({"at the surface", "compound layer um",
                      "diffusion zone " + std::string(units::unit_of(Kind::length)), "surface HV"},
                     {{std::string(nitride::label(nr.surface)), text::fixed(nr.compound * 1e6, 0),
                       units::figure(nr.diffusion, Kind::length), text::fixed(nr.surface_hv, 0)}}) +
               "\n";
    }
    if (job.austemper) {
        out += "The part is austempered " + units::duration(job.austemper->seconds) + " at " +
               temp(job.austemper->celsius) + " and finishes as lower bainite.\n\n";
    }
    std::vector<std::vector<std::string>> asked;
    if (job.surface) {
        asked.push_back({"surface", job.surface->str()});
    }
    if (job.core) {
        asked.push_back({"core", job.core->str()});
    }
    if (job.case_depth) {
        asked.push_back({job.nitride ? "diffusion zone" : "effective case", job.case_depth->str()});
    }
    if (job.grain_at_least) {
        asked.push_back({"grain", "ASTM " + text::fixed(*job.grain_at_least, 1) + " or finer"});
    }
    if (job.retained_at_most) {
        asked.push_back(
            {"retained austenite", "at most " + text::fixed(100 * *job.retained_at_most, 0) + "%"});
    }
    if (!asked.empty()) {
        out += "## What the job asks\n\n" + table({"of", "asked"}, asked) + "\n";
    }

    out += "## Findings\n\n";
    if (t.findings.empty()) {
        out += "Nothing was found.\n";
    }
    for (const std::string& f : t.findings) {
        out += "- " + f + "\n";
    }
    if (!t.suggestion.empty()) {
        out += "\n## To put it right\n\n" + t.suggestion + ".\n";
    }
    out += "\n---\nWorked by quenchworks " + std::string(version) + ".\n";
    return out;
}

}  // namespace qw
