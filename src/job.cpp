#include "quenchworks/job.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>

#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/ini.hpp"
#include "quenchworks/nitride.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw {
namespace {

using units::Kind;

const std::vector<std::string> sections{"job",     "steel",     "part",      "austenitize",
                                        "quench",  "temper",    "cold",      "carburize",
                                        "nitride", "austemper", "induction", "require"};

// a value of a key, read as a quantity, with the line it came from on any mistake
double quantity(const ini::Section& s, const std::string& key, Kind kind) {
    try {
        return units::parse(s.get(key), kind);
    } catch (const InputError& e) {
        throw InputError(key + ": " + e.detail(), s.line(key));
    }
}

void need(const ini::Section& s, const std::string& key) {
    if (!s.has(key)) {
        throw InputError("[" + s.name() + "] needs " + key, s.line());
    }
}

}  // namespace

std::string Requirement::str() const {
    auto shown = [&](double hv) {
        auto v = hardness::from_vickers(hv, scale);
        return text::fixed(v ? *v : hv, 0);
    };
    std::string name(hardness::name(scale));
    if (std::isinf(most)) {
        return "at least " + shown(least) + " " + name;
    }
    return shown(least) + " to " + shown(most) + " " + name;
}

std::string DepthRequirement::str() const {
    return units::figure(least, Kind::length) + " to " + units::figure(most, Kind::length) + " " +
           units::unit_of(Kind::length);
}

DepthRequirement parse_depth(std::string_view input) {
    std::string t(text::trim(input));
    std::size_t to = t.find(" to ");
    if (to != std::string::npos) {
        t.replace(to, 4, "-");
    }
    std::size_t dash = t.find('-', 1);
    if (dash == std::string::npos) {
        throw InputError("a case depth wanted is a range, as 0.8-1.2 mm, not " + t);
    }
    std::string high = t.substr(dash + 1);
    std::string low = t.substr(0, dash);
    // the unit written once after the second number serves both
    std::size_t letters = high.find_first_of("abcdefghijklmnopqrstuvwxyz");
    if (letters != std::string::npos &&
        low.find_first_of("abcdefghijklmnopqrstuvwxyz") == std::string::npos) {
        low += high.substr(letters);
    }
    DepthRequirement d{units::parse(low, Kind::length), units::parse(high, Kind::length)};
    if (!(d.least > 0 && d.most > d.least)) {
        throw InputError("a case depth runs from the shallower to the deeper, not " + t);
    }
    return d;
}

Requirement parse_requirement(std::string_view input) {
    std::string t(text::trim(input));
    // what str() writes for a least alone reads back
    if (text::lower(t).rfind("at least ", 0) == 0) {
        t = std::string(text::trim(t.substr(9)));
    }
    std::size_t letters = t.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz");
    // "to" between the numbers is a separator, not the scale
    std::size_t to = t.find(" to ");
    if (to != std::string::npos && to < letters + 1) {
        t.replace(to, 4, "-");
        letters = t.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz");
    }
    if (letters == std::string::npos) {
        throw InputError("a hardness wanted names its scale, as 28-34 HRC, not " + t);
    }
    std::string numbers(text::trim(t.substr(0, letters)));
    std::string scale(text::trim(t.substr(letters)));
    std::size_t dash = numbers.find('-', 1);
    Requirement r{};
    if (dash == std::string::npos) {
        hardness::Reading low = hardness::parse(numbers + " " + scale);
        r = {hardness::to_vickers(low), std::numeric_limits<double>::infinity(), low.scale};
    } else {
        hardness::Reading low = hardness::parse(numbers.substr(0, dash) + " " + scale);
        hardness::Reading high = hardness::parse(numbers.substr(dash + 1) + " " + scale);
        r = {hardness::to_vickers(low), hardness::to_vickers(high), low.scale};
        if (r.most <= r.least) {
            throw InputError("a hardness range runs from the softer to the harder, not " + t);
        }
    }
    return r;
}

double soak_for(double size) {
    return std::max(1800.0, 3600 * size / 0.025);
}

Job read_job(std::string_view text, const std::string& source) {
    try {
        std::vector<ini::Section> all = ini::parse(text);
        Job job{};
        job.source = source;
        bool steel = false;
        bool part = false;
        bool austenitize = false;
        bool quench = false;
        for (const ini::Section& s : all) {
            const std::string& n = s.name();
            if (std::find(sections.begin(), sections.end(), n) == sections.end()) {
                auto near = text::nearest(n, sections);
                throw InputError("no section [" + s.written() + "]" +
                                     (near ? "; did you mean [" + *near + "]?" : ""),
                                 s.line());
            }
            bool once = n != "temper" && n != "carburize";
            if (once && ((n == "steel" && steel) || (n == "part" && part) ||
                         (n == "austenitize" && austenitize) || (n == "quench" && quench))) {
                throw InputError("[" + n + "] is given twice", s.line());
            }
            if (n == "job") {
                s.only({"name"});
                job.name = s.get("name");
            } else if (n == "steel") {
                s.only({"grade", "analysis", "grain"});
                steel = true;
                if (!s.has("grade") && !s.has("analysis")) {
                    throw InputError("[steel] needs a grade or an analysis", s.line());
                }
                job.grain = 7;
                if (s.has("grade")) {
                    try {
                        const Grade& g = grade(s.get("grade"));
                        job.grade = std::string(g.name);
                        job.composition = g.nominal();
                        job.grain = g.grain;
                    } catch (const InputError& e) {
                        throw InputError(e.detail(), s.line("grade"));
                    }
                }
                if (s.has("analysis")) {
                    try {
                        job.composition = Composition::parse(s.get("analysis"));
                    } catch (const InputError& e) {
                        throw InputError("analysis: " + e.detail(), s.line("analysis"));
                    }
                }
                if (s.has("grain")) {
                    auto g = text::number(s.get("grain"));
                    if (!g || *g < 1 || *g > 12) {
                        throw InputError("grain is an ASTM grain size from 1 to 12",
                                         s.line("grain"));
                    }
                    job.grain = *g;
                }
            } else if (n == "part") {
                s.only({"shape", "size", "length", "method"});
                if (s.has("method")) {
                    std::string m = text::lower(text::trim(s.get("method")));
                    if (m != "lamont" && m != "kinetics") {
                        throw InputError("method is lamont or kinetics, not " + m,
                                         s.line("method"));
                    }
                    job.kinetics = m == "kinetics";
                }
                part = true;
                auto shape = cooling::shape_named(s.get("shape", "round"));
                if (!shape) {
                    throw InputError("shape is round or plate, not " + s.get("shape"),
                                     s.line("shape"));
                }
                job.shape = *shape;
                need(s, "size");
                job.size = quantity(s, "size", Kind::length);
                if (!(job.size > 0.001 && job.size < 1)) {
                    throw InputError("size runs from 1 mm to 1 m", s.line("size"));
                }
                job.length = s.has("length") ? quantity(s, "length", Kind::length) : 0;
            } else if (n == "austenitize") {
                s.only({"temperature", "time"});
                austenitize = true;
                need(s, "temperature");
                job.austenitize = quantity(s, "temperature", Kind::temperature);
                job.soak_given = s.has("time");
                if (job.soak_given) {
                    job.soak = quantity(s, "time", Kind::time);
                }
            } else if (n == "quench") {
                s.only({"medium", "agitation", "bath", "delay", "concentration"});
                if (s.has("delay")) {
                    job.delay = quantity(s, "delay", Kind::time);
                    if (!(job.delay >= 0 && job.delay <= 600)) {
                        throw InputError("delay runs from none to ten minutes", s.line("delay"));
                    }
                }
                quench = true;
                need(s, "medium");
                try {
                    job.quench = make_quench(s.get("medium"), s.get("agitation", "none"));
                } catch (const InputError& e) {
                    throw InputError(e.detail(), s.line("medium"));
                }
                if (s.has("bath")) {
                    job.quench.bath = quantity(s, "bath", Kind::temperature);
                }
                if (s.has("concentration")) {
                    auto c = text::number(s.get("concentration"));
                    if (!c) {
                        throw InputError("concentration is a percent", s.line("concentration"));
                    }
                    job.quench.concentration = *c;
                }
            } else if (n == "temper") {
                s.only({"temperature", "time"});
                need(s, "temperature");
                Temper t{quantity(s, "temperature", Kind::temperature),
                         s.has("time") ? quantity(s, "time", Kind::time) : 7200};
                if (!(t.seconds > 0)) {
                    throw InputError("a temper lasts some time", s.line("time"));
                }
                job.tempers.push_back(t);
            } else if (n == "carburize") {
                s.only({"temperature", "time", "potential", "ammonia"});
                need(s, "temperature");
                need(s, "time");
                need(s, "potential");
                auto c = text::number(s.get("potential"));
                if (!c || *c < 0 || *c > 2) {
                    throw InputError("potential is a carbon percent from 0 to 2",
                                     s.line("potential"));
                }
                double ammonia = 0;
                if (s.has("ammonia")) {
                    std::string a(text::trim(s.get("ammonia")));
                    if (!a.empty() && a.back() == '%') {
                        a.pop_back();
                    }
                    auto v = text::number(a);
                    if (!v || *v < 0 || *v > 15) {
                        throw InputError("ammonia is a percent of the gas from 0 to 15",
                                         s.line("ammonia"));
                    }
                    ammonia = *v;
                }
                job.carburize.push_back({quantity(s, "temperature", Kind::temperature),
                                         quantity(s, "time", Kind::time), *c, ammonia});
            } else if (n == "nitride") {
                s.only({"temperature", "time", "kn", "dissociation"});
                if (job.nitride) {
                    throw InputError("[nitride] is given twice", s.line());
                }
                need(s, "temperature");
                need(s, "time");
                if (s.has("kn") == s.has("dissociation")) {
                    throw InputError("[nitride] gives its kn or its dissociation", s.line());
                }
                double kn = 0;
                if (s.has("kn")) {
                    auto v = text::number(s.get("kn"));
                    if (!v || *v <= 0) {
                        throw InputError("kn is a nitriding potential over nothing", s.line("kn"));
                    }
                    kn = *v;
                } else {
                    auto v = text::number(s.get("dissociation"));
                    if (!v || *v <= 0 || *v >= 100) {
                        throw InputError("dissociation is a percent between 0 and 100",
                                         s.line("dissociation"));
                    }
                    kn = nitride::potential(*v / 100);
                }
                job.nitride = NitrideCycle{quantity(s, "temperature", Kind::temperature),
                                           quantity(s, "time", Kind::time), kn};
            } else if (n == "induction") {
                s.only({"frequency", "power", "depth"});
                need(s, "frequency");
                need(s, "depth");
                std::string f = text::lower(text::trim(s.get("frequency")));
                double scale = 1000;
                if (f.size() > 3 && f.compare(f.size() - 3, 3, "khz") == 0) {
                    f = f.substr(0, f.size() - 3);
                } else if (f.size() > 2 && f.compare(f.size() - 2, 2, "hz") == 0) {
                    f = f.substr(0, f.size() - 2);
                    scale = 1;
                }
                auto hz = text::number(f);
                if (!hz || *hz <= 0) {
                    throw InputError("frequency is in kHz or Hz", s.line("frequency"));
                }
                double kw = 1.0;
                if (s.has("power")) {
                    auto p = text::number(s.get("power"));
                    if (!p || *p <= 0 || *p > 10) {
                        throw InputError("power is kW/cm2 from 0 to 10", s.line("power"));
                    }
                    kw = *p;
                }
                job.induction =
                    InductionPass{*hz * scale, kw * 1e7, quantity(s, "depth", Kind::length)};
            } else if (n == "austemper") {
                s.only({"temperature", "time"});
                if (job.austemper) {
                    throw InputError("[austemper] is given twice", s.line());
                }
                need(s, "temperature");
                need(s, "time");
                job.austemper = AustemperHold{quantity(s, "temperature", Kind::temperature),
                                              quantity(s, "time", Kind::time)};
            } else if (n == "cold") {
                s.only({"temperature"});
                need(s, "temperature");
                job.cold = quantity(s, "temperature", Kind::temperature);
            } else if (n == "require") {
                s.only({"surface", "core", "case", "grain", "retained"});
                if (s.has("grain")) {
                    auto g = text::number(s.get("grain"));
                    if (!g || *g < 1 || *g > 12) {
                        throw InputError("grain is the coarsest ASTM grain size allowed, 1 to 12",
                                         s.line("grain"));
                    }
                    job.grain_at_least = *g;
                }
                if (s.has("retained")) {
                    std::string r(text::trim(s.get("retained")));
                    if (!r.empty() && r.back() == '%') {
                        r.pop_back();
                    }
                    auto v = text::number(r);
                    if (!v || *v < 0 || *v > 100) {
                        throw InputError("retained is the most austenite allowed, in percent",
                                         s.line("retained"));
                    }
                    job.retained_at_most = *v / 100;
                }
                if (s.has("case")) {
                    try {
                        job.case_depth = parse_depth(s.get("case"));
                    } catch (const InputError& e) {
                        throw InputError("case: " + e.detail(), s.line("case"));
                    }
                }
                for (const char* key : {"surface", "core"}) {
                    if (!s.has(key)) {
                        continue;
                    }
                    try {
                        Requirement r = parse_requirement(s.get(key));
                        (std::string(key) == "surface" ? job.surface : job.core) = r;
                    } catch (const InputError& e) {
                        throw InputError(std::string(key) + ": " + e.detail(), s.line(key));
                    }
                }
            }
        }
        for (auto [given, name] :
             {std::pair{steel, "steel"}, std::pair{part, "part"},
              std::pair{austenitize, "austenitize"}, std::pair{quench, "quench"}}) {
            if (!given) {
                throw InputError(std::string("a job needs a [") + name + "] section");
            }
        }
        if (job.case_depth && job.carburize.empty() && !job.nitride && !job.induction) {
            throw InputError("the job asks a case depth but has no [carburize] or [nitride]");
        }
        if (job.austemper && (!job.tempers.empty() || job.cold)) {
            throw InputError("an austempered part is bainite; it is not tempered or chilled");
        }
        if (job.nitride && !job.carburize.empty()) {
            throw InputError("a job carburizes or nitrides, not both");
        }
        if (!job.soak_given) {
            job.soak = soak_for(job.size);
        }
        if (job.name.empty()) {
            job.name = source.empty() ? "the job" : source;
        }
        return job;
    } catch (const InputError& e) {
        throw e.from(source);
    }
}

Job load_job(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw InputError("cannot read " + path);
    }
    std::ostringstream text;
    text << in.rdbuf();
    return read_job(text.str(), path);
}

}  // namespace qw
