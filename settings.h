#pragma once
#include "model.h"
#include <sstream>
#include <iomanip>
#include <limits>
#include <string>

// One local setting replaces the entire profile, so an interrupted save cannot split its fields.
inline std::wstring serializeConfig(Config const& c) {
    std::wostringstream s;
    s << c.shape << ' ' << c.size << ' ' << c.width << ' ' << c.gap << ' ' << c.outline << ' '
      << c.alpha << ' ' << c.dot << ' ' << c.x << ' ' << c.y << ' ' << c.rgb << ' '
      << int(c.visible) << ' ' << c.fovPreset << ' ' << c.referenceFov << ' ' << c.gameFov
      << ' ' << c.referenceHeight << ' ' << int(c.showUltimate) << ' '
      << std::setprecision(std::numeric_limits<double>::max_digits10) << c.ultimateFov << ' ' << c.ultimateTrim;
    return s.str();
}

inline bool parseConfig(std::wstring const& text, Config& result) {
    std::wistringstream s(text);
    Config c;
    int visible;
    if (!(s >> c.shape >> c.size >> c.width >> c.gap >> c.outline >> c.alpha >> c.dot
            >> c.x >> c.y >> c.rgb >> visible >> c.fovPreset >> c.referenceFov
            >> c.gameFov >> c.referenceHeight)) return false;
    s >> std::ws;
    // Version 1.1 profiles end at referenceHeight.
    if (!s.eof()) {
        int enabled;
        if (!(s >> enabled >> c.ultimateFov >> c.ultimateTrim) || (enabled != 0 && enabled != 1)) return false;
        c.showUltimate = enabled != 0;
        s >> std::ws;
    }
    auto between = [](int v, int lo, int hi) { return v >= lo && v <= hi; };
    if (!s.eof() || !between(c.shape,0,6) || !between(c.size,0,50) || !between(c.width,1,5) ||
        !between(c.gap,0,15) || !between(c.outline,0,3) || !between(c.alpha,0,255) ||
        !between(c.dot,0,2) || !between(c.x,-8192,8192) || !between(c.y,-8192,8192) ||
        c.rgb > 0xffffff || !between(visible,0,1) || !between(c.fovPreset,0,2) ||
        !between(c.referenceFov,0,179) || !between(c.gameFov,0,179) || !between(c.referenceHeight,1,65536) ||
        !(c.ultimateFov == 0 || (c.ultimateFov >= 1 && c.ultimateFov <= 179)) ||
        !between(c.ultimateTrim,-8192,8192)) return false;
    c.visible = visible != 0;
    result = c;
    return true;
}
