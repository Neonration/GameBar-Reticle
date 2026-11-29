#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#undef GetCurrentTime
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Graphics.Display.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Media.Imaging.h>
#include <winrt/Microsoft.Gaming.XboxGameBar.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
#include "settings.h"

using namespace winrt;
namespace Xaml = winrt::Windows::UI::Xaml;
namespace Controls = Xaml::Controls;
namespace Storage = winrt::Windows::Storage;
namespace Foundation = winrt::Windows::Foundation;
namespace Activation = winrt::Windows::ApplicationModel::Activation;
using winrt::Windows::Graphics::Display::DisplayInformation;
using winrt::Windows::UI::Core::CoreDispatcher;
using winrt::Windows::UI::Core::CoreDispatcherPriority;
using namespace winrt::Microsoft::Gaming::XboxGameBar;

constexpr wchar_t const* builtinNames[]{L"默认方案", L"红狼88米手炮", L"牧羊人70米手雷", L"乌鲁鲁巡飞弹250米"};

bool isBuiltin(std::wstring const& name) {
    return std::find(std::begin(builtinNames), std::end(builtinNames), name) != std::end(builtinNames);
}

void drawPreview(Controls::Image const& image, Config const& cfg, double scale) {
    const int side = imageSide(cfg);
    auto bitmap = Xaml::Media::Imaging::WriteableBitmap(side, side);
    auto data = pixels(cfg, side);
    auto buffer = bitmap.PixelBuffer();
    if (buffer.Length() != data.size() * sizeof(uint32_t)) throw hresult_error(E_UNEXPECTED);
    std::memcpy(buffer.data(), data.data(), buffer.Length());
    bitmap.Invalidate();
    image.Width(side / scale);
    image.Height(side / scale);
    image.Source(bitmap);
}

#include "editor.h"

auto preferences() { return Storage::ApplicationData::Current().LocalSettings(); }
auto customPresets() {
    return preferences().CreateContainer(L"Presets", Storage::ApplicationDataCreateDisposition::Always).Values();
}

Foundation::IInspectable encode(Config const& c) {
    return box_value(hstring(serializeConfig(c)));
}

bool decode(Foundation::IInspectable const& value, Config& c) {
    if (!value) return false;
    auto text = unbox_value_or<hstring>(value, L"");
    return parseConfig(std::wstring(text), c);
}

Config currentConfig() {
    Config c = defaults(0);
    auto values = preferences().Values();
    if (auto value = values.TryLookup(L"Current")) decode(value, c);
    return c;
}

std::map<std::wstring,Config> readPresets() {
    std::map<std::wstring,Config> items;
    auto h = DisplayInformation::GetForCurrentView().ScreenHeightInRawPixels();
    auto values = preferences().Values();
    for (int i=0; i<static_cast<int>(std::size(builtinNames)); ++i) {
        Config c = defaults(i, h ? static_cast<int>(h) : 1080);
        Config saved;
        if (i && decode(values.TryLookup(builtinNames[i]), saved) && saved.fovPreset == i) {
            c.referenceFov = saved.referenceFov;
            c.gameFov = saved.gameFov;
            c.showUltimate = saved.showUltimate;
            c.ultimateFov = saved.ultimateFov;
            c.ultimateTrim = saved.ultimateTrim;
        }
        items.emplace(builtinNames[i], c);
    }
    for (auto const& pair : customPresets()) {
        Config c;
        if (decode(pair.Value(), c)) items.emplace(pair.Key().c_str(), c);
    }
    return items;
}

struct Overlay;
struct OverlayTarget { CoreDispatcher dispatcher; std::weak_ptr<Overlay> view; };
std::mutex targetsMutex;
std::vector<OverlayTarget> targets;

struct Overlay : std::enable_shared_from_this<Overlay> {
    XboxGameBarWidget widget{nullptr};
    Controls::Grid root;
    Controls::Canvas canvas;
    Controls::Image image, ultimate;
    Controls::TextBlock notice;
    DisplayInformation display = DisplayInformation::GetForCurrentView();
    Config config = currentConfig();
    Foundation::Size lastSize{};
    HostPlacement centeredAt{};
    XboxGameBarAppTargetTracker tracker{nullptr};
    bool sizing = false, sizeAgain = false, centerRequested = false;
    XboxGameBarWidget::SettingsClicked_revoker gear;
    XboxGameBarWidget::RequestedOpacityChanged_revoker opacity;
    XboxGameBarWidget::GameBarDisplayModeChanged_revoker mode;
    XboxGameBarWidget::WindowBoundsChanged_revoker bounds;
    XboxGameBarWidget::VisibleChanged_revoker visible;
    XboxGameBarAppTargetTracker::TargetChanged_revoker target;
    DisplayInformation::DpiChanged_revoker dpi;

    HostPlacement hostPlacement() const {
        const auto b = widget.WindowBounds();
        return {b.X, b.Y, b.Width, b.Height, static_cast<int>(display.ScreenWidthInRawPixels()),
            static_cast<int>(display.ScreenHeightInRawPixels()), display.RawPixelsPerViewPixel()};
    }

    void place() {
        const double scale = display.RawPixelsPerViewPixel();
        // Round in device pixels before converting back to XAML view coordinates.
        const auto cx = std::floor(canvas.ActualWidth() * scale / 2) + config.x;
        const auto centerY = std::floor(canvas.ActualHeight() * scale / 2);
        const int height = display.ScreenHeightInRawPixels(), width = display.ScreenWidthInRawPixels();
        auto position = [&](Controls::Image const& mark, int y, int side) {
            const auto cy = centerY + y;
            Controls::Canvas::SetLeft(mark, (cx - side / 2) / scale);
            Controls::Canvas::SetTop(mark, (cy - side / 2) / scale);
            return cx-side/2 < 0 || cy-side/2 < 0 ||
                cx+side/2 > canvas.ActualWidth()*scale || cy+side/2 > canvas.ActualHeight()*scale;
        };
        bool clipped = position(image, effectiveY(config,height,width), imageSide(config));
        if (showUltimateMark(config))
            clipped = position(ultimate, ultimateY(config,height,width), imageSide(ultimateStyle(config))) || clipped;
        notice.Visibility(clipped && widget.GameBarDisplayMode() == XboxGameBarDisplayMode::Foreground
            ? Xaml::Visibility::Visible : Xaml::Visibility::Collapsed);
    }

    void theme() {
        const double opacity = widget.RequestedOpacity();
        canvas.Opacity(std::clamp(opacity > 1.0 ? opacity/100.0 : opacity, 0.0, 1.0));
        place();
    }

    fire_and_forget sizeAndCenter(bool center) {
        auto hold = shared_from_this();
        centerRequested |= center;
        sizeAgain = true;
        if (sizing) co_return;
        sizing = true;
        while (sizeAgain) {
            sizeAgain = false;
            const bool restore = std::exchange(centerRequested, false);
            try {
                const double scale = display.RawPixelsPerViewPixel();
                const int side = imageSide(config);
                const int height = display.ScreenHeightInRawPixels(), width = display.ScreenWidthInRawPixels();
                int xExtent = 2 * std::abs(config.x) + side;
                int yExtent = 2 * std::abs(effectiveY(config,height,width)) + side;
                if (showUltimateMark(config)) {
                    const int ringSide = imageSide(ultimateStyle(config));
                    xExtent = std::max(xExtent, 2 * std::abs(config.x) + ringSide);
                    yExtent = std::max(yExtent, 2 * std::abs(ultimateY(config,height,width)) + ringSide);
                }
                auto extent = [scale](int required, double minimum, int physical) {
                    auto needed = std::ceil((required + 4) / scale);
                    return static_cast<float>(std::clamp(needed, minimum, std::max(minimum, physical/scale)));
                };
                Foundation::Size next{extent(xExtent, 256, width), extent(yExtent, 160, height)};
                const bool resized = restore || next.Width != lastSize.Width || next.Height != lastSize.Height;
                if (resized) {
                    if (co_await widget.TryResizeWindowAsync(next)) lastSize = next;
                    else lastSize = {};
                    co_await widget.CenterWindowAsync();
                    centeredAt = hostPlacement(); // Record the actual position, including host-imposed limits.
                }
                place();
            } catch (hresult_error const&) {
                // If a newer restore arrived while this host request failed, consume it on the next pass.
                lastSize = {};
                centeredAt = {};
            }
        }
        sizing = false;
    }

    void refresh(bool center = false) {
        config = currentConfig();
        drawPreview(image, config, display.RawPixelsPerViewPixel());
        const bool showRing = showUltimateMark(config);
        if (showRing) drawPreview(ultimate, ultimateStyle(config), display.RawPixelsPerViewPixel());
        ultimate.Visibility(showRing ? Xaml::Visibility::Visible : Xaml::Visibility::Collapsed);
        image.Visibility(config.visible ? Xaml::Visibility::Visible : Xaml::Visibility::Collapsed);
        theme();
        sizeAndCenter(center);
    }

    static fire_and_forget openSettings(XboxGameBarWidget host) {
        try { co_await host.ActivateSettingsAsync(); } catch (hresult_error const&) {}
    }

    void start(XboxGameBarWidget const& host, Controls::Frame const& frame) {
        widget = host;
        canvas.Children().Append(ultimate);
        canvas.Children().Append(image);
        root.Children().Append(canvas);
        notice.Text(L"偏移超出小组件边界，可在设置中减小偏移。");
        notice.TextWrapping(Xaml::TextWrapping::Wrap);
        notice.Margin({12,8,12,8});
        notice.HorizontalAlignment(Xaml::HorizontalAlignment::Center);
        notice.VerticalAlignment(Xaml::VerticalAlignment::Bottom);
        notice.Visibility(Xaml::Visibility::Collapsed);
        root.Children().Append(notice);
        auto weak = weak_from_this();
        auto dispatcher = root.Dispatcher();
        gear = widget.SettingsClicked(auto_revoke, [](auto const& sender, auto const&) { openSettings(sender); });
        auto sync = [weak, dispatcher](auto const&, auto const&) {
            dispatcher.TryRunAsync(CoreDispatcherPriority::Normal, [weak] { if (auto v=weak.lock()) v->theme(); });
        };
        opacity = widget.RequestedOpacityChanged(auto_revoke, sync);
        auto hostChanged = [weak, dispatcher](bool transition) {
            dispatcher.TryRunAsync(CoreDispatcherPriority::Normal, [weak, transition] {
                auto v = weak.lock();
                if (!v) return;
                try {
                    if (transition) v->theme();
                    if (!v->widget.Visible() || v->widget.GameBarDisplayMode() != XboxGameBarDisplayMode::PinnedOnly)
                        return;
                    if (transition || (!v->sizing && v->hostPlacement().movedFrom(v->centeredAt)))
                        v->sizeAndCenter(true);
                } catch (hresult_error const&) { /* The host can disappear between notifications. */ }
            });
        };
        auto restore = [hostChanged](auto const&, auto const&) { hostChanged(true); };
        mode = widget.GameBarDisplayModeChanged(auto_revoke, restore);
        visible = widget.VisibleChanged(auto_revoke, restore);
        bounds = widget.WindowBoundsChanged(auto_revoke, [hostChanged](auto const&, auto const&) { hostChanged(false); });
        try {
            tracker = XboxGameBarAppTargetTracker(widget);
            target = tracker.TargetChanged(auto_revoke, restore);
        } catch (hresult_error const&) { /* Bounds and visibility still cover hosts without target tracking. */ }
        dpi = display.DpiChanged(auto_revoke, [weak](auto const&, auto const&) {
            if (auto v=weak.lock()) v->refresh(true);
        });
        canvas.SizeChanged([weak](auto const&, auto const&) { if (auto v=weak.lock()) v->place(); });
        frame.Content(root);
        std::lock_guard<std::mutex> lock(targetsMutex);
        targets.push_back({dispatcher, weak});
    }
};

void refreshOverlays(bool center) {
    std::lock_guard<std::mutex> lock(targetsMutex);
    targets.erase(std::remove_if(targets.begin(), targets.end(), [](auto const& t) {
        return t.view.expired();
    }), targets.end());
    for (auto const& t : targets) {
        try {
            t.dispatcher.TryRunAsync(CoreDispatcherPriority::Normal, [weak=t.view,center] {
                if (auto view = weak.lock()) view->refresh(center);
            });
        } catch (hresult_error const&) { /* View is closing. */ }
    }
}

void attachView(XboxGameBarWidgetActivatedEventArgs const& args) {
    auto window = Xaml::Window::Current();
    Controls::Frame frame;
    window.Content(frame);
    XboxGameBarWidget host{nullptr};
    if (args) host = XboxGameBarWidget(args, window.CoreWindow(), frame);
    std::shared_ptr<Overlay> overlay;
    std::shared_ptr<Editor> editor;
    if (args && args.AppExtensionId() == L"Reticle") {
        overlay = std::make_shared<Overlay>();
        overlay->start(host, frame);
    } else {
        editor = std::make_shared<Editor>(currentConfig(), [](Config const& c) {
            auto values = preferences().Values();
            auto profile = encode(c);
            values.Insert(L"Current", profile);
            if (c.fovPreset > 0 && c.fovPreset < static_cast<int>(std::size(builtinNames)))
                values.Insert(builtinNames[c.fovPreset], profile);
            refreshOverlays(false);
        }, [] { refreshOverlays(true); }, [](std::wstring const& name, Config const& c) {
            if (name.empty() || name.size()>64 || isBuiltin(name)) throw hresult_invalid_argument();
            customPresets().Insert(name, encode(c));
        }, [](std::wstring const& name) {
            if (isBuiltin(name)) throw hresult_invalid_argument();
            auto values = customPresets();
            if (values.HasKey(name)) values.Remove(name);
        }, readPresets());
        frame.Content(editor->root);
        window.Activated([weak=std::weak_ptr<Editor>(editor)](auto const&, winrt::Windows::UI::Core::WindowActivatedEventArgs const& e) {
            if (e.WindowActivationState() != winrt::Windows::UI::Core::CoreWindowActivationState::Deactivated)
                if (auto view = weak.lock()) view->reload(currentConfig(), readPresets());
        });
    }
    // Each activation owns a different CoreWindow, including the companion settings view.
    auto closed = std::make_shared<event_token>();
    *closed = window.Closed([closed, host, editor, overlay](auto const& sender, auto const&) {
        sender.template as<Xaml::Window>().Closed(*closed);
    });
    window.Activate();
    if (overlay) overlay->refresh(true);
}

struct App : Xaml::ApplicationT<App> {
    void OnLaunched(Activation::LaunchActivatedEventArgs const& e) {
        if (e.PrelaunchActivated()) return;
        if (Xaml::Window::Current().Content()) Xaml::Window::Current().Activate();
        else attachView(nullptr);
    }
    void OnActivated(Activation::IActivatedEventArgs const& e) {
        if (e.Kind() != Activation::ActivationKind::Protocol) return;
        auto protocol = e.try_as<Activation::IProtocolActivatedEventArgs>();
        if (!protocol || protocol.Uri().SchemeName() != L"ms-gamebarwidget") return;
        auto args = e.try_as<XboxGameBarWidgetActivatedEventArgs>();
        if (args && args.IsLaunchActivation() &&
            (args.AppExtensionId() == L"Reticle" || args.AppExtensionId() == L"ReticleSettings")) attachView(args);
    }
};

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    init_apartment(apartment_type::multi_threaded);
    Xaml::Application::Start([](auto const&) { make<App>(); });
    return 0;
}
