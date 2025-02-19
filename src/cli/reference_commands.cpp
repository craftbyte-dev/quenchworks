#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/quench.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {

int hardness_command(Args& args, Streams& io) {
    std::vector<std::string> words = args.finish(1, 2);
    std::string reading = words[0];
    if (words.size() == 2) {
        reading += " " + words[1];
    }
    hardness::Reading r = hardness::parse(reading);
    double hv = hardness::to_vickers(r);
    text::Table t({"scale", "reading"});
    for (auto s : {hardness::Scale::hrc, hardness::Scale::hv, hardness::Scale::hb,
                   hardness::Scale::hra, hardness::Scale::hrb}) {
        auto v = hardness::from_vickers(hv, s);
        t.row({std::string(hardness::name(s)),
               v ? text::fixed(*v, s == hardness::Scale::hv || s == hardness::Scale::hb ? 0 : 1)
                 : "off scale"});
    }
    io.out << hardness::str(r.value, r.scale) << " is\n\n" << t.str();
    if (hv >= 200 && hv <= 650) {
        io.out << "\ntensile strength about " << text::fixed(hardness::tensile(hv) / 1e6, 0)
               << " MPa\n";
    }
    return ok;
}

int quenchants_command(Args& args, Streams& io) {
    auto how = args.option("agitation");
    args.finish(0, 0);
    if (how) {
        Agitation a = agitation(*how);
        text::Table t({"quenchant", "H per in", "h W/m2K",
                       "bath " + std::string(units::unit_of(units::Kind::temperature)),
                       "description"});
        for (const Quenchant& q : quenchants()) {
            double s = q.severity[static_cast<std::size_t>(a)];
            t.row({std::string(q.name), text::fixed(s, 2), text::fixed(coefficient(s), 0),
                   units::figure(q.bath, units::Kind::temperature), std::string(q.description)});
        }
        io.out << "Grossmann's severity with " << label(a) << " agitation\n\n" << t.str();
        return ok;
    }
    std::vector<std::string> head{"quenchant"};
    for (int i = 0; i < 6; ++i) {
        head.emplace_back(label(static_cast<Agitation>(i)));
    }
    text::Table t(head);
    for (const Quenchant& q : quenchants()) {
        std::vector<std::string> row{std::string(q.name)};
        for (double s : q.severity) {
            row.push_back(text::fixed(s, 2));
        }
        t.row(row);
    }
    io.out << "Grossmann's severity H, per inch, by agitation\n\n" << t.str();
    return ok;
}

}  // namespace qw::cli
