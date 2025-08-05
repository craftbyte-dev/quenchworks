#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

namespace qw::cooling {

/// The section a part is cooled as: a long round bar, or a wide plate cooled from both faces.
enum class Shape { round, plate };

/// The word for a shape, as "round".
std::string_view label(Shape s);

/// The shape a word names: round or bar, plate or slab, in any case; empty when neither.
std::optional<Shape> shape_named(std::string_view word);

/// The conductivity of a low alloy steel, W/mK, falling from 45 cold to 27 at 800 C and held at
/// 25 above that, as austenite.
double conductivity(double celsius);

/// The heat a cubic metre of it takes for a degree, J/m3K, density 7850 kg/m3 and a specific heat
/// rising from 470 J/kgK cold, held at 650 J/kgK. The latent heat the transformations give out is
/// left out.
double heat_capacity(double celsius);

/// How a section cooled: the temperature at each node through it at each moment.
class Run {
  public:
    Shape shape;
    /// The bar's diameter or the plate's thickness, metres.
    double size;
    /// Each node's distance from the centre, metres, from the centre to the surface.
    std::vector<double> positions;
    /// The moments recorded, seconds from the start of the quench.
    std::vector<double> times;
    /// The temperature at each node at each moment, degrees Celsius: temps[moment][node].
    std::vector<std::vector<double>> temps;

    std::size_t centre() const { return 0; }
    std::size_t surface() const { return positions.size() - 1; }

    /// The node nearest a fraction of the way from the centre to the surface.
    std::size_t node_at(double fraction) const;

    /// When a node first reached a temperature, seconds; negative when it never did.
    double time_to(std::size_t node, double celsius) const;

    /// How fast a node was cooling as it passed a temperature, kelvin a second; 0 when it never
    /// reached it.
    double rate_at(std::size_t node, double celsius) const;

    /// The seconds a node took from 800 C to 500 C, the measure welders and heat treaters share;
    /// negative when it did not reach 500 C.
    double t85(std::size_t node) const;

    /// When a node first rose to a temperature, seconds; negative when it never did.
    double reached(std::size_t node, double celsius) const;

    /// A node's temperature at a moment, interpolated between those recorded.
    double temperature(std::size_t node, double seconds) const;
};

/// Cools a section from a uniform `start` in a bath at `bath`, drawing heat from its surface with
/// the coefficient `h`, W/m2K, until its centre is down to `end`, by an implicit finite volume
/// method over `nodes` points from the centre to the surface. Throws InputError for a size, a
/// coefficient or temperatures that make no quench.
Run cool(Shape shape, double size, double h, double start, double bath, double end = 100,
         int nodes = 41);

/// The same with a coefficient that changes with the temperature of the surface, as a liquid's
/// does while it boils on the part.
Run cool(Shape shape, double size, const std::function<double(double)>& h, double start,
         double bath, double end = 100, int nodes = 41);

/// Heats a section from a uniform `start` in a furnace at `furnace`, taking in heat through its
/// surface with a coefficient that may change with the surface's temperature, until its centre is
/// up to `end`; the same method as cool(), run the other way. The Run's time_to() reads the moment
/// a node falls to a temperature, so a heating run is read with reached() instead.
Run heat(Shape shape, double size, const std::function<double(double)>& h, double start,
         double furnace, double end, int nodes = 41);

/// Cools a section from a uniform `start` in surroundings at `ambient` for `seconds` and no
/// longer, as a part does carried from the furnace to its quench.
Run cool_for(Shape shape, double size, double h, double start, double ambient, double seconds,
             int nodes = 41);

/// The steady coefficient, W/m2K, under which a section cooled from `start` in a bath at `bath`
/// takes `seconds` for the node a fraction `where` of the way from its centre to its surface to
/// fall from `from` to `to`, found by bisection on a logarithmic scale. Throws ProcessError when
/// no coefficient from 10 to 100000 W/m2K gives that time.
double fit_coefficient(Shape shape, double size, double start, double bath, double from, double to,
                       double seconds, double where = 0);

/// What a measured cooling curve shows: when it passed two temperatures, and its fastest rate and
/// where it came, as an ISO 9950 probe test reads them.
struct Measured {
    double from_time;
    double to_time;
    /// Kelvin a second, and the temperature, degrees Celsius.
    double fastest;
    double fastest_at;
};

/// Reads a cooling curve of times, seconds, and temperatures, degrees Celsius, that falls through
/// `from` and `to`. Throws InputError when it has fewer than three points, its times do not rise,
/// or it never reaches one of the temperatures.
Measured read_curve(const std::vector<double>& seconds, const std::vector<double>& celsius,
                    double from, double to);

/// The cooling of a Jominy bar: how fast each point along it passed 700 C.
struct EndQuench {
    /// Distances from the quenched end, metres.
    std::vector<double> distances;
    /// The cooling rate at 700 C at each, kelvin a second.
    std::vector<double> rates;
};

/// Cools a 25.4 mm Jominy bar 100 mm long from 870 C, its end in a free water jet that draws heat
/// with the coefficient `jet`, W/m2K, its sides in still air, until its far end is down to 300 C.
EndQuench end_quench(double jet);

/// The end quench of ASTM A255 as the program takes it, its jet at 15 kW/m2K, worked once.
const EndQuench& standard_end_quench();

/// The distance along a Jominy bar that passed 700 C at the same rate, metres, which is where the
/// bar shows the hardness a point that cooled so will show. Held to 1.5 mm at the fast end and to
/// 80 mm at the slow.
double equivalent_distance(double rate_at_700);

}  // namespace qw::cooling
