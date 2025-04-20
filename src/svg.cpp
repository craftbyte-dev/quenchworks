#include "quenchworks/svg.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "quenchworks/error.hpp"

namespace qw::svg {
namespace {

constexpr double width = 720;
constexpr double height = 480;
constexpr double left = 70;
constexpr double right = 170;
constexpr double top = 40;
constexpr double bottom = 55;

std::string num(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.1f", v);
    return buf;
}

std::string label(double v) {
    char buf[32];
    if (std::abs(v) >= 1000 || v == std::floor(v)) {
        std::snprintf(buf, sizeof buf, "%.0f", v);
    } else if (std::abs(v) >= 1) {
        std::snprintf(buf, sizeof buf, "%.1f", v);
    } else {
        std::snprintf(buf, sizeof buf, "%.2g", v);
    }
    return buf;
}

}  // namespace

std::vector<double> ticks(double low, double high, int wanted) {
    if (!(high > low) || wanted < 2) {
        return {low};
    }
    double raw = (high - low) / wanted;
    double power = std::pow(10.0, std::floor(std::log10(raw)));
    double step = power;
    for (double m : {1.0, 2.0, 5.0, 10.0}) {
        if (raw <= m * power) {
            step = m * power;
            break;
        }
    }
    std::vector<double> out;
    // whole multiples of the step, so no error builds up from one tick to the next
    auto first = static_cast<long long>(std::ceil(low / step - 1e-9));
    auto last = static_cast<long long>(std::floor(high / step + 1e-9));
    for (long long k = first; k <= last; ++k) {
        out.push_back(static_cast<double>(k) * step);
    }
    return out;
}

std::string escape(const std::string& text) {
    std::string out;
    for (char c : text) {
        switch (c) {
            case '&':
                out += "&amp;";
                break;
            case '<':
                out += "&lt;";
                break;
            case '>':
                out += "&gt;";
                break;
            case '"':
                out += "&quot;";
                break;
            default:
                out += c;
        }
    }
    return out;
}

std::string Chart::str() const {
    double x0 = x_min;
    double x1 = x_max;
    double y0 = y_min;
    double y1 = y_max;
    bool any = false;
    for (const Series& s : series) {
        for (std::size_t i = 0; i < std::min(s.x.size(), s.y.size()); ++i) {
            if (!std::isfinite(s.x[i]) || !std::isfinite(s.y[i])) {
                continue;
            }
            if (log_x && s.x[i] <= 0) {
                throw InputError("a log axis cannot show " + label(s.x[i]));
            }
            any = true;
            if (std::isnan(x_min))
                x0 = std::isnan(x0) ? s.x[i] : std::min(x0, s.x[i]);
            if (std::isnan(x_max))
                x1 = std::isnan(x1) ? s.x[i] : std::max(x1, s.x[i]);
            if (std::isnan(y_min))
                y0 = std::isnan(y0) ? s.y[i] : std::min(y0, s.y[i]);
            if (std::isnan(y_max))
                y1 = std::isnan(y1) ? s.y[i] : std::max(y1, s.y[i]);
        }
    }
    if (!any) {
        throw InputError("a chart needs something to draw");
    }
    if (!(x1 > x0)) {
        x1 = x0 + 1;
    }
    if (!(y1 > y0)) {
        y1 = y0 + 1;
    }
    double plot_w = width - left - right;
    double plot_h = height - top - bottom;
    auto px = [&](double x) {
        double f = log_x ? (std::log10(x) - std::log10(x0)) / (std::log10(x1) - std::log10(x0))
                         : (x - x0) / (x1 - x0);
        return left + f * plot_w;
    };
    auto py = [&](double y) { return top + (1 - (y - y0) / (y1 - y0)) * plot_h; };
    std::string out =
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"720\" height=\"480\" "
        "viewBox=\"0 0 720 480\" font-family=\"sans-serif\" font-size=\"12\">\n";
    out += "<rect width=\"720\" height=\"480\" fill=\"white\"/>\n";
    out += "<text x=\"" + num(left) + "\" y=\"24\" font-size=\"15\">" + escape(title) + "</text>\n";
    // the grid and its labels
    std::vector<double> xs;
    if (log_x) {
        for (double d = std::pow(10.0, std::floor(std::log10(x0))); d <= x1 * 1.0001; d *= 10) {
            if (d >= x0 * 0.9999) {
                xs.push_back(d);
            }
        }
    } else {
        xs = ticks(x0, x1);
    }
    for (double t : xs) {
        out += "<line x1=\"" + num(px(t)) + "\" y1=\"" + num(top) + "\" x2=\"" + num(px(t)) +
               "\" y2=\"" + num(top + plot_h) + "\" stroke=\"#e4e4e4\"/>\n";
        out += "<text x=\"" + num(px(t)) + "\" y=\"" + num(top + plot_h + 18) +
               "\" text-anchor=\"middle\">" + label(t) + "</text>\n";
    }
    for (double t : ticks(y0, y1)) {
        out += "<line x1=\"" + num(left) + "\" y1=\"" + num(py(t)) + "\" x2=\"" +
               num(left + plot_w) + "\" y2=\"" + num(py(t)) + "\" stroke=\"#e4e4e4\"/>\n";
        out += "<text x=\"" + num(left - 8) + "\" y=\"" + num(py(t) + 4) +
               "\" text-anchor=\"end\">" + label(t) + "</text>\n";
    }
    out += "<rect x=\"" + num(left) + "\" y=\"" + num(top) + "\" width=\"" + num(plot_w) +
           "\" height=\"" + num(plot_h) + "\" fill=\"none\" stroke=\"#555\"/>\n";
    out += "<text x=\"" + num(left + plot_w / 2) + "\" y=\"" + num(height - 12) +
           "\" text-anchor=\"middle\">" + escape(x_label) + "</text>\n";
    out += "<text transform=\"translate(18 " + num(top + plot_h / 2) +
           ") rotate(-90)\" text-anchor=\"middle\">" + escape(y_label) + "</text>\n";
    for (const Level& l : levels) {
        if (l.y < y0 || l.y > y1) {
            continue;
        }
        out += "<line x1=\"" + num(left) + "\" y1=\"" + num(py(l.y)) + "\" x2=\"" +
               num(left + plot_w) + "\" y2=\"" + num(py(l.y)) +
               "\" stroke=\"#b0413e\" stroke-dasharray=\"2 4\"/>\n";
        out += "<text x=\"" + num(left + plot_w - 4) + "\" y=\"" + num(py(l.y) - 4) +
               "\" text-anchor=\"end\" fill=\"#b0413e\">" + escape(l.name) + "</text>\n";
    }
    // each series, clipped to the plot, and its line in the legend
    double legend_y = top + 10;
    for (const Series& s : series) {
        std::string points;
        for (std::size_t i = 0; i < std::min(s.x.size(), s.y.size()); ++i) {
            double x = s.x[i];
            double y = s.y[i];
            if (!std::isfinite(x) || !std::isfinite(y) || x < x0 || x > x1) {
                continue;
            }
            y = std::clamp(y, y0, y1);
            points += (points.empty() ? "" : " ") + num(px(x)) + "," + num(py(y));
        }
        out += "<polyline fill=\"none\" stroke=\"" + escape(s.colour) + "\" stroke-width=\"2\"" +
               (s.dashed ? std::string(" stroke-dasharray=\"6 4\"") : std::string()) +
               " points=\"" + points + "\"/>\n";
        double lx = left + plot_w + 15;
        out += "<line x1=\"" + num(lx) + "\" y1=\"" + num(legend_y) + "\" x2=\"" + num(lx + 24) +
               "\" y2=\"" + num(legend_y) + "\" stroke=\"" + escape(s.colour) +
               "\" stroke-width=\"2\"" +
               (s.dashed ? std::string(" stroke-dasharray=\"6 4\"") : std::string()) + "/>\n";
        out += "<text x=\"" + num(lx + 30) + "\" y=\"" + num(legend_y + 4) + "\">" +
               escape(s.name) + "</text>\n";
        legend_y += 20;
    }
    return out + "</svg>\n";
}

}  // namespace qw::svg
