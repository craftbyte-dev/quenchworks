#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/nitride.hpp"
#include "quenchworks/report.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/treat.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {
namespace {

using units::Kind;

std::string hrc_of(double hv) {
    auto v = hardness::from_vickers(hv, hardness::Scale::hrc);
    return v ? text::fixed(*v, 1) : "<20";
}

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
        << text::fixed(t.carbon->surface(), 2) << "%\n\n";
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
int check_several(const std::vector<std::string>& paths, Streams& io) {
    text::Table table({"job", "surface HRC", "core HRC", "findings"});
    std::vector<std::string> notes;
    int status = ok;
    for (const std::string& path : paths) {
        Job job = load_job(path);
        Treated t = treat(job);
        table.row(
            {job.name, hrc_of(t.surface()), hrc_of(t.centre()), std::to_string(t.findings.size())});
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
    std::vector<std::string> words = args.finish(1, 64);
    if (words.size() > 1) {
        if (as_json) {
            throw UsageError("--json takes one job at a time");
        }
        return check_several(words, io);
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
    text::Table table({"depth " + std::string(units::unit_of(Kind::length)), "quenched HRC",
                       job.tempers.empty() ? "final HRC" : "tempered HRC"});
    for (std::size_t i = 0; i < t.tempered.size(); ++i) {
        const ProfilePoint& p = t.quenched.points[i];
        table.row({units::figure(p.depth, Kind::length), p.hrc < 20 ? "<20" : text::fixed(p.hrc, 1),
                   hrc_of(t.tempered[i])});
    }
    io.out << table.str() << "\n";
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

}  // namespace qw::cli
