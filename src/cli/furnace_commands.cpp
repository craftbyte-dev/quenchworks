#include <cmath>
#include <string>

#include "commands.hpp"
#include "quenchworks/basket.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/csv.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/furnace.hpp"
#include "quenchworks/purge.hpp"
#include "quenchworks/quench.hpp"
#include "quenchworks/survey.hpp"
#include "quenchworks/svg.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {

using units::Kind;

int heatup_command(Args& args, Streams& io) {
    cooling::Shape shape = shape_option(args);
    auto size = args.quantity("size", Kind::length);
    auto at = args.quantity("at", Kind::temperature);
    double from = args.quantity("from", Kind::temperature).value_or(20);
    double emissivity = args.number("emissivity").value_or(0.8);
    double convection = args.quantity("convection", Kind::coefficient).value_or(15);
    auto length = args.quantity("length", Kind::length);
    int count = args.whole("count", 1, 100000).value_or(1);
    auto power = args.quantity("power", Kind::power);
    auto price = args.number("price");
    bool as_json = args.flag("json");
    auto drawing = args.option("svg");
    args.finish(0, 0);
    if (!size || !at) {
        throw UsageError("give the part's --size and the furnace's temperature --at");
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
    double each = 0;
    double load = 0;
    double joules = 0;
    if (length) {
        each = furnace::mass(shape, *size,
                             shape == cooling::Shape::round ? *length : *length * *length);
        load = each * count;
        joules = load * (furnace::heat_per_kilogram(from, *at) + furnace::transformation_heat);
    }
    double by_power = power && length ? furnace::power_limited(joules, *power) : 0;
    if (drawing) {
        svg::Chart c;
        c.title = "a " + units::show(*size, Kind::length) + " " +
                  std::string(cooling::label(shape)) + " into a furnace at " +
                  units::show(*at, Kind::temperature);
        c.x_label = "minutes";
        c.y_label = std::string("temperature, ") + units::unit_of(Kind::temperature);
        svg::Series surface{"surface", {}, {}, "#b0413e"};
        svg::Series centre{"centre", {}, {}, "#1f6f8b"};
        for (std::size_t m = 0; m < h.run.times.size(); ++m) {
            double minutes = h.run.times[m] / 60;
            surface.x.push_back(minutes);
            surface.y.push_back(units::express(h.run.temps[m][h.run.surface()],
                                               units::unit_of(Kind::temperature),
                                               Kind::temperature));
            centre.x.push_back(minutes);
            centre.y.push_back(units::express(h.run.temps[m][h.run.centre()],
                                              units::unit_of(Kind::temperature),
                                              Kind::temperature));
        }
        c.series = {surface, centre};
        c.x_min = 0;
        c.y_min = 0;
        c.y_max = units::express(*at + 30, units::unit_of(Kind::temperature), Kind::temperature);
        c.levels.push_back(
            {units::express(*at, units::unit_of(Kind::temperature), Kind::temperature), "furnace"});
        save(*drawing, c.str());
    }
    if (as_json) {
        json::Value v = document("heatup");
        v.put("size_m", *size).put("shape", std::string(cooling::label(shape))).put("at_c", *at);
        v.put("surface_s", h.surface).put("centre_s", h.centre).put("soak_s", h.soak);
        v.put("total_s", h.total);
        if (length) {
            v.put("load_kg", load).put("energy_j", joules);
        }
        if (by_power > 0) {
            v.put("power_limited_s", by_power);
        }
        // the curves, about forty points along them so the document stays short
        json::Value curve = json::Value::array();
        std::size_t every = std::max<std::size_t>(h.run.times.size() / 40, 1);
        for (std::size_t m = 0; m < h.run.times.size(); m += every) {
            json::Value o = json::Value::object();
            o.put("seconds", h.run.times[m]);
            o.put("surface_c", h.run.temps[m][h.run.surface()]);
            o.put("centre_c", h.run.temps[m][h.run.centre()]);
            curve.add(o);
        }
        v.put("curve", curve);
        io.out << v.str();
        return ok;
    }
    io.out << t.str();
    if (length) {
        io.out << "\n"
               << count << " part" << (count == 1 ? "" : "s") << " of "
               << units::show(each, Kind::mass) << ", " << units::show(load, Kind::mass)
               << " in all, take " << text::fixed(joules / 3.6e6, 1)
               << " kWh into the steel alone\n";
        if (power) {
            io.out << "a " << units::show(*power, Kind::power) << " furnace, six tenths of it "
                   << "reaching the work, needs " << units::duration(by_power)
                   << " to put that in; "
                   << (by_power > h.centre ? "its power, not the steel, sets the heat up"
                                           : "the steel, not its power, sets the heat up")
                   << "\n";
        }
        if (price) {
            io.out << "at " << text::fixed(*price, 2) << " a kWh and six tenths reaching the work, "
                   << text::fixed(joules / 3.6e6 / 0.6 * *price, 2) << " for the heat\n";
        }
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
    auto per_hour = args.number("loads-per-hour");
    auto cooler = args.quantity("cooler", Kind::power);
    bool as_json = args.flag("json");
    args.finish(0, 0);
    if (!load) {
        throw UsageError("give the --load quenched at once");
    }
    if (per_hour && !(*per_hour > 0 && *per_hour <= 60)) {
        throw UsageError("--loads-per-hour runs from more than none to 60");
    }
    if (litres.has_value() == rise.has_value()) {
        throw UsageError("give the tank's --litres, or the --rise it may take");
    }
    const Quenchant& q = quenchant(medium);
    double b = bath.value_or(q.bath);
    if (as_json) {
        json::Value v = document("tank");
        v.put("load_kg", *load).put("quench", std::string(q.name)).put("from_c", from);
        v.put("bath_c", b).put("hottest_c", q.hottest);
        double up = litres ? bath_rise(q, *load, from, b, *litres) : *rise;
        v.put("litres", litres ? *litres : litres_for(q, *load, from, b, *rise));
        v.put("rise_k", up).put("ends_c", b + up);
        if (per_hour) {
            double brought = *load * furnace::heat_per_kilogram(b, from) * *per_hour / 3600;
            v.put("loads_per_hour", *per_hour).put("heat_w", brought);
            v.put("cooler_w", cooler.value_or(0.0));
        }
        io.out << v.str();
        bool too_hot = b + up > q.hottest;
        bool behind =
            per_hour &&
            cooler.value_or(0.0) < *load * furnace::heat_per_kilogram(b, from) * *per_hour / 3600;
        return too_hot || behind ? findings : ok;
    }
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
    int status = ok;
    if (b + up > q.hottest) {
        io.out << "\nthe bath ends over the " << units::show(q.hottest, Kind::temperature)
               << " it may run at; a bigger tank, a smaller load or a cooler is wanted\n";
        status = findings;
    }
    if (per_hour) {
        // the heat the loads bring in an hour, against what the cooler takes out
        double each = *load * furnace::heat_per_kilogram(b, from);
        double brought = each * *per_hour / 3600;
        io.out << "\n"
               << text::fixed(*per_hour, 1) << " loads an hour bring "
               << units::show(brought, Kind::power) << " into the bath on average\n";
        double taken = cooler.value_or(0);
        if (taken >= brought) {
            io.out << "a cooler of " << units::show(taken, Kind::power)
                   << " keeps up, bringing the bath back between loads\n";
        } else {
            double litres_now = litres ? *litres : litres_for(q, *load, from, b, up);
            double per_degree = litres_now / 1000 * q.density * q.specific_heat;
            double climb = (brought - taken) * 3600 / per_degree;
            io.out << "the cooler is short by " << units::show(brought - taken, Kind::power)
                   << "; the bath climbs " << units::show(climb, Kind::difference)
                   << " an hour until it is stopped\n";
            status = findings;
        }
    }
    return status;
}

int survey_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    auto setpoint = args.quantity("setpoint", Kind::temperature);
    double from = args.number("from").value_or(0);
    auto wanted = args.whole("class", 1, 6);
    std::vector<std::string> words = args.finish(1, 1);
    if (!setpoint) {
        throw UsageError("give the furnace's --setpoint");
    }
    csv::Table table = csv::load(words[0]);
    // the readings are in the units being shown
    bool us = units::shown() == units::System::us;
    survey::Result r = survey::evaluate(
        table, us ? units::express(*setpoint, "F", Kind::temperature) : *setpoint, from);
    double scale = us ? 5.0 / 9.0 : 1.0;
    std::string unit = units::unit_of(Kind::temperature);
    // the classes' tolerances are in kelvin; in Fahrenheit the deviations are scaled to compare
    double worst = std::max(r.hot - r.setpoint, r.setpoint - r.cold) * scale;
    int achieved = 0;
    for (const survey::FurnaceClass& c : survey::classes()) {
        if (worst <= c.uniformity + 1e-9) {
            achieved = c.number;
            break;
        }
    }
    if (as_json) {
        auto celsius = [us](double t) { return us ? (t - 32) * 5 / 9 : t; };
        json::Value v = document("survey");
        v.put("setpoint_c", *setpoint).put("from_minute", from);
        v.put("readings", static_cast<int>(r.readings));
        json::Value sensors = json::Value::array();
        for (const survey::Sensor& sn : r.sensors) {
            json::Value o = json::Value::object();
            o.put("sensor", sn.name)
                .put("least_c", celsius(sn.least))
                .put("most_c", celsius(sn.most));
            sensors.add(o);
        }
        v.put("sensors", sensors);
        v.put("hottest_c", celsius(r.hot)).put("hottest_sensor", r.hot_sensor);
        v.put("coldest_c", celsius(r.cold)).put("coldest_sensor", r.cold_sensor);
        v.put("worst_deviation_k", worst).put("class", achieved);
        json::Value found = json::Value::array();
        if (achieved == 0) {
            found.add("the furnace meets no AMS 2750 class");
        } else if (wanted && achieved > *wanted) {
            found.add("it does not meet class " + std::to_string(*wanted));
        }
        bool short_of = achieved == 0 || (wanted && achieved > *wanted);
        v.put("findings", found);
        io.out << v.str();
        return short_of ? findings : ok;
    }
    io.out << "survey at " << units::show(*setpoint, Kind::temperature) << ", " << r.readings
           << " readings from minute " << text::fixed(from, 0) << "\n\n";
    text::Table t({"sensor", "least " + unit, "most " + unit});
    for (const survey::Sensor& sn : r.sensors) {
        t.row({sn.name, text::fixed(sn.least, 1), text::fixed(sn.most, 1)});
    }
    io.out << t.str() << "\n";
    io.out << "hottest " << text::fixed(r.hot, 1) << " " << unit << " at " << r.hot_sensor
           << ", coldest " << text::fixed(r.cold, 1) << " " << unit << " at " << r.cold_sensor
           << "\n";
    if (achieved == 0) {
        io.out << "the furnace meets no AMS 2750 class\n";
        return findings;
    }
    io.out << "the furnace meets AMS 2750 class " << achieved << ", plus or minus "
           << units::show(survey::furnace_class(achieved).uniformity, Kind::difference) << "\n";
    if (wanted && achieved > *wanted) {
        io.out << "it does not meet class " << *wanted << ", plus or minus "
               << units::show(survey::furnace_class(*wanted).uniformity, Kind::difference) << "\n";
        return findings;
    }
    return ok;
}

int sat_command(Args& args, Streams& io) {
    auto control = args.number("control");
    auto test = args.number("test");
    double control_fix = args.number("control-correction").value_or(0);
    double test_fix = args.number("test-correction").value_or(0);
    auto wanted = args.whole("class", 1, 6);
    args.finish(0, 0);
    if (!control || !test) {
        throw UsageError("give the --control instrument's reading and the --test instrument's");
    }
    bool us = units::shown() == units::System::us;
    // the readings are in the units being shown; the classes are in kelvin
    double scale = us ? 5.0 / 9.0 : 1.0;
    survey::Accuracy a{*control * scale, control_fix * scale, *test * scale, test_fix * scale};
    std::string unit = units::unit_of(Kind::temperature);
    io.out << "control " << text::fixed(*control + control_fix, 1) << " " << unit
           << " corrected, test " << text::fixed(*test + test_fix, 1) << " " << unit
           << " corrected: the system reads " << text::fixed(std::abs(a.difference()) / scale, 1)
           << " " << unit << " " << (a.difference() >= 0 ? "high" : "low") << "\n";
    int achieved = survey::accuracy_class(a);
    if (achieved == 0) {
        io.out << "it is outside every AMS 2750 class's system accuracy\n";
        return findings;
    }
    io.out << "good for AMS 2750 class " << achieved << ", plus or minus "
           << text::fixed(survey::furnace_class(achieved).accuracy / scale, 1) << " " << unit
           << "\n";
    if (wanted && achieved > *wanted) {
        io.out << "not good enough for class " << *wanted
               << "; recalibrate or replace the control "
                  "sensor\n";
        return findings;
    }
    return ok;
}

namespace {

// a volume in cubic metres, or a flow in cubic metres an hour, as "2.5 m3" or "20 m3/h"
double cubic(const std::string& word, bool per_hour) {
    std::string t = text::lower(word);
    for (const char* unit : {"m3/h", "m3"}) {
        std::string u(unit);
        if (t.size() > u.size() && t.compare(t.size() - u.size(), u.size(), u) == 0) {
            t = t.substr(0, t.size() - u.size());
            break;
        }
    }
    auto v = text::number(t);
    if (!v || !(*v > 0)) {
        throw UsageError(std::string(per_hour ? "a flow is m3/h" : "a volume is m3") + ", not " +
                         word);
    }
    return per_hour ? *v / 3600 : *v;
}

}  // namespace

int purge_command(Args& args, Streams& io) {
    auto volume = args.option("volume");
    auto flow = args.option("flow");
    double from = args.number("from").value_or(21) / 100;
    double to = args.number("to").value_or(1) / 100;
    auto at = args.quantity("at", Kind::temperature);
    args.finish(0, 0);
    if (!volume || !flow) {
        throw UsageError("give the chamber's --volume and the purge's --flow");
    }
    double v = cubic(*volume, false);
    double q = cubic(*flow, true);
    double t = purge::time_to(v, q, from, to);
    io.out << "a " << text::fixed(v, 2) << " m3 chamber purged at " << text::fixed(q * 3600, 1)
           << " m3/h from " << text::fixed(100 * from, 1) << "% to " << text::fixed(100 * to, 1)
           << "%\n";
    io.out << "takes " << units::duration(t) << ", "
           << text::fixed(purge::volume_changes(v, q, t), 1)
           << " volume changes, if the gas mixes well; allow half as long again for one that "
              "does not\n";
    io.out << "carrier gas at " << text::fixed(purge::changes_an_hour, 0)
           << " volume changes an hour wants " << text::fixed(purge::changes_an_hour * v, 1)
           << " m3/h\n";
    if (at && *at < purge::safe_for_flammable) {
        io.out << "\nat " << units::show(*at, Kind::temperature)
               << " the furnace is too cool to let in endothermic gas; purge with nitrogen and "
                  "wait until it is over "
               << units::show(purge::safe_for_flammable, Kind::temperature) << "\n";
        return findings;
    }
    return ok;
}

int load_command(Args& args, Streams& io) {
    auto basket = args.option("basket");
    auto diameter = args.quantity("diameter", Kind::length);
    auto length = args.quantity("length", Kind::length);
    double gap = args.quantity("gap", Kind::length).value_or(0);
    auto most = args.quantity("most", Kind::mass);
    double fixture = args.quantity("fixture", Kind::mass).value_or(0);
    args.finish(0, 0);
    if (!basket || !diameter || !length) {
        throw UsageError(
            "give the --basket as LENxWIDTHxHEIGHT and the parts' --diameter and "
            "--length");
    }
    std::vector<std::string> sides = text::split(*basket, 'x');
    if (sides.size() != 3) {
        throw UsageError("a --basket is LENGTHxWIDTHxHEIGHT, as 600x400x300mm, not " + *basket);
    }
    // the unit written once at the end serves all three
    std::string unit;
    std::size_t letters = sides[2].find_first_not_of("0123456789.");
    if (letters != std::string::npos) {
        unit = sides[2].substr(letters);
    }
    std::vector<double> b;
    for (std::string side : sides) {
        if (side.find_first_not_of("0123456789.") == std::string::npos) {
            side += unit;
        }
        try {
            b.push_back(units::parse(side, Kind::length));
        } catch (const InputError& e) {
            throw UsageError("--basket: " + e.detail());
        }
    }
    basket::Fill f = basket::fill(b[0], b[1], b[2], *diameter, *length, gap);
    double each = furnace::mass(cooling::Shape::round, *diameter, *length);
    double total = each * f.count() + fixture;
    io.out << f.count() << " parts, "
           << (f.way == basket::Way::standing ? "stood on end" : "laid down") << ": " << f.across
           << " across, " << f.along << " along, " << f.layers << " high, "
           << units::show(std::max(gap, basket::least_gap(*diameter)), Kind::length) << " apart\n";
    io.out << units::show(each, Kind::mass) << " each, " << units::show(total, Kind::mass)
           << " with the basket\n";
    if (most && total > *most) {
        int fewer = static_cast<int>(std::floor((*most - fixture) / each));
        io.out << "\nthat is over the furnace's " << units::show(*most, Kind::mass)
               << "; load no more than " << std::max(fewer, 0) << " parts\n";
        return findings;
    }
    return ok;
}

}  // namespace qw::cli
