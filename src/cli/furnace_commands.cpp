#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/furnace.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {

using units::Kind;

int heatup_command(Args& args, Streams& io) {
    std::string shape_word = text::lower(args.option("shape").value_or("round"));
    auto size = args.quantity("size", Kind::length);
    auto at = args.quantity("at", Kind::temperature);
    double from = args.quantity("from", Kind::temperature).value_or(20);
    double emissivity = args.number("emissivity").value_or(0.8);
    double convection = args.quantity("convection", Kind::coefficient).value_or(15);
    auto length = args.quantity("length", Kind::length);
    int count = args.whole("count", 1, 100000).value_or(1);
    args.finish(0, 0);
    if (!size || !at) {
        throw UsageError("give the part's --size and the furnace's temperature --at");
    }
    cooling::Shape shape;
    if (shape_word == "round" || shape_word == "bar") {
        shape = cooling::Shape::round;
    } else if (shape_word == "plate") {
        shape = cooling::Shape::plate;
    } else {
        throw UsageError("--shape is round or plate, not " + shape_word);
    }
    furnace::HeatUp h = furnace::heat_up(shape, *size, *at, from, emissivity, convection);
    io.out << "a " << units::show(*size, Kind::length) << " " << cooling::label(shape)
           << (shape == cooling::Shape::round ? " bar" : "") << " into a furnace at "
           << units::show(*at, Kind::temperature) << " from "
           << units::show(from, Kind::temperature) << "\n\n";
    text::Table t({"", "time"});
    t.row({"surface within 10 degrees", units::duration(h.surface)});
    t.row({"centre within 10 degrees", units::duration(h.centre)});
    t.row({"soak once the surface is there", units::duration(h.soak)});
    t.row({"in the furnace in all", units::duration(h.total)});
    io.out << t.str();
    if (length) {
        double each = furnace::mass(shape, *size,
                                    shape == cooling::Shape::round ? *length : *length * *length);
        double load = each * count;
        double joules =
            load * (furnace::heat_per_kilogram(from, *at) + furnace::transformation_heat);
        io.out << "\n"
               << count << " part" << (count == 1 ? "" : "s") << " of "
               << units::show(each, Kind::mass) << ", " << units::show(load, Kind::mass)
               << " in all, take " << text::fixed(joules / 3.6e6, 1)
               << " kWh into the steel alone\n";
    }
    return ok;
}

}  // namespace qw::cli
