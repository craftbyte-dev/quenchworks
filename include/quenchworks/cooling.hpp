#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

namespace qw::cooling {

/// The section a part is cooled as: a long round bar, or a wide plate cooled from both faces.
enum class Shape { round, plate };

/// The word for a shape, as "round".
std::string_view label(Shape s);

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

    /// A node's temperature at a moment, interpolated between those recorded.
    double temperature(std::size_t node, double seconds) const;
};

/// Cools a section from a uniform `start` in a bath at `bath`, drawing heat from its surface with
/// the coefficient `h`, W/m2K, until its centre is down to `end`, by an implicit finite volume
/// method over `nodes` points from the centre to the surface. Throws InputError for a size, a
/// coefficient or temperatures that make no quench.
Run cool(Shape shape, double size, double h, double start, double bath, double end = 100,
         int nodes = 41);

}  // namespace qw::cooling
