#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/furnace.hpp"
#include "quenchworks/quench.hpp"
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

int tank_command(Args& args, Streams& io) {
    auto load = args.quantity("load", Kind::mass);
    std::string medium = args.option("quench").value_or("oil");
    double from = args.quantity("from", Kind::temperature).value_or(845);
    auto bath = args.quantity("bath", Kind::temperature);
    auto litres = args.number("litres");
    auto rise = args.quantity("rise", Kind::difference);
    args.finish(0, 0);
    if (!load) {
        throw UsageError("give the --load quenched at once");
    }
    if (litres.has_value() == rise.has_value()) {
        throw UsageError("give the tank's --litres, or the --rise it may take");
    }
    const Quenchant& q = quenchant(medium);
    double b = bath.value_or(q.bath);
    io.out << units::show(*load, Kind::mass) << " from " << units::show(from, Kind::temperature)
           << " into " << q.name << " at " << units::show(b, Kind::temperature) << "\n";
    double up = 0;
    if (litres) {
        up = bath_rise(q, *load, from, b, *litres);
        io.out << "a tank of " << text::fixed(*litres, 0) << " litres warms by "
               << units::show(up, Kind::difference) << ", to "
               << units::show(b + up, Kind::temperature) << "\n";
    } else {
        up = *rise;
        double need = litres_for(q, *load, from, b, *rise);
        io.out << "to warm no more than " << units::show(*rise, Kind::difference)
               << " the tank holds " << text::fixed(need, 0) << " litres, "
               << text::fixed(need / *load, 1) << " litres a kilogram of load\n";
    }
    if (b + up > q.hottest) {
        io.out << "\nthe bath ends over the " << units::show(q.hottest, Kind::temperature)
               << " it may run at; a bigger tank, a smaller load or a cooler is wanted\n";
        return findings;
    }
    return ok;
}

}  // namespace qw::cli
