#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/job.hpp"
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

std::string describe_job(const Job& job) {
    std::string out = "austenitize " + units::show(job.austenitize, Kind::temperature) + " for " +
                      units::duration(job.soak) + "; quench " + job.quench.str();
    if (job.cold) {
        out += "; cold " + units::show(*job.cold, Kind::temperature);
    }
    for (std::size_t i = 0; i < job.tempers.size(); ++i) {
        out += (i == 0 ? "; temper " : ", ") + units::duration(job.tempers[i].seconds) + " at " +
               units::show(job.tempers[i].celsius, Kind::temperature);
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
        v.put("size_m", job.size).put("ms_c", t.martensite.ms);
        v.put("retained_austenite",
              job.cold ? t.martensite.retained_after_cold() : t.martensite.retained());
        v.put("parameter", t.parameter);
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
        v.put("findings", found);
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
    double retained = job.cold ? t.martensite.retained_after_cold() : t.martensite.retained();
    io.out << "Ms " << units::show(t.martensite.ms, Kind::temperature) << "; "
           << text::fixed(100 * retained, 0) << "% austenite retained\n";
    if (t.findings.empty()) {
        io.out << "nothing found\n";
        return ok;
    }
    io.out << "\n";
    for (const std::string& f : t.findings) {
        io.out << "- " << f << "\n";
    }
    return findings;
}

}  // namespace qw::cli
