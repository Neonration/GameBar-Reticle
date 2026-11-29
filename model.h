#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Use host coordinates only to detect a move. Game Bar handles centering on its display.
struct HostPlacement {
    float x, y, width, height;
    int screenWidth, screenHeight;
    double scale;

    bool movedFrom(HostPlacement const& previous) const {
        return width > 0 && height > 0 && screenWidth > 0 && screenHeight > 0 &&
            (std::abs(x - previous.x) > 0.5f || std::abs(y - previous.y) > 0.5f ||
             std::abs(width - previous.width) > 0.5f || std::abs(height - previous.height) > 0.5f ||
             screenWidth != previous.screenWidth || screenHeight != previous.screenHeight || scale != previous.scale);
    }
};

struct Config {
    int shape = 0, size = 20, width = 2, gap = 5;
    int outline = 0, alpha = 255, dot = 0;
    int x = 0, y = 0;
    unsigned rgb = 0x00FF00;
    bool visible = true;
    int fovPreset = 0; // 0 = manual, 1 = Red Wolf, 2 = Shepherd, 3 = Uluru hip fire.
    int referenceFov = 0, gameFov = 0; // Zero means the camera FOV is unknown.
    int referenceHeight = 1080;
    bool showUltimate = true;
    double ultimateFov = 0; // Zero uses the game FOV and the community estimate below.
    int ultimateTrim = 0; // Fine adjustment in current-display pixels.
};

inline int stockOffsetY(int height, int fraction) {
    return static_cast<int>(std::int64_t(height) * fraction / 10000) - height / 2;
}

inline int presetOffsetY(int preset, int height) {
    // Uluru: stamina bar around 91.5% of the screen height in the 250 m example (BV1nDARzmEAr, 00:46–00:52).
    const int fraction = preset == 1 ? 8935 : preset == 2 ? 7898 : 9150;
    return stockOffsetY(height, fraction);
}

inline Config defaults(int index, int screenHeight = 1080) {
    Config c;
    c.dot = 1;
    if (index >= 1 && index <= 3) {
        c.shape = 3;
        c.size = c.gap = c.dot = 0;
        c.rgb = 0xFF0000;
        const int height = screenHeight > 0 ? screenHeight : 1080;
        c.fovPreset = index;
        c.referenceHeight = height;
        c.referenceFov = index == 1 ? 0 : 90; // Shepherd is estimated. Uluru follows the video's opening setting.
        c.y = presetOffsetY(index, height);
        if (index == 3) {
            c.shape = 1;
            c.size = 5;
            c.outline = 1;
            c.rgb = 0xFFAD42;
        }
    }
    return c;
}

inline double wolfFormula(double fov, int height, int width) {
    // 东方曜天丶, BV1KM4azHEDN, 00:16 formula and 01:03 center-down measurement.
    const int shortSide = width > 0 ? (std::min)(height, width) : height;
    return shortSide * (0.5 - fov / 600.0);
}

inline int effectiveY(Config const& c, int currentHeight, int currentWidth = 0) {
    if (c.fovPreset < 1 || c.fovPreset > 3 || c.referenceHeight <= 0 || currentHeight <= 0) return c.y;
    const int stock = presetOffsetY(c.fovPreset, c.referenceHeight);
    const double displayScale = double(currentHeight) / c.referenceHeight;
    double offset = c.y == stock ? presetOffsetY(c.fovPreset, currentHeight) : c.y * displayScale;
    const bool hasGameFov = c.gameFov >= 1 && c.gameFov <= 179;
    if (c.fovPreset == 1 && hasGameFov) {
        offset = wolfFormula(c.gameFov, currentHeight, currentWidth) + (c.y - stock) * displayScale;
    } else if (c.fovPreset != 1 && hasGameFov && c.referenceFov >= 1 && c.referenceFov <= 179) {
        constexpr double halfRadiansPerDegree = 0.008726646259971648;
        offset *= std::tan(c.referenceFov * halfRadiansPerDegree) /
                  std::tan(c.gameFov * halfRadiansPerDegree);
    }
    return static_cast<int>(std::lround(std::clamp(offset, -8192.0, 8192.0)));
}

inline double effectiveUltimateFov(Config const& c) {
    if (c.ultimateFov > 0) return c.ultimateFov;
    // 幽奇YoulQey's PC demonstration, BV19LiBBpEqQ, 00:20–00:26.
    return (std::min)(1.25 * c.gameFov, 130.0);
}

inline bool showUltimateMark(Config const& c) {
    return c.fovPreset == 1 && c.showUltimate && c.visible && c.alpha > 0 && effectiveUltimateFov(c) > 0;
}

inline int ultimateY(Config const& c, int height, int width) {
    const double fov = effectiveUltimateFov(c);
    if (fov <= 0 || height <= 0) return 0;
    const double y = wolfFormula(fov, height, width) + c.ultimateTrim;
    return static_cast<int>(std::lround(std::clamp(y, -8192.0, 8192.0)));
}

inline Config ultimateStyle(Config const& c) {
    Config ring = c;
    ring.shape = 1;
    ring.size = 5;
    ring.width = 2;
    ring.outline = 1;
    ring.gap = ring.dot = 0;
    ring.rgb = 0x38D9FF;
    return ring;
}

inline int imageSide(Config const& c) {
    const int size = std::clamp(c.size, 0, 50);
    const int gap = std::clamp(c.gap, 0, 15);
    const int width = std::clamp(c.width, 1, 5);
    const int outline = std::clamp(c.outline, 0, 3);
    const int length = c.shape == 4 ? (3 * size + 1) / 2 : size;
    return 2 * ((std::max)(3, length + gap) + width + outline + 1);
}

namespace reticle_detail {
// Negative distances lie inside the colored geometry. Positive values up to
// the outline width belong to the black border.
inline double distance(Config const& c, double x, double y, double axis) {
    const double ax = std::abs(x), ay = std::abs(y);
    const double w = c.width * 0.5;
    const double end = c.gap + c.size;
    double d = 10000;
    if (c.shape == 0 || c.shape == 2 || c.shape == 4) {
        if (c.size == 0 && c.shape != 4) {
            d = std::sqrt(x*x + y*y) - 3;
        } else if (c.size != 0) {
            const double horizontal = (std::max)({c.gap - ax, ax - end, std::abs(y - axis) - w});
            const double along = c.shape == 4 ? y : ay;
            const double bottom = c.shape == 4 ? c.gap + c.size * 1.5 : end;
            const double vertical = (std::max)({c.gap - along, along - bottom, std::abs(x - axis) - w});
            d = (std::min)(horizontal, vertical);
        }
    }
    if (c.shape == 1 || c.shape == 2) {
        d = (std::min)(d, std::abs(std::sqrt(x*x + y*y) - c.size) - w);
    } else if (c.shape == 3) {
        d = std::sqrt(x*x + y*y) - (std::max)(2, c.width);
    } else if (c.shape == 5) {
        d = std::abs((std::max)(ax, ay) - c.size / 2) - w;
    } else if (c.shape == 6) {
        d = std::abs(ax + ay - c.size) * 0.7071067811865475 - w;
    }
    if (c.shape != 3 && c.dot == 1) {
        d = (std::min)(d, std::sqrt(x*x + y*y) - 1);
    } else if (c.shape != 3 && c.dot == 2) {
        d = (std::min)(d, (std::max)(ax, ay) - 1);
    }
    return d;
}
}

inline std::vector<std::uint32_t> pixels(Config const& config, int side) {
    if (side <= 0 || side > 4096) return {};
    std::vector<std::uint32_t> out(static_cast<std::size_t>(side) * side);
    if (!config.visible || config.alpha <= 0) return out;

    Config c = config;
    c.shape = std::clamp(c.shape, 0, 6);
    c.size = std::clamp(c.size, 0, 50);
    c.width = std::clamp(c.width, 1, 5);
    c.gap = std::clamp(c.gap, 0, 15);
    c.outline = std::clamp(c.outline, 0, 3);
    c.alpha = std::clamp(c.alpha, 0, 255);
    const double center = side * 0.5;
    const double axis = (side % 2 == c.width % 2) ? 0.0 : 0.5;
    const int first = (std::max)(0, (side - imageSide(c)) / 2);
    const int last = side - first;
    for (int row = first; row < last; ++row) {
        for (int col = first; col < last; ++col) {
            int face = 0, covered = 0;
            for (int sy = 0; sy < 4; ++sy) {
                for (int sx = 0; sx < 4; ++sx) {
                    const double d = reticle_detail::distance(c, col + (sx + 0.5)/4 - center,
                                                                 row + (sy + 0.5)/4 - center, axis);
                    face += d <= 0;
                    covered += d <= c.outline;
                }
            }
            if (!covered) continue;
            const unsigned alpha = (covered * c.alpha + 8) / 16;
            const unsigned fill = (face * c.alpha + 8) / 16;
            const auto channel = [&](unsigned shift) {
                return (((c.rgb >> shift) & 255) * fill + 127) / 255;
            };
            out[static_cast<std::size_t>(row) * side + col] =
                alpha << 24 | channel(16) << 16 | channel(8) << 8 | channel(0);
        }
    }
    return out;
}
