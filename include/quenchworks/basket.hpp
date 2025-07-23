#pragma once

namespace qw::basket {

/// How round parts sit in a basket: stood on end, or laid down along its length.
enum class Way { standing, lying };

/// What a basket holds.
struct Fill {
    Way way;
    /// Parts across the width, along the length, and in layers.
    int across;
    int along;
    int layers;

    int count() const { return across * along * layers; }
};

/// How many round parts of a diameter and length fit a basket of a length, width and height,
/// metres, with `gap` between them for the quench to flow, stood on end and laid down, and the
/// way that holds more. A gap under a third of the diameter, or 5 mm, starves the parts between
/// of quench, so the gap is never taken as less. Throws InputError when a part does not fit at all.
Fill fill(double length, double width, double height, double diameter, double part_length,
          double gap);

/// The least gap that lets the quench reach every part.
double least_gap(double diameter);

}  // namespace qw::basket
