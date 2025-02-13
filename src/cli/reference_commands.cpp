#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/text.hpp"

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

}  // namespace qw::cli
