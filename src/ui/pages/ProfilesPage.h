// "游戏配置": a look for each game, applied when it opens and put back when it closes.
#pragma once

#include "ui/Page.h"

#include <string>

namespace radiance::ui
{
    class ProfilesPage final : public Page
    {
    public:
        explicit ProfilesPage(PageContext& context);

        const char* Label() const override { return "游戏配置"; }
        const char* Subtitle() const override { return "为每款游戏保存色彩效果，启动时应用，退出后恢复。"; }
        Icon NavIcon() const override { return Icon::Profiles; }
        void Draw(ImVec2 area) override;

    private:
        void DrawGames();
        void DrawProfile();
        void DrawDialogs();
        void SaveCurrentLookFor(const std::string& gameId);

        std::string renaming_;
        char renameBuffer_[64] = {};
    };
}
