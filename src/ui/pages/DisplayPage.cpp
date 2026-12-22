#include "ui/pages/DisplayPage.h"

#include "core/Catalog.h"
#include "core/ShareCode.h"
#include "ui/Widgets.h"
#include "ui/pages/Shared.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>

namespace radiance::ui
{
    namespace
    {
        std::string ResourceForArt(const std::string& art)
        {
            std::string name = "LOOK_";
            for (const char ch : art)
                name += ch == '-' ? '_' : static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            return name;
        }

        std::string EyeText(int v)
        {
            return v == 0 ? "关" : std::to_string(v) + "%";
        }
    }

    DisplayPage::DisplayPage(PageContext& context) : Page(context)
    {
        games_ = catalog::LookGames();
        const auto found = std::find(games_.begin(), games_.end(), ctx_.settings.lookGame);
        gameIndex_ = found == games_.end() ? 0 : static_cast<int>(found - games_.begin());
        RebuildLooks();
    }

    void DisplayPage::OnShow()
    {
        RebuildLooks();
    }

    void DisplayPage::RebuildLooks()
    {
        looks_.clear();
        if (gameIndex_ >= 0 && gameIndex_ < static_cast<int>(games_.size()))
        {
            for (LookPreset& p : catalog::LooksFor(games_[gameIndex_]))
                looks_.push_back(LookEntry{ std::move(p), false, -1 });
        }
        for (size_t i = 0; i < ctx_.settings.customLooks.size(); ++i)
            looks_.push_back(LookEntry{ ctx_.settings.customLooks[i], true, static_cast<int>(i) });
    }

    void DisplayPage::Changed(bool byHand)
    {
        if (byHand)
            ctx_.settings.lookName.clear();
        ctx_.host.ColourChanged();
    }

    void DisplayPage::ApplyLook(const LookPreset& preset)
    {
        AppSettings& s = ctx_.settings;
        const ColourVision keepVision = s.look.vision;
        s.look = preset.look;
        s.look.vision = keepVision;
        s.lookName = preset.name;
        if (gameIndex_ >= 0 && gameIndex_ < static_cast<int>(games_.size()))
            s.lookGame = games_[gameIndex_];
        Changed(false);
    }

    void DisplayPage::ResetAll()
    {
        AppSettings& s = ctx_.settings;
        const ColourVision keepVision = s.look.vision;
        s.look = ColourLook{};
        s.look.vibrance = ctx_.services.colour->DriverDefault();
        s.look.vision = keepVision;
        s.eyeCare = EyeCare{};
        Changed(true);
    }

    void DisplayPage::SaveCustomLook(const std::string& name)
    {
        LookPreset p;
        p.name = name;
        p.look = ctx_.settings.look;
        auto& customs = ctx_.settings.customLooks;
        const auto same = std::find_if(customs.begin(), customs.end(), [&](const LookPreset& l) { return l.name == name; });
        if (same != customs.end())
            *same = p;
        else
            customs.push_back(p);
        ctx_.settings.lookName = name;
        ctx_.host.SettingsChanged();
        RebuildLooks();
    }

    void DisplayPage::Draw(ImVec2 area)
    {
        // Dialogs open from the right panel, so they are drawn in its ID scope too.
        TwoPanels(area, 0.53f, [&] { DrawColour(); }, [&] { DrawLooks(); DrawDialogs(); });
    }

    // ------------------------------------------------------------------ left: the sliders

    void DisplayPage::DrawColour()
    {
        AppSettings& s = ctx_.settings;
        IColourEngine& engine = *ctx_.services.colour;

        // A game's profile is on screen: these sliders are its look until it closes.
        if (const GameProfile* active = s.activeProfile.empty() ? nullptr : s.ProfileFor(s.activeProfile))
        {
            Note((active->displayName + " 正在运行").c_str(),
                "正在编辑游戏配置，修改会自动保存；游戏退出后恢复个人色彩。", "游戏配置");
        }

        if (SaturationAndVibrance(ctx_))
            Changed(true);

        const float half = Split(2);
        const bool comparing = engine.Comparing();
        if (Button(comparing ? "返回我的效果##compare" : "对比##compare", ImVec2(half, 34), comparing ? ButtonKind::Accent : ButtonKind::Normal, Icon::Compare))
            engine.SetCompare(!comparing);
        Tip("与默认色彩对比，查看当前效果。");
        ImGui::SameLine();
        if (Button("重置##colours", ImVec2(half, 34), ButtonKind::Normal, Icon::Reset))
            ResetAll();
        Tip("恢复默认色彩和护眼参数，保留色觉设置。");

        Separator();
        SectionTitle("精细调节");
        Caption("对比度、高光和阴影也会影响画面的明暗。");
        bool changed = false;
        changed |= Slider("##brightness", &s.look.brightness, { "亮度", 50, 170, 100, Percent, "调整整体亮度。亮度过高会丢失亮部细节。" });
        changed |= Slider("##gamma", &s.look.gamma, { "伽马", 50, 150, 100, Gamma, "仅调节中间调，保留黑点和白点。" });
        changed |= Slider("##contrast", &s.look.contrast, { "对比度", 50, 150, 100, Percent, "调整画面最亮处与最暗处的差距。" });
        changed |= Slider("##temperature", &s.look.temperature, { "色温", -100, 100, 0, Signed, "暖色偏橙，冷色偏蓝。" });
        changed |= Slider("##highlights", &s.look.highlights, { "高光", -100, 100, 0, Signed, "调低可找回天空等明亮区域的细节。" });
        changed |= Slider("##shadows", &s.look.shadows, { "阴影", -100, 100, 0, Signed, "提亮暗部，让角落更清晰。" });
        changed |= Slider("##blacks", &s.look.blacks, { "黑场", -100, 100, 0, Signed, "降低黑场可加深黑色，提高则呈现褪色效果。" });
        changed |= Slider("##whites", &s.look.whites, { "白场", -100, 100, 0, Signed, "提高白场可让高光更明亮。" });
        changed |= Slider("##shadowTint", &s.look.shadowTint, { "阴影色调", -100, 100, 0, Signed, "仅调节暗部色温，向左偏冷，向右偏暖。" });
        changed |= Slider("##highlightTint", &s.look.highlightTint, { "高光色调", -100, 100, 0, Signed, "仅调节亮部色温，向左偏冷，向右偏暖。" });

        Separator();
        SectionTitle("色彩平衡");
        changed |= Slider("##hue", &s.look.hue, { "色相", -180, 180, 0, Degrees, "沿色环调整所有颜色，建议小幅调整。" });
        changed |= Slider("##red", &s.look.redGain, { "红", 50, 150, 100, Percent });
        changed |= Slider("##green", &s.look.greenGain, { "绿", 50, 150, 100, Percent });
        changed |= Slider("##blue", &s.look.blueGain, { "蓝", 50, 150, 100, Percent });
        if (changed)
            Changed(true);

        Separator();
        SectionTitle("护眼");
        Caption("在当前色彩效果上叠加暖色和调暗效果。");
        bool eye = false;
        eye |= Slider("##eyeWarmth", &s.eyeCare.warmth, { "暖色强度", 0, 100, std::nullopt, EyeText });
        eye |= Slider("##eyeDim", &s.eyeCare.dim, { "屏幕调暗", 0, 80, std::nullopt, EyeText });
        if (eye)
            ctx_.host.ColourChanged();
    }

    // ------------------------------------------------------------------ right: looks and the rest

    void DisplayPage::DrawLooks()
    {
        AppSettings& s = ctx_.settings;
        SectionTitle("场景预设", std::to_string(looks_.size()) + (looks_.size() == 1 ? " 个预设" : " 个预设"));
        if (Combo("##lookGame", &gameIndex_, games_))
        {
            s.lookGame = games_[gameIndex_];
            ctx_.host.SettingsChanged();
            RebuildLooks();
        }

        int removeCustom = -1;
        for (size_t i = 0; i < looks_.size(); ++i)
        {
            const LookEntry& entry = looks_[i];
            CardSpec card;
            card.title = entry.preset.name;
            card.tag = entry.custom ? "自存" : Percent(entry.preset.look.saturation);
            card.info = "自然饱和度 " + Percent(entry.preset.look.vibrance) + " · 伽马 " + Gamma(entry.preset.look.gamma);
            card.selected = s.lookName == entry.preset.name && (entry.custom || s.lookGame == entry.preset.game);
            card.removable = entry.custom;
            card.height = 74;
            if (!entry.preset.art.empty())
            {
                const platform::Texture& t = ctx_.textures.FromResource(ResourceForArt(entry.preset.art));
                card.image = t ? t.Id() : nullptr;
            }
            else
            {
                card.icon = Icon::Display;
            }
            char id[32];
            std::snprintf(id, sizeof(id), "##look%zu", i);
            const CardResult r = Card(id, card);
            if (r == CardResult::Clicked)
                ApplyLook(entry.preset);
            else if (r == CardResult::Removed)
                removeCustom = entry.customIndex;
        }
        if (removeCustom >= 0 && removeCustom < static_cast<int>(s.customLooks.size()))
        {
            s.customLooks.erase(s.customLooks.begin() + removeCustom);
            ctx_.host.SettingsChanged();
            RebuildLooks();
        }

        const float half = Split(2);
        if (Button("保存效果##save", ImVec2(half, 34), ButtonKind::Accent, Icon::Save))
        {
            std::snprintf(nameBuffer_, sizeof(nameBuffer_), "我的效果 %zu", s.customLooks.size() + 1);
            OpenDialog("保存效果");
        }
        Tip("将当前所有滑块的设置保存为预设。");
        ImGui::SameLine();
        if (Button("清空自存预设##deleteAll", ImVec2(half, 34), ButtonKind::Danger, Icon::Trash, !s.customLooks.empty()))
            OpenDialog("删除所有自存预设");

        Separator();
        SectionTitle("色觉辅助");
        Caption("调整难以分辨的颜色，使其更易区分。");
        const auto modes = catalog::VisionModes();
        std::vector<std::string> labels;
        int current = 0;
        for (size_t i = 0; i < modes.size(); ++i)
        {
            labels.emplace_back(modes[i].label);
            if (modes[i].mode == s.look.vision)
                current = static_cast<int>(i);
        }
        if (ChoiceGrid("##vision", &current, labels, 2, 34))
        {
            s.look.vision = modes[static_cast<size_t>(current)].mode;
            ctx_.host.ColourChanged();
        }

        Separator();
        SectionTitle("分享");
        Caption("粘贴分享码以应用他人的效果，也可复制自己的分享码。");
        bool submitted = false;
        TextField("##shareCode", codeBuffer_, sizeof(codeBuffer_), "RD-XXXXXXXXXXXXXXXXXXXXXXXXXXXX", Icon::Paste, ImGuiInputTextFlags_CharsUppercase, &submitted, Type::Mono);
        const float third = Split(3);
        if (Button("复制分享码##share", ImVec2(third, 34), ButtonKind::Normal, Icon::Copy))
        {
            const std::string code = sharecode::Encode(s.look);
            shareStatusGood_ = ctx_.host.CopyText(code);
            shareStatus_ = shareStatusGood_ ? "已复制 " + code : "无法访问剪贴板，请稍后重试。";
        }
        Tip("将当前色彩效果复制为分享码。");
        ImGui::SameLine();
        const bool apply = Button("应用##share", ImVec2(third, 34), ButtonKind::Accent);
        Tip("应用输入的分享码。无效代码不会更改设置。");
        ImGui::SameLine();
        const bool keep = Button("收藏##share", ImVec2(third, 34));
        Tip("将输入的分享码保存到预设。");
        if (apply || submitted || keep)
        {
            if (const auto look = sharecode::Decode(codeBuffer_))
            {
                if (keep)
                {
                    LookPreset p;
                    p.name = "分享效果 " + std::to_string(s.customLooks.size() + 1);
                    p.look = *look;
                    s.customLooks.push_back(p);
                    ctx_.host.SettingsChanged();
                    RebuildLooks();
                    shareStatus_ = "已保存为「" + p.name + "」。";
                }
                else
                {
                    s.look = *look;
                    s.lookName.clear();
                    ctx_.host.ColourChanged();
                    shareStatus_ = "已应用色彩效果。";
                }
                shareStatusGood_ = true;
            }
            else
            {
                shareStatus_ = "分享码无效，已保留当前设置。";
                shareStatusGood_ = false;
            }
        }
        if (!shareStatus_.empty())
            Caption(shareStatus_, shareStatusGood_ ? c::text::caption : c::orange);

        Separator();
        SectionTitle("快捷键");
        bool keys = false;
        Caption("快速调色面板", c::text::text_active);
        keys |= HotkeyField("##quickPopup", &s.quickPopup);
        Caption("打开主窗口", c::text::text_active);
        keys |= HotkeyField("##openMain", &s.openMain);
        Caption("截取调色后画面", c::text::text_active);
        keys |= HotkeyField("##screenshot", &s.screenshot);
        if (keys)
            hotkeyProblem_ = ctx_.host.HotkeysChanged() ? "" : "快捷键注册失败，可能已被其他程序占用。";
        if (!hotkeyProblem_.empty())
            Caption(hotkeyProblem_, c::orange);
    }

    void DisplayPage::DrawDialogs()
    {
        if (BeginDialog("保存效果", 380))
        {
            SectionTitle("保存效果");
            Caption("将当前所有滑块设置保存到此名称下。");
            if (ImGui::IsWindowAppearing())
                ImGui::SetKeyboardFocusHere();
            bool submitted = false;
            TextField("##lookName", nameBuffer_, sizeof(nameBuffer_), "名称", Icon::Edit, 0, &submitted);
            const float half = Split(2);
            const bool cancel = Button("取消##lookName", ImVec2(half, 34)) || ImGui::IsKeyPressed(ImGuiKey_Escape);
            ImGui::SameLine();
            const bool save = Button("保存##lookName", ImVec2(half, 34), ButtonKind::Accent, Icon::Save, nameBuffer_[0] != 0);
            if ((save || submitted) && nameBuffer_[0])
            {
                SaveCustomLook(nameBuffer_);
                CloseDialog();
            }
            else if (cancel)
            {
                CloseDialog();
            }
            EndDialog();
        }

        if (BeginDialog("删除所有自存预设", 380))
        {
            SectionTitle("删除所有自存预设？");
            Caption("所有自存预设都将删除，内置场景预设会保留。");
            const float half = Split(2);
            const bool cancel = Button("取消##looks", ImVec2(half, 34)) || ImGui::IsKeyPressed(ImGuiKey_Escape);
            ImGui::SameLine();
            if (Button("全部删除##looks", ImVec2(half, 34), ButtonKind::Danger, Icon::Trash))
            {
                ctx_.settings.customLooks.clear();
                ctx_.host.SettingsChanged();
                RebuildLooks();
                CloseDialog();
            }
            else if (cancel)
            {
                CloseDialog();
            }
            EndDialog();
        }
    }
}
