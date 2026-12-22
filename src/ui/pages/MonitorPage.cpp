#include "ui/pages/MonitorPage.h"

#include "core/Mccs.h"
#include "ui/Widgets.h"
#include "ui/pages/Shared.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace radiance::ui
{
    namespace
    {
        constexpr const char* kInputDialog = "切换输入源";

        std::string Supports(const MonitorCapability& cap)
        {
            std::string out;
            const auto add = [&](const char* part) {
                if (!out.empty())
                    out += " \xC2\xB7 ";
                out += part;
            };
            if (cap.supportsBrightness) add("亮度");
            if (cap.supportsContrast) add("对比度");
            if (cap.supportsRgbGain || cap.supportsRedGain || cap.supportsGreenGain) add("色彩");
            if (cap.supportsInputSource) add("输入");
            return out.empty() ? (cap.refusal.empty() ? "DDC/CI 无响应" : cap.refusal) : out;
        }
    }

    MonitorPage::MonitorPage(PageContext& context) : Page(context) {}

    MonitorPage::~MonitorPage()
    {
        if (probe_.valid())
            probe_.wait();
    }

    void MonitorPage::OnShow()
    {
        if (!probed_ && !probe_.valid())
            BeginProbe();
    }

    void MonitorPage::BeginProbe()
    {
        if (probe_.valid())
            return;  // already asking
        IMonitorControl* monitors = ctx_.services.monitors.get();
        probe_ = std::async(std::launch::async, [monitors] { return monitors->Probe(); });
    }

    void MonitorPage::Revert(const MonitorCapability& cap)
    {
        IMonitorControl& monitors = *ctx_.services.monitors;
        PanelSettings& panel = ctx_.settings.PanelFor(cap.index);
        if (panel.originalBrightness >= 0) monitors.Write(cap.index, mccs::kBrightness, panel.originalBrightness);
        if (panel.originalContrast >= 0) monitors.Write(cap.index, mccs::kContrast, panel.originalContrast);
        if (panel.originalRed >= 0) monitors.Write(cap.index, mccs::kRedGain, panel.originalRed);
        if (panel.originalGreen >= 0) monitors.Write(cap.index, mccs::kGreenGain, panel.originalGreen);
        if (panel.originalBlue >= 0) monitors.Write(cap.index, mccs::kBlueGain, panel.originalBlue);
        // The sliders fall back to what the probe read; make that the restored values.
        for (MonitorCapability& c : caps_)
        {
            if (c.index != cap.index)
                continue;
            if (panel.originalBrightness >= 0) c.brightness.current = panel.originalBrightness;
            if (panel.originalContrast >= 0) c.contrast.current = panel.originalContrast;
            if (panel.originalRed >= 0) c.redGain.current = panel.originalRed;
            if (panel.originalGreen >= 0) c.greenGain.current = panel.originalGreen;
            if (panel.originalBlue >= 0) c.blueGain.current = panel.originalBlue;
        }
        const int index = panel.monitorIndex;
        panel = PanelSettings{};
        panel.monitorIndex = index;
        ctx_.host.SettingsChanged();
    }

    void MonitorPage::Draw(ImVec2 area)
    {
        if (probe_.valid() && probe_.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        {
            caps_ = probe_.get();
            probed_ = true;
            selected_ = std::clamp(selected_, 0, std::max(0, static_cast<int>(caps_.size()) - 1));
        }
        TwoPanels(area, 0.44f, [&] { DrawMonitors(); }, [&] { DrawControls(); });
        if (openInputDialog_)
        {
            OpenDialog(kInputDialog);
            openInputDialog_ = false;
        }
        DrawInputDialog();
    }

    // ------------------------------------------------------------------ left: the monitors

    void MonitorPage::DrawMonitors()
    {
        SectionTitle("显示器", "DDC/CI");
        if (!probed_)
        {
            // The UI source's progress ring, turning while the monitors answer.
            const float w = ImGui::GetContentRegionAvail().x;
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(w, S(110)));
            const float t = static_cast<float>(std::fmod(ImGui::GetTime(), 1.2) / 1.2);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 centre(at.x + w * 0.5f, at.y + S(44));
            ProgressRing(dl, centre, S(26), 0.25f + 0.5f * t);
            const char* text = "正在检测显示器支持的功能…";
            const float tw = Measure(Type::Small, text).x;
            PaintText(dl, Type::Small, ImVec2(at.x + (w - tw) * 0.5f, at.y + S(86)), Col(c::text::caption), text);
            return;
        }
        if (caps_.empty())
            Note("无响应", "未收到显示器响应，请确认显示器和连接线支持 DDC/CI。");

        for (size_t i = 0; i < caps_.size(); ++i)
        {
            const MonitorCapability& cap = caps_[i];
            CardSpec card;
            card.title = cap.description;
            card.info = Supports(cap);
            card.selected = static_cast<int>(i) == selected_;
            card.icon = Icon::Monitor;
            card.height = 74;
            char id[32];
            std::snprintf(id, sizeof(id), "##monitor%zu", i);
            if (Card(id, card) == CardResult::Clicked)
                selected_ = static_cast<int>(i);
        }
        if (Button("重新检测##probe", ImVec2(0, 34), ButtonKind::Normal, Icon::Refresh))
        {
            probed_ = false;
            BeginProbe();
        }

        if (selected_ >= 0 && selected_ < static_cast<int>(caps_.size()) && !caps_[static_cast<size_t>(selected_)].deviceName.empty())
        {
            Separator();
            SectionTitle("此显示器的色彩", "软件调节");
            Caption("仅影响当前显示器，无需 DDC/CI 支持。");
            MonitorColour& colour = ctx_.settings.ColourFor(caps_[static_cast<size_t>(selected_)].deviceName);
            bool changed = false;
            changed |= Slider("##panelGamma", &colour.gammaPercent, { "伽马", 50, 150, 100, Percent, nullptr, false });
            changed |= Slider("##panelWarmth", &colour.warmthPercent, { "暖色强度", 0, 100, std::nullopt, Percent, nullptr, false });
            if (changed)
                ctx_.host.ColourChanged();
        }
    }

    // ------------------------------------------------------------------ right: the panel's own controls

    void MonitorPage::DrawControls()
    {
        if (!probed_ || caps_.empty() || selected_ < 0 || selected_ >= static_cast<int>(caps_.size()))
        {
            SectionTitle("硬件控制");
            Caption(probed_ ? "未检测到可通过 DDC/CI 控制的显示器。" : "正在等待显示器响应…");
            return;
        }
        IMonitorControl& monitors = *ctx_.services.monitors;
        const MonitorCapability& cap = caps_[static_cast<size_t>(selected_)];
        PanelSettings& panel = ctx_.settings.PanelFor(cap.index);
        ImGui::PushID(cap.index);
        SectionTitle(cap.description.c_str(), "硬件调节");
        if (!cap.AnyControl())
        {
            Caption(cap.refusal.empty() ? "此显示器未响应 DDC/CI 请求。" : cap.refusal);
            ImGui::PopID();
            return;
        }
        Caption("设置直接写入显示器，退出 Radiance 后仍会保留。");

        // The first change to a control remembers what the monitor had, for "恢复原值".
        const auto remember = [](int& original, int current) {
            if (original < 0)
                original = current;
        };
        if (cap.supportsBrightness)
        {
            int v = panel.brightness >= 0 ? panel.brightness : cap.brightness.ToPercent(cap.brightness.current);
            if (Slider("##brightness", &v, { "亮度", 0, 100, std::nullopt, Percent, nullptr, false }))
            {
                remember(panel.originalBrightness, cap.brightness.current);
                panel.brightness = v;
                monitors.Write(cap.index, mccs::kBrightness, cap.brightness.FromPercent(v));
                ctx_.host.SettingsChanged();
            }
        }
        if (cap.supportsContrast)
        {
            int v = panel.contrast >= 0 ? panel.contrast : cap.contrast.ToPercent(cap.contrast.current);
            if (Slider("##contrast", &v, { "对比度", 0, 100, std::nullopt, Percent, nullptr, false }))
            {
                remember(panel.originalContrast, cap.contrast.current);
                panel.contrast = v;
                monitors.Write(cap.index, mccs::kContrast, cap.contrast.FromPercent(v));
                ctx_.host.SettingsChanged();
            }
        }
        if (cap.supportsRgbGain)
        {
            int v = std::max(0, panel.lowBlue);
            if (Slider("##lowBlue", &v, { "低蓝光", 0, 100, std::nullopt, Percent,
                    "在当前设置基础上降低蓝色增益，适合夜间使用。", false }))
            {
                remember(panel.originalBlue, cap.blueGain.current);
                panel.lowBlue = v;
                const int from = cap.blueGain.ToPercent(panel.originalBlue);
                monitors.Write(cap.index, mccs::kBlueGain, cap.blueGain.FromPercent(from * (100 - v * 7 / 10) / 100));
                ctx_.host.SettingsChanged();
            }
        }
        if (cap.supportsRedGain)
        {
            int v = panel.redGain >= 0 ? panel.redGain : cap.redGain.ToPercent(cap.redGain.current);
            if (Slider("##redGain", &v, { "红色增益", 0, 100, std::nullopt, Percent, nullptr, false }))
            {
                remember(panel.originalRed, cap.redGain.current);
                panel.redGain = v;
                monitors.Write(cap.index, mccs::kRedGain, cap.redGain.FromPercent(v));
                ctx_.host.SettingsChanged();
            }
        }
        if (cap.supportsGreenGain)
        {
            int v = panel.greenGain >= 0 ? panel.greenGain : cap.greenGain.ToPercent(cap.greenGain.current);
            if (Slider("##greenGain", &v, { "绿色增益", 0, 100, std::nullopt, Percent, nullptr, false }))
            {
                remember(panel.originalGreen, cap.greenGain.current);
                panel.greenGain = v;
                monitors.Write(cap.index, mccs::kGreenGain, cap.greenGain.FromPercent(v));
                ctx_.host.SettingsChanged();
            }
        }
        if (cap.supportsInputSource)
        {
            Separator();
            SectionTitle("输入源");
            std::vector<std::string> names;
            int index = -1;
            for (size_t i = 0; i < cap.inputSources.size(); ++i)
            {
                names.push_back(mccs::InputSourceName(cap.inputSources[i]));
                if (cap.currentInputSource && *cap.currentInputSource == cap.inputSources[i])
                    index = static_cast<int>(i);
            }
            const int was = index;
            if (Combo("##inputSource", &index, names) && index >= 0 && index != was)
            {
                inputMonitor_ = cap.index;
                inputValue_ = cap.inputSources[static_cast<size_t>(index)];
                openInputDialog_ = true;
            }
            Caption("名称遵循 DDC/CI 标准，部分显示器的输入编号可能不同。");
        }

        const std::string problem = monitors.LastProblem();
        if (!problem.empty())
            Note("未生效", problem);

        Separator();
        if (Button("恢复原值##revert", ImVec2(0, 34), ButtonKind::Normal, Icon::Reset, panel.HasOriginals()))
            Revert(cap);
        Tip("恢复 Radiance 调节前的显示器设置。");
        ImGui::PopID();
    }

    void MonitorPage::DrawInputDialog()
    {
        if (!BeginDialog(kInputDialog, 400))
            return;
        const std::string name = mccs::InputSourceName(inputValue_);
        SectionTitle(("切换至 " + name + "?").c_str());
        Caption("此显示器将显示来自以下输入源的画面：" + name + "。如需切回，请使用显示器按键，或在另一块屏幕上操作 Radiance。");
        const float half = Split(2);
        const bool cancel = Button("取消##input", ImVec2(half, 34)) || ImGui::IsKeyPressed(ImGuiKey_Escape);
        ImGui::SameLine();
        const bool go = Button("切换##input", ImVec2(half, 34), ButtonKind::Accent, Icon::Check);
        if (go)
        {
            ctx_.services.monitors->Write(inputMonitor_, mccs::kInputSource, inputValue_);
            for (MonitorCapability& cap : caps_)
            {
                if (cap.index == inputMonitor_)
                    cap.currentInputSource = inputValue_;
            }
            CloseDialog();
        }
        else if (cancel)
        {
            CloseDialog();
        }
        EndDialog();
    }
}
