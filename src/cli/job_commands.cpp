#include <cmath>
#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/nitride.hpp"
#include "quenchworks/planner.hpp"
#include "quenchworks/report.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/treat.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {
namespace {

using units::Kind;

void print_case(const Treated& t, std::ostream& out) {
    text::Table table(
        {"case " + std::string(units::unit_of(Kind::length)), "C %", "quenched HV", "final HV"});
    const carburize::CaseHardness& h = *t.case_quenched;
    double last = -1;
    for (std::size_t i = 0; i < h.depths.size(); ++i) {
        // a row every tenth of a millimetre or so, to where the case meets the core
        if (h.depths[i] - last < 0.0001 - 1e-12 && i + 1 < h.depths.size()) {
            continue;
        }
        if (h.depths[i] > 2.5 * std::max(t.effective_case, 0.0005)) {
            break;
        }
        last = h.depths[i];
        table.row({units::figure(h.depths[i], Kind::length), text::fixed(t.carbon->carbon[i], 2),
                   text::fixed(h.hv[i], 0), text::fixed(t.case_tempered[i], 0)});
    }
    out << table.str() << "\neffective case to 550 HV "
        << units::show(t.effective_case, Kind::length) << "; surface carbon "
        << text::fixed(t.carbon->surface(), 2) << "%; grain boundaries oxidized "
        << text::fixed(t.oxidation * 1e6, 0) << " um deep\n\n";
}

std::string describe_job(const Job& job) {
    std::string out;
    for (std::size_t i = 0; i < job.carburize.size(); ++i) {
        const CaseStage& c = job.carburize[i];
        out += (i == 0 ? "carburize " : ", ") + units::duration(c.seconds) + " at " +
               units::show(c.celsius, Kind::temperature) +
               (c.potential > 0 ? " at " + text::fixed(c.potential, 2) + "% C" : " with no gas");
    }
    if (!out.empty()) {
        out += "; ";
    }
    out += "austenitize " + units::show(job.austenitize, Kind::temperature) + " for " +
           units::duration(job.soak) + "; quench " + job.quench.str();
    if (job.cold) {
        out += "; cold " + units::show(*job.cold, Kind::temperature);
    }
    for (std::size_t i = 0; i < job.tempers.size(); ++i) {
        out += (i == 0 ? "; temper " : ", ") + units::duration(job.tempers[i].seconds) + " at " +
               units::show(job.tempers[i].celsius, Kind::temperature);
    }
    if (job.nitride) {
        out += "; nitride " + units::duration(job.nitride->seconds) + " at " +
               units::show(job.nitride->celsius, Kind::temperature) + ", KN " +
               text::fixed(job.nitride->kn, 2);
    }
    return out;
}

// one line for each job: its final surface and core, and how many findings
// a document with a summary of each job: its final surface and core and what was found
int check_several_json(const std::vector<std::string>& paths, Streams& io) {
    json::Value v = document("check");
    json::Value list = json::Value::array();
    int status = ok;
    for (const std::string& path : paths) {
        Job job = load_job(path);
        Treated t = treat(job);
        json::Value o = json::Value::object();
        o.put("job", job.name).put("file", path).put("surface_hv", t.surface());
        o.put("centre_hv", t.centre());
        json::Value found = json::Value::array();
        for (const std::string& f : t.findings) {
            found.add(f);
        }
        o.put("findings", found);
        list.add(o);
        if (!t.findings.empty()) {
            status = findings;
        }
    }
    v.put("jobs", list);
    io.out << v.str();
    return status;
}

int check_several(const std::vector<std::string>& paths, Streams& io) {
    text::Table table({"job", "surface HRC", "core HRC", "findings"});
    std::vector<std::string> notes;
    int status = ok;
    for (const std::string& path : paths) {
        Job job = load_job(path);
        Treated t = treat(job);
        table.row({job.name, hardness::hrc_text(t.surface()), hardness::hrc_text(t.centre()),
                   std::to_string(t.findings.size())});
        for (const std::string& f : t.findings) {
            notes.push_back(job.name + ": " + f);
        }
        if (!t.findings.empty()) {
            status = findings;
        }
    }
    io.out << table.str();
    if (!notes.empty()) {
        io.out << "\n";
        for (const std::string& n : notes) {
            io.out << "- " << n << "\n";
        }
    }
    return status;
}

}  // namespace

int check_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    bool spreading = args.flag("spread");
    std::vector<std::string> words = args.finish(1, 64);
    if (words.size() > 1) {
        return as_json ? check_several_json(words, io) : check_several(words, io);
    }
    Job job = load_job(words[0]);
    Treated t = treat(job);
    std::string steel = job.grade.empty() ? "an analysis of " + job.composition.str()
                                          : job.grade + " " + job.composition.str();
    if (as_json) {
        json::Value v = document("check");
        v.put("job", job.name).put("steel", job.grade).put("analysis", analysis(job.composition));
        v.put("size_m", job.size).put("grain_astm", t.grain).put("ms_c", t.martensite.ms);
        v.put("retained_austenite",
              job.cold ? t.martensite.retained_after_cold() : t.martensite.retained());
        v.put("parameter", t.parameter);
        v.put("entering_c", t.entering);
        v.put("method", job.kinetics ? "kinetics" : "lamont");
        v.put("cracking_risk", std::string(distortion::label(t.cracking.risk)));
        v.put("growth", t.growth);
        json::Value points = json::Value::array();
        for (std::size_t i = 0; i < t.tempered.size(); ++i) {
            json::Value p = json::Value::object();
            p.put("depth_m", t.quenched.points[i].depth)
                .put("quenched_hrc", t.quenched.points[i].hrc)
                .put("final_hv", t.tempered[i]);
            points.add(p);
        }
        v.put("points", points);
        json::Value found = json::Value::array();
        for (const std::string& f : t.findings) {
            found.add(f);
        }
        if (t.carbon) {
            json::Value layers = json::Value::array();
            for (std::size_t i = 0; i < t.case_tempered.size(); ++i) {
                json::Value l = json::Value::object();
                l.put("depth_m", t.carbon->depths[i])
                    .put("carbon_pct", t.carbon->carbon[i])
                    .put("quenched_hv", t.case_quenched->hv[i])
                    .put("final_hv", t.case_tempered[i]);
                layers.add(l);
            }
            v.put("case", layers).put("effective_case_m", t.effective_case);
            v.put("oxidation_m", t.oxidation);
        }
        v.put("findings", found);
        if (!t.suggestion.empty()) {
            v.put("suggestion", t.suggestion);
        }
        io.out << v.str();
        return t.findings.empty() ? ok : findings;
    }
    io.out << job.name << "\n"
           << steel << ", a " << units::show(job.size, Kind::length) << " "
           << cooling::label(job.shape) << (job.shape == cooling::Shape::round ? " bar" : "")
           << "\n"
           << describe_job(job) << "\n\n";
    std::vector<std::string> head{"depth " + std::string(units::unit_of(Kind::length)),
                                  "quenched HRC",
                                  job.tempers.empty() ? "final HRC" : "tempered HRC"};
    if (job.kinetics) {
        head.push_back("martensite %");
    }
    text::Table table(head);
    for (std::size_t i = 0; i < t.tempered.size(); ++i) {
        const ProfilePoint& p = t.quenched.points[i];
        std::vector<std::string> row{units::figure(p.depth, Kind::length),
                                     p.hrc < 20 ? "<20" : text::fixed(p.hrc, 1),
                                     hardness::hrc_text(t.tempered[i])};
        if (job.kinetics) {
            row.push_back(text::fixed(100 * p.martensite, 0));
        }
        table.row(row);
    }
    io.out << table.str() << "\n";
    if (job.kinetics) {
        io.out << "hardness from the transformation kinetics and Maynier's formulas\n\n";
    }
    if (t.carbon) {
        print_case(t, io.out);
    }
    if (t.nitrided) {
        io.out << "nitrided: " << nitride::label(t.nitrided->surface) << " at the surface, "
               << text::fixed(t.nitrided->compound * 1e6, 0)
               << " um compound layer, diffusion zone "
               << units::show(t.nitrided->diffusion, Kind::length) << ", surface "
               << text::fixed(t.nitrided->surface_hv, 0) << " HV\n\n";
    }
    double retained = job.cold ? t.martensite.retained_after_cold() : t.martensite.retained();
    io.out << "grain ASTM " << text::fixed(t.grain, 1) << " at the quench; Ms "
           << units::show(t.martensite.ms, Kind::temperature) << "; "
           << text::fixed(100 * retained, 0) << "% austenite retained\n";
    if (job.delay > 0) {
        io.out << "the surface enters the quench at " << units::show(t.entering, Kind::temperature)
               << " after " << units::duration(job.delay) << " in the air\n";
    }
    io.out << "quench cracking risk " << distortion::label(t.cracking.risk) << "; grows "
           << text::fixed(100 * t.growth, 3) << "%, "
           << text::fixed(units::express(t.growth * job.size, "mm", Kind::length) * 1000, 0)
           << " um on its " << units::show(job.size, Kind::length) << "\n";
    if (spreading) {
        Spread sp = spread(job);
        text::Table st({"heat", "surface HRC", "core HRC"});
        st.row(
            {"leanest", hardness::hrc_text(sp.lean_surface), hardness::hrc_text(sp.lean_centre)});
        st.row({"as given", hardness::hrc_text(t.surface()), hardness::hrc_text(t.centre())});
        st.row(
            {"richest", hardness::hrc_text(sp.rich_surface), hardness::hrc_text(sp.rich_centre)});
        io.out << "\nfrom heat to heat of " << job.grade << ":\n" << st.str();
        bool lean_short = (job.surface && !job.surface->met(sp.lean_surface)) ||
                          (job.core && !job.core->met(sp.lean_centre));
        bool rich_short = (job.surface && !job.surface->met(sp.rich_surface)) ||
                          (job.core && !job.core->met(sp.rich_centre));
        if (lean_short || rich_short) {
            t.findings.push_back(std::string("the ") + (lean_short ? "leanest" : "richest") +
                                 " heat the grade allows falls outside what the job asks; "
                                 "order the steel to a narrower band");
        }
        io.out << "\n";
    }
    if (t.findings.empty()) {
        io.out << "nothing found\n";
        return ok;
    }
    io.out << "\n";
    for (const std::string& f : t.findings) {
        io.out << "- " << f << "\n";
    }
    if (!t.suggestion.empty()) {
        io.out << "\nto put it right: " << t.suggestion << "\n";
    }
    return findings;
}

int report_command(Args& args, Streams& io) {
    auto path = args.option("out");
    std::vector<std::string> words = args.finish(1, 1);
    Job job = load_job(words[0]);
    Treated t = treat(job);
    std::string text = report(job, t);
    if (path) {
        save(*path, text);
        io.out << "wrote " << *path << "\n";
    } else {
        io.out << text;
    }
    return t.findings.empty() ? ok : findings;
}

int batch_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    std::vector<std::string> words = args.finish(2, 32);
    std::vector<Job> jobs;
    for (const std::string& w : words) {
        jobs.push_back(load_job(w));
    }
    text::Table t({"job", "austenitize " + std::string(units::unit_of(Kind::temperature)),
                   "section " + std::string(units::unit_of(Kind::length)), "quench", "tempers"});
    double lowest = 1e9;
    double highest = -1e9;
    double thickest = 0;
    for (const Job& j : jobs) {
        std::string tempers;
        for (const Temper& tp : j.tempers) {
            tempers += (tempers.empty() ? "" : ", ") + units::figure(tp.celsius, Kind::temperature);
        }
        t.row({j.name, units::figure(j.austenitize, Kind::temperature),
               units::figure(j.size, Kind::length), j.quench.str(), tempers});
        lowest = std::min(lowest, j.austenitize);
        highest = std::max(highest, j.austenitize);
        thickest = std::max(thickest, j.size);
    }
    io.out << t.str() << "\n";
    std::vector<std::string> found;
    if (highest - lowest > 10) {
        found.push_back("the austenitizing temperatures run from " +
                        units::show(lowest, Kind::temperature) + " to " +
                        units::show(highest, Kind::temperature) +
                        "; one furnace holds one setpoint, within 10 degrees");
    }
    const Job& first = jobs.front();
    for (const Job& j : jobs) {
        if (j.quench.medium != first.quench.medium ||
            j.quench.agitation != first.quench.agitation) {
            found.push_back(j.name + " is quenched in " + j.quench.str() + ", not " +
                            first.quench.str() + " as " + first.name + " is");
        }
        if (j.carburize.empty() != first.carburize.empty()) {
            found.push_back(j.name +
                            (j.carburize.empty() ? " is not carburized" : " is carburized") +
                            " and " + first.name + (first.carburize.empty() ? " is not" : " is"));
        }
        if (!j.tempers.empty() && !first.tempers.empty() &&
            std::abs(j.tempers.front().celsius - first.tempers.front().celsius) > 10) {
            found.push_back(j.name + " is tempered at " +
                            units::show(j.tempers.front().celsius, Kind::temperature) + " and " +
                            first.name + " at " +
                            units::show(first.tempers.front().celsius, Kind::temperature) +
                            "; they part company after the quench");
        }
    }
    io.out << "soak the load " << units::duration(soak_for(thickest)) << ", for its heaviest "
           << "section, " << units::show(thickest, Kind::length) << "\n";
    if (as_json) {
        json::Value v = document("batch");
        json::Value names = json::Value::array();
        for (const Job& job : jobs) {
            names.add(job.name);
        }
        v.put("jobs", names).put("soak_s", soak_for(thickest)).put("share", found.empty());
        json::Value why = json::Value::array();
        for (const std::string& f : found) {
            why.add(f);
        }
        v.put("findings", why);
        io.out << v.str();
        return found.empty() ? ok : findings;
    }
    if (found.empty()) {
        io.out << "the jobs can share a load\n";
        return ok;
    }
    io.out << "\n";
    for (const std::string& f : found) {
        io.out << "- " << f << "\n";
    }
    return findings;
}

int plan_command(Args& args, Streams& io) {
    cooling::Shape shape = shape_option(args);
    auto size = args.quantity("size", Kind::length);
    auto surface = args.option("surface");
    auto core = args.option("core");
    auto path = args.option("out");
    std::vector<std::string> words = args.finish(1, 1);
    if (!size || !surface) {
        throw UsageError("give the part's --size and the --surface hardness wanted");
    }
    Requirement s = parse_requirement(*surface);
    std::optional<Requirement> c;
    if (core) {
        c = parse_requirement(*core);
    }
    auto choice = planner::choose(words[0], shape, *size, s, c);
    if (!choice) {
        io.out << "no quench from still air to brine brings " << words[0] << " to " << s.str()
               << (c ? " with a core of " + c->str() : std::string()) << " in a "
               << units::show(*size, Kind::length) << " section\n";
        return findings;
    }
    std::string text = planner::write(choice->job);
    if (path) {
        save(*path, text);
        io.out << "wrote " << *path << "\n";
    } else {
        io.out << text;
    }
    io.out << (path ? "" : "\n") << "; the surface comes to "
           << hardness::hrc_text(choice->surface, "under 20") << " HRC and the core to "
           << hardness::hrc_text(choice->centre, "under 20") << " HRC\n";
    return ok;
}

int traveler_command(Args& args, Streams& io) {
    std::vector<std::string> words = args.finish(1, 1);
    Job job = load_job(words[0]);
    Treated t = treat(job);
    int n = 0;
    auto step = [&](const std::string& what) { io.out << "[ ] " << ++n << ". " << what << "\n"; };
    io.out << "traveler: " << job.name << "\n\n";
    step("receive the steel" +
         (job.grade.empty() ? std::string(" to the analysis on the job") : " as " + job.grade) +
         " and file its mill certificate");
    step("load the parts, " + units::show(job.size, Kind::length) + " " +
         std::string(cooling::label(job.shape)) + ", with room between for the quench");
    for (const CaseStage& c : job.carburize) {
        step("carburize " + units::duration(c.seconds) + " at " +
             units::show(c.celsius, Kind::temperature) +
             (c.potential > 0 ? " at " + text::fixed(c.potential, 2) + "% carbon potential"
                              : " with no gas"));
    }
    step("austenitize at " + units::show(job.austenitize, Kind::temperature) + ", soak " +
         units::duration(job.soak) + " once the parts are at temperature");
    step("quench in " + job.quench.str() +
         (job.delay > 0 ? " within " + units::duration(job.delay) + " of the furnace door"
                        : std::string()));
    if (job.austemper) {
        step("hold in the salt " + units::duration(job.austemper->seconds) + " at " +
             units::show(job.austemper->celsius, Kind::temperature) + ", then cool in air");
    }
    if (job.cold) {
        step("cold treat at " + units::show(*job.cold, Kind::temperature) +
             " as soon as the parts are at room temperature");
    }
    for (std::size_t i = 0; i < job.tempers.size(); ++i) {
        step("temper " + units::duration(job.tempers[i].seconds) + " at " +
             units::show(job.tempers[i].celsius, Kind::temperature) +
             (i == 0 ? ", within two hours of the quench" : std::string()));
    }
    if (job.nitride) {
        step("nitride " + units::duration(job.nitride->seconds) + " at " +
             units::show(job.nitride->celsius, Kind::temperature) + ", KN " +
             text::fixed(job.nitride->kn, 2));
    }
    if (job.surface) {
        step("check the surface hardness, " + job.surface->str() + "; expect about " +
             hardness::hrc_text(t.surface(), "under 20") + " HRC");
    }
    if (job.core) {
        step("check the core hardness on a test piece, " + job.core->str());
    }
    if (job.case_depth) {
        step("section a test piece and read a microhardness traverse for the case, " +
             job.case_depth->str());
    }
    step("sign off and file the furnace charts with the job");
    if (!t.findings.empty()) {
        io.out << "\nbefore running it:\n";
        for (const std::string& f : t.findings) {
            io.out << "- " << f << "\n";
        }
        return findings;
    }
    return ok;
}

}  // namespace qw::cli
