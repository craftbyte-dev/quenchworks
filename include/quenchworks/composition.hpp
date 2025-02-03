#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace qw {

/// The elements a steel's analysis reports, besides its iron.
enum class Element { C, Mn, Si, Ni, Cr, Mo, V, Cu, W, Co, Al, Ti, Nb, B, P, S, N };

inline constexpr std::size_t element_count = 17;

/// The element's symbol as a mill certificate writes it, as "Mn".
std::string_view symbol(Element e);

/// The element a symbol names, in any case; empty when it names none of them.
std::optional<Element> element(std::string_view symbol);

/// What a steel is made of, in percent by mass. Iron is the balance and is not given.
class Composition {
  public:
    Composition() = default;

    /// Reads an analysis as a certificate or a catalogue writes it: each element as "0.40C",
    /// "C0.40", "C=0.40" or "C 0.40", separated by spaces or commas, in any order. An element given
    /// twice, an unknown symbol, or an amount no steel holds is an InputError.
    static Composition parse(std::string_view text);

    double operator[](Element e) const { return pct_[static_cast<std::size_t>(e)]; }

    /// Sets an element, refusing an amount below nothing or above what a steel holds of it.
    void set(Element e, double percent);

    double carbon() const { return (*this)[Element::C]; }

    /// What is left for the iron.
    double iron() const;

    /// The IIW carbon equivalent, C + Mn/6 + (Cr + Mo + V)/5 + (Ni + Cu)/15, which grows with
    /// the steel's hardenability and with its risk of cracking when quenched or welded.
    double carbon_equivalent() const;

    /// The analysis written back, carbon first, then the rest in the order of Element, every
    /// element present to two places, or three when it is under a tenth of a percent.
    std::string str() const;

    bool operator==(const Composition&) const = default;

  private:
    std::array<double, element_count> pct_{};
};

/// The most of an element a steel the program treats may hold, in percent: carbon past 2.1 makes
/// a cast iron, and the rest are bounded by what tool and stainless steels carry.
double most(Element e);

}  // namespace qw
