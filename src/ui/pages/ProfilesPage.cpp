#include "ui/pages/ProfilesPage.h"

#include "core/Catalog.h"
#include "ui/Widgets.h"
#include "ui/pages/Shared.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>

namespace radiance::ui
{
    namespace
    {
        int64_t NowSeconds()
        {
            return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        }

        std::string WhenText(int64_t seconds)
        {
            if (seconds <= 0)
                return {};
            const std::time_t t = static_cast<std::time_t>(seconds);
            std::tm local{};
            localtime_s(&local, &t);
            char buf[64];
            std::strftime(buf, sizeof(buf), "%d %b %Y, %H:%M", &local);
            return buf;
        }
    }

    ProfilesPage::ProfilesPage(PageContext& context) : Page(context) {}

    void ProfilesPage::SaveCurrentLookFor(const std::string& gameId)
    {
        const SupportedGame* game = catalog::GameById(gameId);
        if (!game)
            return;
        GameProfile p;
        p.gameId = game->id;
        p.displayName = game->displayName;
        if (const GameProfile* existing = ctx_.settings.ProfileFor(gameId))
            p.displayName = existing->displayName;
        p.look = ctx_.settings.look;
        p.lastUpdated = NowSeconds();
        ctx_.settings.SetProfile(std::move(p));
        ctx_.host.SettingsChanged();
    }

    void ProfilesPage::Draw(ImVec2 area)
    {
        TwoPanels(area, 0.46f, [&] { DrawGames(); }, [&] { DrawProfile(); DrawDialogs(); });
    }

    // ------------------------------------------------------------------ left: the games

    void ProfilesPage::DrawGames()
    {
        AppSettings& s = ctx_.settings;
        const SupportedGame* running = ctx_.services.games->Running();
        SectionTitle("游戏", std::to_string(s.profiles.size()) + " 个已保存");

        // A game Radiance knows has just been opened: offer its look.
        if (const SupportedGame* offer = catalog::GameById(s.pendingGameOfferId); offer && offer->lookGame)
        {
            Note("检测到游戏", std::string(offer->displayName) + " 正在运行。是否使用 " + offer->lookGame + " 预设，并在下次启动时自动应用？");
            const float half = Split(2);
            if (Button("创建配置##offer", ImVec2(half, 34), ButtonKind::Accent))
            {
                // The game's profile starts on its first scene look; the user's own look is
                // left alone (it comes back whenever the game closes).
                const auto looks = catalog::LooksFor(offer->lookGame);
                if (!looks.empty())
                {
                    GameProfile p;
                    p.gameId = offer->id;
                    p.displayName = offer->displayName;
                    p.look = looks.front().look;
                    p.lastUpdated = NowSeconds();
                    s.SetProfile(std::move(p));
                    s.selectedGameId = offer->id;
                }
                s.pendingGameOfferId.clear();
                ctx_.host.SettingsChanged();  // switches to it now if the game is running
            }
            ImGui::SameLine();
            if (Button("暂不设置##offer", ImVec2(half, 34)))
            {
                s.declinedGameOffers.push_back(s.pendingGameOfferId);
                s.pendingGameOfferId.clear();
                ctx_.host.SettingsChanged();
            }
        }

        for (const SupportedGame& game : catalog::Games())
        {
            const GameProfile* profile = s.ProfileFor(game.id);
            const bool isRunning = running && running->id == std::string(game.id);
            CardSpec card;
            card.title = profile ? profile->displayName : game.displayName;
            card.tag = isRunning ? (s.activeProfile == game.id ? "配置已启用" : "运行中") : "";
            card.info = profile ? DescribeLook(profile->look) : "尚无配置";
            card.selected = s.selectedGameId == game.id;
            card.icon = Icon::Game;
            card.height = 70;
            char id[48];
            std::snprintf(id, sizeof(id), "##game_%s", game.id);
            if (Card(id, card) == CardResult::Clicked && s.selectedGameId != game.id)
            {
                s.selectedGameId = game.id;
                ctx_.host.SettingsChanged();
            }
        }

        Separator();
        if (Toggle("自动切换##auto", &s.autoApplyProfiles, "启动游戏时应用其色彩配置，退出后恢复个人色彩。"))
            ctx_.host.SettingsChanged();
    }

    // ------------------------------------------------------------------ right: the chosen game's profile

    void ProfilesPage::DrawProfile()
    {
        AppSettings& s = ctx_.settings;
        // Never open on an empty panel: start with the first game in the list.
        if (!catalog::GameById(s.selectedGameId) && !catalog::Games().empty())
            s.selectedGameId = catalog::Games().front().id;
        const SupportedGame* game = catalog::GameById(s.selectedGameId);
        if (!game)
        {
            SectionTitle("游戏配置");
            Caption("先在左侧选择游戏，再到「画面」调色。返回此处保存后，启动游戏即可自动应用。");
            return;
        }
        const GameProfile* profile = s.ProfileFor(game->id);
        SectionTitle(profile ? profile->displayName.c_str() : game->displayName, profile ? "保存于 " + WhenText(profile->lastUpdated) : std::string("尚无配置"));

        if (profile)
        {
            const ColourLook& l = profile->look;
            InfoRow("饱和度", Percent(l.saturation));
            InfoRow("自然饱和度", Percent(l.vibrance));
            InfoRow("亮度", Percent(l.brightness));
            InfoRow("伽马", Gamma(l.gamma));
            InfoRow("对比度", Percent(l.contrast));
            InfoRow("色温", Signed(l.temperature));
            const bool tone = l.highlights || l.shadows || l.blacks || l.whites || l.shadowTint || l.highlightTint;
            InfoRow("明暗", tone ? "已调整" : "默认");
            const bool balance = l.hue || l.redGain != 100 || l.greenGain != 100 || l.blueGain != 100;
            InfoRow("色彩平衡", balance ? "已调整" : "默认");
        }
        else
        {
            Caption(std::string("尚无配置。在「画面」调色后返回保存，即可自动应用于 ") + game->displayName + "。");
        }

        Separator();
        if (Button(profile ? "更新为当前效果##save" : "使用当前效果##save", ImVec2(0, 36), ButtonKind::Accent, Icon::Save))
            SaveCurrentLookFor(game->id);
        if (profile)
        {
            const float third = Split(3);
            if (Button("立即应用##profile", ImVec2(third, 34), ButtonKind::Normal, Icon::Display))
            {
                s.look = profile->look;
                s.lookName.clear();
                ctx_.host.ColourChanged();
            }
            Tip("立即预览此游戏的色彩配置。");
            ImGui::SameLine();
            if (Button("重命名##profile", ImVec2(third, 34), ButtonKind::Normal, Icon::Edit))
            {
                renaming_ = profile->gameId;
                std::snprintf(renameBuffer_, sizeof(renameBuffer_), "%s", profile->displayName.c_str());
                OpenDialog("重命名配置");
            }
            ImGui::SameLine();
            if (Button("移除##profile", ImVec2(third, 34), ButtonKind::Danger, Icon::Trash))
            {
                s.RemoveProfile(game->id);
                ctx_.host.SettingsChanged();
            }
        }

        Separator();
        SectionTitle("启动分辨率");
        Caption("游戏运行时切换到指定分辨率。可在「分辨率」页设置。");
        std::vector<std::string> options{ "保持不变" };
        const MonitorRule* rule = s.RuleFor(game->id);
        int selected = 0;
        if (rule)
        {
            options.push_back(std::to_string(rule->width) + " \xC3\x97 " + std::to_string(rule->height));
            selected = 1;
        }
        if (Combo("##launchResolution", &selected, options) && selected == 0)
        {
            s.SetRule(game->id, 0, 0);
            ctx_.host.SettingsChanged();
        }
        if (Button("前往分辨率设置##goto", ImVec2(0, 34), ButtonKind::Normal, Icon::Resolution))
            ctx_.host.ShowPage(PageId::Resolution);
    }

    void ProfilesPage::DrawDialogs()
    {
        if (BeginDialog("重命名配置", 380))
        {
            SectionTitle("重命名配置");
            Caption("此名称将显示在已保存的配置中。");
            if (ImGui::IsWindowAppearing())
                ImGui::SetKeyboardFocusHere();
            bool submitted = false;
            TextField("##renameProfile", renameBuffer_, sizeof(renameBuffer_), "名称", Icon::Edit, 0, &submitted);
            const float half = Split(2);
            const bool cancel = Button("取消##rename", ImVec2(half, 34)) || ImGui::IsKeyPressed(ImGuiKey_Escape);
            ImGui::SameLine();
            const bool save = Button("保存##rename", ImVec2(half, 34), ButtonKind::Accent, Icon::Save, renameBuffer_[0] != 0);
            if ((save || submitted) && renameBuffer_[0])
            {
                for (GameProfile& p : ctx_.settings.profiles)
                {
                    if (p.gameId == renaming_)
                        p.displayName = renameBuffer_;
                }
                ctx_.host.SettingsChanged();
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
