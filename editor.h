#pragma once
#include <winrt/Windows.UI.Xaml.Automation.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Input.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.Graphics.Display.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace crosshair_settings {
namespace X = winrt::Windows::UI::Xaml;
namespace C = X::Controls;
using X::Automation::AutomationProperties;
using winrt::box_value;
using winrt::hstring;

struct Editor {
    C::ScrollViewer root;

    Editor(Config initial, std::function<void(Config const&)> changed,
           std::function<void()> center, std::function<void(std::wstring const&, Config const&)> save,
           std::function<void(std::wstring const&)> erase, std::map<std::wstring, Config> presets)
        : current(initial), onChange(std::move(changed)), onCenter(std::move(center)),
          onSave(std::move(save)), onErase(std::move(erase)), profiles(std::move(presets)) {
        body.Padding({14,10,14,18});
        body.Spacing(8);
        root.HorizontalScrollMode(C::ScrollMode::Disabled);
        root.HorizontalScrollBarVisibility(C::ScrollBarVisibility::Disabled);
        root.VerticalScrollBarVisibility(C::ScrollBarVisibility::Auto);
        root.HorizontalContentAlignment(X::HorizontalAlignment::Stretch);
        root.Content(body);
        setBackground();
        root.ActualThemeChanged([this](auto const&, auto const&) { setBackground(); });

        auto heading = label(L"准星样式预览", 17);
        visible.OnContent(box_value(L"显示"));
        visible.OffContent(box_value(L"隐藏"));
        visible.HorizontalAlignment(X::HorizontalAlignment::Right);
        AutomationProperties::SetName(visible, L"显示准心");
        appendPair(body, heading, visible);
        visible.Toggled([this](auto const&, auto const&) {
            if (!syncing) { current.visible = visible.IsOn(); publish(); }
        });
        C::Border frame;
        frame.MinHeight(116);
        frame.CornerRadius({6,6,6,6});
        frame.Background(X::Media::SolidColorBrush({255,37,44,53}));
        preview.HorizontalAlignment(X::HorizontalAlignment::Center);
        preview.VerticalAlignment(X::VerticalAlignment::Center);
        C::StackPanel samples;
        samples.Orientation(C::Orientation::Horizontal);
        samples.HorizontalAlignment(X::HorizontalAlignment::Center);
        samples.VerticalAlignment(X::VerticalAlignment::Center);
        samples.Spacing(20);
        ultimatePreview.VerticalAlignment(X::VerticalAlignment::Center);
        AutomationProperties::SetName(preview,L"普通准星样式");
        AutomationProperties::SetName(ultimatePreview,L"大招青环样式");
        samples.Children().Append(preview);
        samples.Children().Append(ultimatePreview);
        frame.Child(samples);
        body.Children().Append(frame);

        body.Children().Append(label(L"方案",17));
        presetBox.PlaceholderText(L"选择并应用方案");
        presetBox.HorizontalAlignment(X::HorizontalAlignment::Stretch);
        AutomationProperties::SetName(presetBox, L"选择并应用方案");
        presetName.PlaceholderText(L"新方案名称");
        AutomationProperties::SetName(presetName, L"方案名称");
        presetName.MaxLength(32);
        auto saveButton = button(L"保存方案", [this] { saveProfile(); });
        removeButton = button(L"删除方案", [this] { removeProfile(); });
        saveButton.HorizontalAlignment(X::HorizontalAlignment::Stretch);
        removeButton.HorizontalAlignment(X::HorizontalAlignment::Stretch);
        appendPair(body, presetBox, removeButton);
        fovPanel.Spacing(6);
        fovHelp.TextWrapping(X::TextWrapping::Wrap);
        fovHelp.FontSize(13);
        fovPanel.Children().Append(fovHelp);
        auto angleBox = [](C::TextBox const& box, wchar_t const* name) {
            box.Header(box_value(name));
            AutomationProperties::SetName(box,name);
            box.PlaceholderText(L"1–179°");
            box.MaxLength(6);
        };
        angleBox(referenceBox,L"标定 FOV");
        angleBox(gameBox,L"游戏 FOV");
        onCommit(referenceBox, [this] { commitAngle(referenceBox,current.referenceFov); });
        onCommit(gameBox, [this] { commitAngle(gameBox,current.gameFov); });
        appendPair(fovPanel,referenceBox,gameBox);
        ultimatePanel.Spacing(6);
        ultimateSwitch.Header(box_value(L"同时显示大招准星"));
        ultimateSwitch.OnContent(box_value(L"青色空心环"));
        ultimateSwitch.OffContent(box_value(L"关闭"));
        AutomationProperties::SetName(ultimateSwitch,L"同时显示大招准星");
        ultimateSwitch.Toggled([this](auto const&, auto const&) {
            if (syncing || current.fovPreset != 1) return;
            current.showUltimate = ultimateSwitch.IsOn();
            ultimateFields.Visibility(current.showUltimate ? X::Visibility::Visible : X::Visibility::Collapsed);
            publish();
        });
        ultimatePanel.Children().Append(ultimateSwitch);
        angleBox(ultimateBox,L"大招 FOV");
        ultimateBox.PlaceholderText(L"自动");
        trimBox.Header(box_value(L"大招纵向微调（像素）"));
        AutomationProperties::SetName(trimBox,L"大招纵向微调（像素）");
        trimBox.MaxLength(6);
        onCommit(ultimateBox, [this] { commitUltimateAngle(); });
        onCommit(trimBox, [this] {
            if (syncing || current.fovPreset != 1) return;
            if (trimBox.Text().empty()) trimBox.Text(L"0");
            commitOffset(trimBox,current.ultimateTrim);
        });
        appendPair(ultimateFields,ultimateBox,trimBox);
        auto ultimateHint = label(L"按玩家视频估算，大招 FOV 为普通 FOV 的 1.25 倍，普通 FOV 达到 104° 后封顶为 130°。可填实测值覆盖。微调填正数向下、负数向上。",13);
        ultimateHint.TextWrapping(X::TextWrapping::Wrap);
        ultimateFields.Spacing(4);
        ultimateFields.Children().Append(ultimateHint);
        ultimatePanel.Children().Append(ultimateFields);
        fovPanel.Children().Append(ultimatePanel);
        fovResult.TextWrapping(X::TextWrapping::Wrap);
        AutomationProperties::SetLiveSetting(fovResult, X::Automation::Peers::AutomationLiveSetting::Polite);
        fovPanel.Children().Append(fovResult);
        body.Children().Append(fovPanel);
        appendPair(body, presetName, saveButton);
        presetBox.SelectionChanged([this](auto const&, auto const&) {
            if (syncing || presetBox.SelectedIndex() < 0) return;
            auto name = selectedName();
            auto found = profiles.find(name);
            if (found == profiles.end()) return;
            current = found->second;
            refresh();
            publish(false);
            presetName.Text(isBuiltin(name) ? L"" : hstring(name));
            removeButton.IsEnabled(!isBuiltin(name));
            status.Text(L"已应用“" + name + L"”");
        });

        prepareChoices(shape, L"形状", {L"十字",L"圆形",L"十字加圆",L"点",L"T 形",L"方形",L"菱形"});
        prepareChoices(dot, L"中心点", {L"关闭", L"圆点", L"方点"});
        appendPair(body, shape, dot);
        shape.SelectionChanged([this](auto const&, auto const&) {
            if (!syncing && shape.SelectedIndex() >= 0) { current.shape = shape.SelectedIndex(); publish(); }
        });
        dot.SelectionChanged([this](auto const&, auto const&) {
            if (!syncing && dot.SelectedIndex() >= 0) { current.dot = dot.SelectedIndex(); publish(); }
        });
        appendPair(body, slider(L"大小", &Config::size, 0, 50), slider(L"线宽", &Config::width, 1, 5));
        appendPair(body, slider(L"中心间距", &Config::gap, 0, 15), slider(L"描边", &Config::outline, 0, 3));
        auto opacity = slider(L"不透明度", &Config::alpha, 0, 255);
        colorBox.Header(box_value(L"颜色 · RGB"));
        colorBox.PlaceholderText(L"#00FF00");
        colorBox.MinWidth(0);
        colorBox.MaxLength(7);
        onCommit(colorBox, [this] { commitColor(); });
        C::Grid colorRow;
        colorRow.ColumnSpacing(4);
        colorRow.ColumnDefinitions().Append(C::ColumnDefinition{});
        C::ColumnDefinition chipColumn;
        chipColumn.Width({38,X::GridUnitType::Pixel});
        colorRow.ColumnDefinitions().Append(chipColumn);
        colorRow.Children().Append(colorBox);
        C::Button palette;
        palette.HorizontalAlignment(X::HorizontalAlignment::Stretch);
        palette.VerticalAlignment(X::VerticalAlignment::Bottom);
        palette.Padding({4,4,4,4});
        chip.Width(19);
        chip.Height(19);
        chip.CornerRadius({3,3,3,3});
        palette.Content(chip);
        AutomationProperties::SetName(palette,L"打开调色板");
        C::ToolTipService::SetToolTip(palette,box_value(L"打开调色板"));
        picker.IsColorChannelTextInputVisible(false);
        picker.IsHexInputVisible(false);
        picker.IsColorPreviewVisible(false);
        C::Flyout flyout;
        flyout.Content(picker);
        palette.Flyout(flyout);
        picker.ColorChanged([this](auto const&, C::ColorChangedEventArgs const& args) {
            auto c = args.NewColor();
            unsigned value = (unsigned(c.R)<<16) | (unsigned(c.G)<<8) | c.B;
            if (syncing || current.rgb == value) return;
            current.rgb = value;
            updateColor();
            publish();
        });
        C::Grid::SetColumn(palette,1);
        colorRow.Children().Append(palette);
        appendPair(body, opacity, colorRow);

        auto position = label(L"位置微调", 17);
        auto centerButton = button(L"恢复居中", [this] {
            current.x = current.y = 0;
            current.fovPreset = 0;
            current.referenceFov = current.gameFov = 0;
            presetBox.SelectedIndex(-1);
            removeButton.IsEnabled(false);
            refresh();
            publish();
            try { onCenter(); status.Text(L"偏移已归零，已请求屏幕居中"); }
            catch (...) { status.Text(L"偏移已归零，请在准心小组件中重新居中"); }
        });
        centerButton.HorizontalAlignment(X::HorizontalAlignment::Right);
        appendPair(body, position, centerButton);
        for (auto const& field : {xBox, yBox, stepBox}) field.MaxLength(6);
        xBox.Header(box_value(L"水平偏移（像素）"));
        yBox.Header(box_value(L"垂直偏移（像素）"));
        onCommit(xBox, [this] { commitOffset(xBox,current.x); });
        onCommit(yBox, [this] { commitOffset(yBox,current.y); });
        appendPair(body, xBox, yBox);
        stepBox.Header(box_value(L"每次微调（像素）"));
        stepBox.Text(L"5");
        onCommit(stepBox, [this] { commitStep(); });
        C::Grid arrows;
        arrows.ColumnSpacing(2);
        auto arrow = [&](wchar_t const* glyph, wchar_t const* name, int dx, int dy, int column) {
            C::ColumnDefinition col;
            arrows.ColumnDefinitions().Append(col);
            auto control = button(glyph, [this,dx,dy] {
                if (!commitStep()) return;
                current.x = std::clamp(current.x + dx*step, -8192, 8192);
                current.y = std::clamp(current.y + dy*step, -8192, 8192);
                xBox.Text(winrt::to_hstring(current.x));
                yBox.Text(winrt::to_hstring(current.y));
                publish();
            });
            control.MinWidth(0);
            control.Padding({0,4,0,4});
            control.HorizontalAlignment(X::HorizontalAlignment::Stretch);
            AutomationProperties::SetName(control, name);
            C::Grid::SetColumn(control, column);
            arrows.Children().Append(control);
        };
        arrow(L"←",L"左移", -1, 0, 0); arrow(L"↑",L"上移", 0, -1, 1);
        arrow(L"↓",L"下移", 0, 1, 2); arrow(L"→",L"右移", 1, 0, 3);
        arrows.VerticalAlignment(X::VerticalAlignment::Bottom);
        appendPair(body, stepBox, arrows);

        status.FontSize(13);
        status.TextWrapping(X::TextWrapping::Wrap);
        AutomationProperties::SetLiveSetting(status, X::Automation::Peers::AutomationLiveSetting::Polite);
        body.Children().Append(status);
        listProfiles();
        refresh();
    }
    Editor(Editor const&) = delete;
    Editor& operator=(Editor const&) = delete;
    void reload(Config latest, std::map<std::wstring,Config> available) {
        auto selected = selectedName();
        current = latest;
        profiles = std::move(available);
        listProfiles(profiles.count(selected) ? selected : L"");
        refresh();
    }

private:
    Config current;
    std::function<void(Config const&)> onChange;
    std::function<void()> onCenter;
    std::function<void(std::wstring const&, Config const&)> onSave;
    std::function<void(std::wstring const&)> onErase;
    std::map<std::wstring, Config> profiles;
    bool syncing = false;
    int step = 5;
    C::StackPanel body;
    C::Image preview, ultimatePreview;
    C::ToggleSwitch visible;
    C::ComboBox shape, dot, presetBox;
    C::TextBox colorBox, xBox, yBox, stepBox, presetName;
    C::StackPanel fovPanel, ultimatePanel, ultimateFields;
    C::ToggleSwitch ultimateSwitch;
    C::TextBox referenceBox, gameBox, ultimateBox, trimBox;
    C::TextBlock fovHelp, fovResult;
    C::ColorPicker picker;
    C::Border chip;
    C::Button removeButton{nullptr};
    C::TextBlock status;
    struct Range { C::Slider control; C::TextBlock caption; std::wstring name; int Config::*field; };
    std::vector<Range> ranges;

    void setBackground() {
        namespace View = winrt::Windows::UI::ViewManagement;
        auto color = root.ActualTheme() == X::ElementTheme::Dark
            ? winrt::Windows::UI::Color{255,32,33,36} : winrt::Windows::UI::Color{255,250,250,251};
        if (View::AccessibilitySettings{}.HighContrast()) color = View::UISettings{}.UIElementColor(View::UIElementType::Window);
        root.Background(X::Media::SolidColorBrush(color));
    }

    static C::TextBlock label(wchar_t const* text, double size = 14) {
        C::TextBlock block;
        block.Text(text);
        block.FontSize(size);
        block.VerticalAlignment(X::VerticalAlignment::Center);
        return block;
    }
    static void appendPair(C::StackPanel const& panel, X::FrameworkElement const& left, X::FrameworkElement const& right) {
        C::Grid grid;
        grid.ColumnSpacing(10);
        grid.ColumnDefinitions().Append(C::ColumnDefinition{});
        grid.ColumnDefinitions().Append(C::ColumnDefinition{});
        C::Grid::SetColumn(right,1);
        grid.Children().Append(left);
        grid.Children().Append(right);
        panel.Children().Append(grid);
    }
    static C::Button button(wchar_t const* text, std::function<void()> action) {
        C::Button b;
        b.Content(box_value(text));
        b.Click([action=std::move(action)](auto const&,auto const&) { action(); });
        return b;
    }
    static void prepareChoices(C::ComboBox const& c, wchar_t const* name, std::initializer_list<wchar_t const*> choices) {
        c.Header(box_value(name));
        c.HorizontalAlignment(X::HorizontalAlignment::Stretch);
        for (auto choice : choices) c.Items().Append(box_value(choice));
    }
    static void onCommit(C::TextBox const& box, std::function<void()> action) {
        box.LostFocus([action](auto const&,auto const&) { action(); });
        box.KeyDown([action](auto const&, X::Input::KeyRoutedEventArgs const& e) {
            if (e.Key() == winrt::Windows::System::VirtualKey::Enter) { action(); e.Handled(true); }
        });
    }
    C::StackPanel slider(wchar_t const* name, int Config::*field, int minimum, int maximum) {
        C::StackPanel panel;
        auto caption = label(name);
        C::Slider control;
        control.Minimum(minimum);
        control.Maximum(maximum);
        control.StepFrequency(1);
        AutomationProperties::SetName(control,name);
        control.ValueChanged([this,name,field,caption](auto const&, C::Primitives::RangeBaseValueChangedEventArgs const& args) {
            if (syncing) return;
            current.*field = static_cast<int>(std::lround(args.NewValue()));
            caption.Text(std::wstring(name) + L"  " + std::to_wstring(current.*field));
            publish();
        });
        ranges.push_back({control, caption, name, field});
        panel.Children().Append(caption);
        panel.Children().Append(control);
        return panel;
    }
    void draw() {
        auto cfg = current;
        cfg.x = cfg.y = 0;
        auto display = winrt::Windows::Graphics::Display::DisplayInformation::GetForCurrentView();
        const double scale = display.RawPixelsPerViewPixel();
        drawPreview(preview, cfg, scale);
        const bool second = showUltimateMark(current);
        ultimatePreview.Visibility(second ? X::Visibility::Visible : X::Visibility::Collapsed);
        if (second) drawPreview(ultimatePreview,ultimateStyle(current),scale);
        if (current.fovPreset) {
            const auto height = static_cast<int>(display.ScreenHeightInRawPixels());
            const auto width = static_cast<int>(display.ScreenWidthInRawPixels());
            int offset = effectiveY(current,height,width);
            std::wstring text = current.fovPreset == 1 ? L"普通准星纵向偏移  " : L"实际纵向偏移  ";
            text += std::to_wstring(offset) + L" 像素";
            if (current.fovPreset == 1 && current.showUltimate) {
                const double angle = effectiveUltimateFov(current);
                if (angle > 0) {
                    text += current.ultimateFov > 0 ? L"\n大招 FOV（手动）  " : L"\n大招 FOV（自动）  ";
                    text += angleText(angle) + L"°  ·  青环纵向偏移 " +
                            std::to_wstring(ultimateY(current,height,width)) + L" 像素";
                } else {
                    text += L"\n填写游戏 FOV 或大招 FOV 后显示青环";
                }
            }
            fovResult.Text(text);
        }
    }
    void refresh() {
        syncing = true;
        shape.SelectedIndex(current.shape);
        dot.SelectedIndex(current.dot);
        visible.IsOn(current.visible);
        for (auto const& range : ranges) {
            range.control.Value(current.*range.field);
            range.caption.Text(range.name + L"  " + std::to_wstring(current.*range.field));
        }
        updateColor();
        xBox.Text(winrt::to_hstring(current.x));
        yBox.Text(winrt::to_hstring(current.y));
        const bool wolf = current.fovPreset == 1;
        ultimatePanel.Visibility(wolf ? X::Visibility::Visible : X::Visibility::Collapsed);
        ultimateSwitch.IsOn(current.showUltimate);
        ultimateFields.Visibility(current.showUltimate ? X::Visibility::Visible : X::Visibility::Collapsed);
        ultimateBox.Text(angleText(current.ultimateFov));
        trimBox.Text(winrt::to_hstring(current.ultimateTrim));
        gameBox.Header(box_value(wolf ? L"游戏 FOV（普通）" : L"游戏 FOV"));
        AutomationProperties::SetName(gameBox,wolf ? L"游戏 FOV（普通）" : L"游戏 FOV");
        yBox.Header(box_value(wolf ? L"原工具纵向偏移（像素）" :
                              (current.fovPreset == 2 || current.fovPreset == 3) ? L"标定纵向偏移（像素）" : L"垂直偏移（像素）"));
        fovHelp.Text(wolf
            ? L"填写游戏 FOV 后采用《公式流炸撤离焚诀》的红狼 88 米公式。留空使用原工具点位。修改原工具纵向偏移可给公式点位添加微调。非 16:9 需手动微调。"
            : current.fovPreset == 3 ? L"左键腰射。地图标点距离 250 米时，将橙环中心对准标点。视频以体力条中线为参照。按自己的画幅和 HUD 微调，可另存为命名方案。"
            : L"标定 FOV 暂按 90° 估计，原工具未记录此值，可按实测修改。填入游戏 FOV 后按相同画幅和瞄准状态换算。");
        referenceBox.Visibility(wolf ? X::Visibility::Collapsed : X::Visibility::Visible);
        C::Grid::SetColumn(gameBox,wolf ? 0 : 1);
        C::Grid::SetColumnSpan(gameBox,wolf ? 2 : 1);
        fovPanel.Visibility(current.fovPreset ? X::Visibility::Visible : X::Visibility::Collapsed);
        referenceBox.Text(current.referenceFov ? winrt::to_hstring(current.referenceFov) : L"");
        gameBox.Text(current.gameFov ? winrt::to_hstring(current.gameFov) : L"");
        syncing = false;
        draw();
    }
    void publish(bool manualEdit = true) {
        if (manualEdit && isBuiltin(selectedName())) presetBox.SelectedIndex(-1);
        for (auto& [name,preset] : profiles) {
            if (current.fovPreset && isBuiltin(name) && preset.fovPreset == current.fovPreset) {
                preset.referenceFov = current.referenceFov;
                preset.gameFov = current.gameFov;
                if (current.fovPreset == 1) {
                    preset.showUltimate = current.showUltimate;
                    preset.ultimateFov = current.ultimateFov;
                    preset.ultimateTrim = current.ultimateTrim;
                }
                break;
            }
        }
        draw();
        try { onChange(current); }
        catch (...) { status.Text(L"应用设置失败，请重试"); }
    }
    std::wstring colorText() const {
        wchar_t text[8]{};
        swprintf_s(text,L"#%06X",current.rgb & 0xFFFFFFu);
        return text;
    }
    void updateColor() {
        auto rgb = current.rgb;
        winrt::Windows::UI::Color pixel{255,static_cast<uint8_t>(rgb >> 16),static_cast<uint8_t>(rgb >> 8),static_cast<uint8_t>(rgb)};
        picker.Color(pixel);
        chip.Background(X::Media::SolidColorBrush(pixel));
        colorBox.Text(colorText());
    }
    void commitColor() {
        std::wstring text(colorBox.Text());
        if (!text.empty() && text.front() == L'#') text.erase(0,1);
        if (text.size() != 6 || text.find_first_not_of(L"0123456789abcdefABCDEF") != std::wstring::npos) {
            colorBox.Text(colorText());
            status.Text(L"请输入六位 RGB 色值，例如 #00FF00");
            return;
        }
        unsigned rgb = static_cast<unsigned>(std::stoul(text,nullptr,16));
        if (current.rgb != rgb) { current.rgb = rgb; publish(); }
        updateColor();
    }
    static bool number(C::TextBox const& box, int low, int high, int& out) {
        std::wstring value(box.Text());
        if (value.empty()) return false;
        size_t start = value.front() == L'-' ? 1 : 0;
        if (value.size() == start || value.size() > 6 || value.find_first_not_of(L"0123456789",start) != std::wstring::npos) return false;
        int parsed = std::stoi(value);
        if (parsed < low || parsed > high) return false;
        out = parsed;
        return true;
    }
    void commitOffset(C::TextBox const& box, int& field) {
        int value = field;
        if (!number(box,-8192,8192,value)) status.Text(L"偏移范围为 −8192 到 8192 像素");
        if (value != field) { field = value; publish(); }
        box.Text(winrt::to_hstring(field));
    }
    bool commitStep() {
        bool valid = number(stepBox,1,50,step);
        if (!valid) status.Text(L"微调步长范围为 1 到 50 像素");
        stepBox.Text(winrt::to_hstring(step));
        return valid;
    }
    static std::wstring angleText(double angle) {
        if (angle == 0) return {};
        wchar_t digits[16]{};
        swprintf_s(digits,L"%.2f",angle);
        std::wstring text(digits);
        while (text.back() == L'0') text.pop_back();
        if (text.back() == L'.') text.pop_back();
        return text;
    }
    void commitUltimateAngle() {
        if (syncing || current.fovPreset != 1) return;
        std::wstring text(ultimateBox.Text());
        double value = 0;
        if (!text.empty()) {
            wchar_t* end;
            value = std::wcstod(text.c_str(),&end);
            const auto point = text.find(L'.');
            if (*end || text.find_first_not_of(L"0123456789.") != std::wstring::npos ||
                value < 1 || value > 179 || (point != std::wstring::npos && text.size()-point > 3)) {
                fovResult.Text(L"大招 FOV 可填 1–179°，最多两位小数。留空使用自动值。");
                ultimateBox.Text(angleText(current.ultimateFov));
                return;
            }
        }
        if (current.ultimateFov != value) { current.ultimateFov = value; publish(); }
        ultimateBox.Text(angleText(current.ultimateFov));
    }
    void commitAngle(C::TextBox const& box, int& field) {
        if (syncing || !current.fovPreset) return;
        int value = 0;
        if (!box.Text().empty() && !number(box,1,179,value)) {
            fovResult.Text(L"FOV 请输入 1 到 179 的整数。");
            box.Text(field ? winrt::to_hstring(field) : L"");
            return;
        }
        if (field != value) {
            field = value;
            publish();
        }
        box.Text(field ? winrt::to_hstring(field) : L"");
    }
    std::wstring selectedName() const {
        return presetBox.SelectedIndex() < 0 ? std::wstring() : std::wstring(winrt::unbox_value<hstring>(presetBox.SelectedItem()));
    }
    void listProfiles(std::wstring const& selected = L"") {
        syncing = true;
        presetBox.Items().Clear();
        for (auto const& [name,cfg] : profiles) {
            auto index = presetBox.Items().Size();
            presetBox.Items().Append(box_value(hstring(name)));
            if (name == selected) presetBox.SelectedIndex(static_cast<int>(index));
        }
        removeButton.IsEnabled(!selected.empty() && !isBuiltin(selected));
        syncing = false;
    }
    void saveProfile() {
        std::wstring name(presetName.Text());
        auto first = name.find_first_not_of(L" \t\r\n");
        if (first == std::wstring::npos) { status.Text(L"请输入方案名称"); return; }
        name = name.substr(first,name.find_last_not_of(L" \t\r\n") - first + 1);
        if (isBuiltin(name)) { status.Text(L"内置方案名称已被使用，请换一个名称"); return; }
        try { onSave(name,current); }
        catch (...) { status.Text(L"方案保存失败，请检查名称后重试"); return; }
        profiles.insert_or_assign(name,current);
        presetName.Text(name);
        listProfiles(name);
        status.Text(L"已保存“" + name + L"”");
    }
    void removeProfile() {
        auto name = selectedName();
        if (name.empty() || isBuiltin(name)) return;
        try { onErase(name); }
        catch (...) { status.Text(L"删除失败，请重试"); return; }
        profiles.erase(name);
        presetName.Text(L"");
        listProfiles();
        status.Text(L"已删除“" + name + L"”");
    }
};
}
using Editor = crosshair_settings::Editor;
