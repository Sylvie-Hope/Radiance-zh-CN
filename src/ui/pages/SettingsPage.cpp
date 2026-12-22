#include "ui/pages/SettingsPage.h"

#include "platform/Strings.h"
#include "ui/Widgets.h"
#include "ui/pages/Shared.h"

#include <algorithm>

namespace radiance::ui
{
    namespace
    {
        constexpr const char* kReleasesUrl = "https://github.com/mstlvc/Radiance/releases";

        std::string GroupedHash(const std::string& hash)
        {
            if (hash.size() < 16)
                return hash;
            return hash.substr(0, 4) + " " + hash.substr(4, 4) + " \xE2\x80\xA6 " + hash.substr(hash.size() - 8, 4) + " " + hash.substr(hash.size() - 4);
        }
    }

    SettingsPage::SettingsPage(PageContext& context) : Page(context) {}

    void SettingsPage::OnShow()
    {
        launchWithWindows_ = ctx_.host.LaunchWithWindows();
        if (hash_.empty())
            hash_ = platform::Sha256OfFile(platform::Widen(ctx_.host.ExecutablePath()));
        hashCopied_ = false;
    }

    std::string SettingsPage::DiagnosticsReport() const
    {
        const platform::MachineFacts& m = ctx_.host.Machine();
        std::string r = "Radiance " + ctx_.host.Version() + "\n";
        r += m.windows + "\n";
        r += "显卡：" + m.gpu + (m.nvidia ? " (NVIDIA present)" : "") + "\n";
        r += "显示器：" + std::to_string(m.monitors) + "\n";
        r += std::string("以管理员身份运行：") + (m.elevated ? "是" : "否") + "\n";
        r += "色彩引擎：" + ctx_.services.colour->StatusLine() + "\n";
        for (const DisplayInfo& d : ctx_.services.displays->Displays())
        {
            r += d.deviceName + ": " + d.friendlyName + (d.primary ? " (primary)" : "");
            if (const auto mode = ctx_.services.displays->Current(d.deviceName))
                r += " - " + std::to_string(mode->width) + "x" + std::to_string(mode->height) + " @ " + std::to_string(mode->refreshHz) + " Hz";
            r += "\n";
        }
        return r;
    }

    void SettingsPage::Draw(ImVec2 area)
    {
        TwoPanels(area, 0.5f, [&] { DrawBehaviour(); }, [&] { DrawAbout(); });
    }

    void SettingsPage::DrawBehaviour()
    {
        AppSettings& s = ctx_.settings;
        SectionTitle("常规");
        if (Toggle("开机启动##startup", &launchWithWindows_, "登录 Windows 时在托盘启动并恢复色彩效果。"))
        {
            if (ctx_.host.SetLaunchWithWindows(launchWithWindows_))
            {
                s.startWithWindows = launchWithWindows_;
                ctx_.host.SettingsChanged();
                startupNote_.clear();
            }
            else
            {
                launchWithWindows_ = !launchWithWindows_;
                startupNote_ = "Windows 未允许修改启动项，可能由另一份 Radiance 管理。";
            }
        }
        if (!startupNote_.empty())
            Caption(startupNote_, c::orange);
        if (Toggle("保持桌面合成##composited", &s.keepDesktopComposited,
                s.keepDesktopComposited ? "色彩叠加时更流畅。若游戏有延迟，可尝试关闭。"
                                        : "延迟最低。游戏接管屏幕时可能短暂闪烁。"))
            ctx_.host.SettingsChanged();
        if (Toggle("游戏性能##inGame", &s.inGamePerformance, "全屏时降低或关闭色彩处理。"))
            ctx_.host.SettingsChanged();
        Separator();
        SectionTitle("外观");
        Caption("为 Radiance 或 macOS 风格选择深色或浅色外观。此设置仅影响应用界面。");
        int theme = ThemeFromName(s.theme) == ThemeId::MacOS ? 1 : 0;
        if (ChoiceGrid("##theme", &theme, { "Radiance", "macOS" }, 2))
        {
            const std::string chosen = ThemeName(theme == 1 ? ThemeId::MacOS : ThemeId::Radiance);
            if (chosen != s.theme)
            {
                s.theme = chosen;
                ctx_.host.ThemeChanged();
            }
        }
        int mode = s.lightMode ? 1 : 0;
        if (ChoiceGrid("##themeMode", &mode, { "深色", "浅色" }, 2) && (mode == 1) != s.lightMode)
        {
            s.lightMode = mode == 1;
            ctx_.host.ThemeChanged();
        }
        if (Toggle("背景粒子##particles", &s.particles, "在窗口背景显示缓慢移动的点阵。"))
            ctx_.host.SettingsChanged();

        Separator();
        InfoRow("自然饱和度快捷键", s.quickPopup.Describe());
        InfoRow("显示引擎", ctx_.host.Machine().nvidia ? "NVIDIA + DX11" : "DX11");

        Separator();
        SectionTitle("更新");
        InfoRow("已安装", "Radiance " + ctx_.host.Version());
        Caption("原版更新发布在 GitHub。");
        if (Button("查看原版更新##updates", ImVec2(0, 34), ButtonKind::Normal, Icon::ExternalLink))
            ctx_.host.OpenUrl(kReleasesUrl);

        Separator();
        SectionTitle("诊断");
        Caption(diagnosticsNote_.empty() ? "查看程序启动时检测到的设备信息。" : diagnosticsNote_);
        const float half = Split(2);
        if (Button("复制诊断信息##diag", ImVec2(half, 34), ButtonKind::Normal, Icon::Copy))
            diagnosticsNote_ = ctx_.host.CopyText(DiagnosticsReport()) ? "已复制设备信息，其中不含个人资料。" : "无法访问剪贴板，请稍后重试。";
        ImGui::SameLine();
        if (Button("打开配置目录##folder", ImVec2(half, 34), ButtonKind::Normal, Icon::ExternalLink))
            ctx_.host.OpenSettingsFolder();
    }

    void SettingsPage::DrawAbout()
    {
        // The Radiance block: mark, name, what it does.
        {
            const float w = ImGui::GetContentRegionAvail().x;
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(w, S(56)));
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const float tile = S(56);
            dl->AddRectFilled(at, at + ImVec2(tile, tile), Col(c::element::filling), S(c::element::rounding));
            dl->AddRect(at, at + ImVec2(tile, tile), Col(c::accent, 0.6f), S(c::element::rounding));
            DrawMark(dl, at + ImVec2(tile, tile) * 0.5f, S(30), Col(c::accent), Col(c::accent, 0.08f));
            const float textX = at.x + tile + S(16);
            PaintText(dl, Type::Brand, ImVec2(textX, at.y + S(2)), Col(c::text::text_active), "Radiance");
            const float nameW = Measure(Type::Brand, "Radiance").x;
            PaintText(dl, Type::SmallMedium, ImVec2(textX + nameW + S(8), at.y + S(7)), Col(c::accent), "v" + ctx_.host.Version());
            PaintClipped(dl, Type::Small, ImRect(ImVec2(textX, at.y + S(28)), ImVec2(at.x + w, at.y + S(46))), Col(c::text::caption),
                "色彩调整作用于显示器。");
        }

        Separator();
        SectionTitle("本机信息");
        const platform::MachineFacts& m = ctx_.host.Machine();
        bool anyHdr = false;
        for (const DisplayInfo& d : ctx_.services.displays->Displays())
            anyHdr |= d.hdrActive;
        InfoRow("Windows", m.windows.empty() ? "未知" : m.windows);
        InfoRow("显卡", m.gpu);
        switch (ctx_.services.colour->Driver())
        {
        case DriverState::Available: InfoRow("驱动级自然饱和度", "正在使用 NVIDIA", c::green); break;
        case DriverState::DisplayNotOnNvidia: InfoRow("驱动级自然饱和度", "NVIDIA 显卡未连接显示器", c::orange); break;
        case DriverState::NoNvidiaCard: InfoRow("驱动级自然饱和度", m.nvidia ? "NVIDIA 驱动无响应" : "软件模式", c::orange); break;
        default: InfoRow("驱动级自然饱和度", "未知", c::orange); break;
        }
        InfoRow("显示器", std::to_string(m.monitors));
        InfoRow("HDR", anyHdr ? "已开启，Windows 会忽略伽马调整" : "关", anyHdr ? c::orange : c::text::text);
        InfoRow("管理员权限", m.elevated ? "是" : "否");

        Separator();
        SectionTitle("文件校验", "SHA-256");
        if (hash_.empty())
        {
            Caption("暂时无法获取，请重启后再试。");
            return;
        }
        Caption("当前汉化版可执行文件的 SHA-256 指纹。");
        InfoRow("文件指纹", GroupedHash(hash_), c::accent);
        Tip(hash_.c_str());
        const float half = Split(2);
        if (Button(hashCopied_ ? "已复制##hash" : "复制##hash", ImVec2(half, 34), ButtonKind::Normal, hashCopied_ ? Icon::Check : Icon::Copy))
            hashCopied_ = ctx_.host.CopyText(hash_);
        ImGui::SameLine();
        if (Button("VirusTotal##hash", ImVec2(half, 34), ButtonKind::Normal, Icon::ExternalLink))
            ctx_.host.OpenUrl("https://www.virustotal.com/gui/file/" + hash_);
    }
}
