#include "settings.h"
#include <cassert>
#include <set>

int main() {
    const HostPlacement centered{800, 120, 256, 800, 1920, 1080, 1.0};
    auto actual = centered;
    assert(!actual.movedFrom(centered));
    actual.x -= 90; // Alt+Tab moved the host without resizing the widget.
    assert(actual.movedFrom(centered));
    assert(!actual.movedFrom(actual)); // Repeated notifications after Game Bar clamps a requested position.
    actual = centered;
    actual.height = 160;
    assert(actual.movedFrom(centered));
    actual.height = 0;
    assert(!actual.movedFrom(centered)); // Transient hidden bounds.
    actual = centered;
    actual.screenHeight = 1440;
    assert(actual.movedFrom(centered));
    actual = centered;
    actual.scale = 1.25;
    assert(actual.movedFrom(centered));

    Config saved = defaults(2,1440);
    saved.gameFov = 110;
    saved.x = -7;
    saved.outline = 3;
    saved.alpha = 173;
    Config loaded;
    assert(parseConfig(serializeConfig(saved), loaded));
    assert(serializeConfig(saved) == serializeConfig(loaded));
    assert(effectiveY(loaded,1080) == 218);
    assert(!parseConfig(L"0 1", loaded));
    assert(!parseConfig(serializeConfig(saved) + L" extra", loaded));
    saved.referenceFov = 180;
    assert(!parseConfig(serializeConfig(saved), loaded));

    // Unmodified 1.1 saved profile with trailing whitespace, followed by a 1.2 round trip.
    const std::wstring oldWolf = L"3 0 2 0 0 255 0 -3 424 16711680 1 1 0 100 1080";
    assert(parseConfig(oldWolf + L"  ", loaded));
    assert(loaded.x == -3 && effectiveY(loaded,1080,1920) == 360 && showUltimateMark(loaded));
    assert(effectiveUltimateFov(loaded) == 125.0);
    assert(ultimateY(loaded,1080,1920) == 315 && ultimateY(loaded,1440,2560) == 420);
    assert(ultimateY(loaded,1920,1080) == 315);
    loaded.y += 10;
    assert(effectiveY(loaded,1080,1920) == 370 && ultimateY(loaded,1080,1920) == 315);
    loaded.ultimateFov = 120;
    loaded.ultimateTrim = -8;
    assert(ultimateY(loaded,1080,1920) == 316 && effectiveY(loaded,1080,1920) == 370);
    loaded.ultimateFov = 112.5;
    loaded.ultimateTrim = 0;
    assert(ultimateY(loaded,1080,1920) == 338);
    loaded.showUltimate = false;
    const auto calibrated = serializeConfig(loaded);
    assert(parseConfig(calibrated, saved) && serializeConfig(saved) == calibrated && !showUltimateMark(saved));
    assert(!parseConfig(oldWolf + L" 1 130", saved));
    assert(!parseConfig(oldWolf + L" 2 130 0", saved));
    assert(!parseConfig(oldWolf + L" 1 180 0", saved));
    assert(!parseConfig(oldWolf + L" 1 130 -8193", saved));
    assert(!showUltimateMark(defaults(0)) && !showUltimateMark(defaults(2)));
    auto hidden = defaults(1);
    assert(!showUltimateMark(hidden) && ultimateY(hidden,1080,1920) == 0);
    hidden.ultimateFov = 120;
    assert(showUltimateMark(hidden) && ultimateY(hidden,1080,1920) == 324);
    hidden.ultimateFov = 0;
    for (int base : {90, 103, 104, 120}) {
        hidden.gameFov = base;
        assert(effectiveUltimateFov(hidden) == (std::min)(base * 1.25, 130.0));
    }
    assert(ultimateY(hidden,1080,1920) == 306);
    hidden.gameFov = 90;
    assert(effectiveUltimateFov(hidden) == 112.5 && ultimateY(hidden,1080,1920) == 338);
    hidden.visible = false;
    assert(!showUltimateMark(hidden));
    hidden.visible = true;
    hidden.alpha = 0;
    assert(!showUltimateMark(hidden));

    Config ring = ultimateStyle(defaults(1));
    const int ringSide = imageSide(ring), ringMid = ringSide/2;
    const auto ringPixels = pixels(ring,ringSide);
    assert(ringPixels[ringMid * ringSide + ringMid] == 0);
    assert(std::any_of(ringPixels.begin(),ringPixels.end(),[&](auto p){return p == (0xff000000u | ring.rgb);}));

    Config c = defaults(0);
    assert(c.size == 20 && c.width == 2 && c.gap == 5 && c.rgb == 0x00FF00 && c.dot == 1);
    assert(defaults(1).y == 424 && defaults(2).y == 312);
    assert(defaults(1, 1440).y == 566 && defaults(2, 1440).y == 417);
    assert(defaults(1).shape == 3 && defaults(2).rgb == 0xFF0000);
    Config wolf = defaults(1);
    assert(wolf.fovPreset == 1 && defaults(0).fovPreset == 0 && defaults(2).fovPreset == 2);
    assert(effectiveY(wolf, 1440) == 566 && wolf.gameFov == 0);
    wolf.gameFov = 100;
    assert(effectiveY(wolf, 1080, 1920) == 360);
    assert(effectiveY(wolf, 1920, 1080) == 360);
    wolf.gameFov = 90;
    assert(effectiveY(wolf, 1080) == 378);
    wolf.gameFov = 120;
    assert(effectiveY(wolf, 1440) == 432);
    wolf.y += 6;
    assert(effectiveY(wolf, 1440) == 440);
    wolf.gameFov = 0;
    assert(effectiveY(wolf, 1080) == 430);
    auto uluru = defaults(3);
    assert(uluru.fovPreset == 3 && uluru.referenceFov == 90 && !showUltimateMark(uluru));
    assert(uluru.shape == 1 && uluru.rgb == 0xFFAD42);
    assert(uluru.x == 0 && effectiveY(uluru,360,640) == 149 && effectiveY(uluru,1080,1920) == 448);
    uluru.gameFov = 90;
    assert(effectiveY(uluru,1080) == 448);
    uluru.gameFov = 120;
    assert(effectiveY(uluru,1080) == 259);
    uluru.y += 10;
    assert(parseConfig(serializeConfig(uluru), loaded) && loaded.fovPreset == 3);
    assert(effectiveY(loaded,1080) == 264 && !showUltimateMark(loaded));
    uluru.fovPreset = 4;
    assert(!parseConfig(serializeConfig(uluru), loaded));
    Config shepherd = defaults(2);
    assert(shepherd.referenceFov == 90 && !shepherd.gameFov && effectiveY(shepherd,1080)==312);
    shepherd.gameFov = 60;
    assert(effectiveY(shepherd, 1080) == 540);
    shepherd.gameFov = 90;
    assert(effectiveY(shepherd, 1440) == 417);
    shepherd.referenceFov = 0;
    shepherd.gameFov = 120;
    assert(effectiveY(shepherd, 1080) == 312);
    shepherd.referenceFov = 179;
    shepherd.gameFov = 1;
    assert(effectiveY(shepherd, 1080) == 8192);
    c.referenceFov = 90;
    c.gameFov = 60;
    c.y = 25;
    assert(effectiveY(c, 1440) == 25);

    int side = 128;
    auto bitmap = pixels(c, side);
    auto at = [&](int x, int y) { return bitmap[(side/2 + y)*side + side/2 + x]; };
    assert(at(7, 0) == 0xFF00FF00 && at(-25, -1) == 0xFF00FF00);
    assert(at(24, 0) == 0xFF00FF00 && at(25, 0) == 0 && at(2, 0) == 0);
    assert(at(0, 0) && at(0, 2) == 0);
    c.dot = 0;
    bitmap = pixels(c, side);
    assert(at(0, 0) == 0);
    c.dot = 2;
    bitmap = pixels(c, side);
    assert(at(0, 0) == 0xFF00FF00);

    c.alpha = 127;
    c.outline = 1;
    bitmap = pixels(c, side);
    assert(at(7, 0) == 0x7F007F00 && at(7, 1) == 0x7F000000 && at(7, 2) == 0);
    c.x = 30;
    c.y = -20;
    assert(bitmap == pixels(c, side));

    std::set<std::vector<std::uint32_t>> shapes;
    c = defaults(0);
    c.size = 50;
    c.gap = 15;
    c.width = 5;
    c.outline = 3;
    for (int shape = 0; shape <= 6; ++shape) {
        c.shape = shape;
        side = imageSide(c);
        bitmap = pixels(c, side);
        assert(bitmap.size() == static_cast<std::size_t>(side)*side);
        assert(std::any_of(bitmap.begin(), bitmap.end(), [](auto p) { return p != 0; }));
        for (int i = 0; i < side; ++i) {
            assert(bitmap[i] == 0 && bitmap[(side-1)*side + i] == 0);
            assert(bitmap[i*side] == 0 && bitmap[i*side + side-1] == 0);
        }
        for (auto p : bitmap) {
            const unsigned a = p >> 24;
            assert(((p >> 16) & 255) <= a && ((p >> 8) & 255) <= a && (p & 255) <= a);
        }
        assert(shapes.insert(bitmap).second);
    }
    c.visible = false;
    assert(pixels(c, side) == std::vector<std::uint32_t>(side*side, 0));
    assert(pixels(c, 0).empty() && pixels(c, 4097).empty());
}
