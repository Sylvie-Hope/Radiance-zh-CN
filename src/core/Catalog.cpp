#include "core/Catalog.h"

#include <array>

namespace radiance::catalog
{
    namespace
    {
        constexpr std::array<SupportedGame, 6> kGames{ {
            { "rust", "Rust", "RustClient", "Rust" },
            { "cs2", "Counter-Strike 2", "cs2", "Counter-Strike 2" },
            { "apex", "Apex Legends", "r5apex", nullptr },
            { "fortnite", "Fortnite", "FortniteClient-Win64-Shipping", "Fortnite" },
            { "valorant", "VALORANT", "VALORANT-Win64-Shipping", nullptr },
            { "pubg", "PUBG: BATTLEGROUNDS", "TslGame", "PUBG" },
        } };

        struct LookRow
        {
            const char* game;
            const char* name;
            const char* art;
            ColourLook look;
        };

        // Starting values for the shipped scene looks. Radiance has no backend, so
        // they live here. Tune freely. Vibrance is the NVIDIA scale: 50 is the driver's
        // default, 100 its maximum.
        ColourLook L(int sat, int vib, int bright = 100, int gamma = 100, int contrast = 100, int temp = 0, int highlights = 0, int shadows = 0, int blacks = 0)
        {
            ColourLook l;
            l.saturation = sat;
            l.vibrance = vib;
            l.brightness = bright;
            l.gamma = gamma;
            l.contrast = contrast;
            l.temperature = temp;
            l.highlights = highlights;
            l.shadows = shadows;
            l.blacks = blacks;
            return l;
        }

        const std::vector<LookRow>& Rows()
        {
            static const std::vector<LookRow> rows{
                { "Rust", "均衡", "rust-balanced", L(130, 70, 100, 100, 105, 0, 0, 10) },
                { "Rust", "森林", "rust-forest", L(140, 80, 100, 95, 108, -5, -5, 15) },
                { "Rust", "沙漠", "rust-desert", L(125, 75, 100, 100, 110, -10, -10, 0) },
                { "Rust", "雪地", "rust-snow", L(120, 65, 95, 100, 112, 5, -20, 0) },
                { "Rust", "黑色全息", "rust-blackholo", L(150, 90, 100, 115, 104, 0, 0, 30, 10) },
                { "Rust", "鲜艳", "rust-vivid", L(170, 110, 100, 100, 108) },

                { "Counter-Strike 2", "均衡", "cs2-balanced", L(130, 75) },
                { "Counter-Strike 2", "沙尘", "cs2-dust", L(120, 70, 100, 100, 104, -8, -8, 0) },
                { "Counter-Strike 2", "混凝土", "cs2-concrete", L(140, 85, 100, 100, 110) },
                { "Counter-Strike 2", "阴影", "cs2-shadows", L(125, 70, 100, 112, 100, 0, 0, 25) },
                { "Counter-Strike 2", "鲜艳", "cs2-vivid", L(170, 115, 100, 100, 106) },

                { "Fortnite", "均衡", "fortnite-balanced", L(120, 70) },
                { "Fortnite", "日光", "fortnite-daylight", L(115, 65, 100, 100, 104, 0, -10, 0) },
                { "Fortnite", "城镇", "fortnite-town", L(135, 80, 100, 100, 106) },
                { "Fortnite", "夜间", "fortnite-night", L(125, 75, 100, 115, 100, 0, 0, 25) },
                { "Fortnite", "鲜艳", "fortnite-vivid", L(160, 105, 100, 100, 106) },

                { "PUBG", "均衡", "pubg-balanced", L(130, 75) },
                { "PUBG", "沙漠", "pubg-desert", L(125, 75, 100, 100, 106, -10, -10, 0) },
                { "PUBG", "丛林", "pubg-jungle", L(140, 82, 100, 100, 104, 0, 0, 15) },
                { "PUBG", "城市", "pubg-urban", L(135, 80, 100, 100, 108) },
                { "PUBG", "鲜艳", "pubg-vivid", L(170, 110, 100, 100, 108) },
            };
            return rows;
        }

        constexpr std::array<PvpResolution, 3> kPvp{ {
            { "原生", 1920, 1080, "16:9", "画面清晰，保留完整视野。", "没有拉伸或裁切。", false },
            { "拉伸 4:3", 1440, 1080, "4:3", "角色看起来更宽，渲染负担也更低。", "左右视野会缩小。", true },
            { "低分辨率 4:3", 1280, 960, "4:3", "更高的帧率。", "画面相对模糊。", true },
        } };

        constexpr std::array<VisionMode, 4> kVision{ {
            { ColourVision::Normal, "正常", "不进行色觉校正。" },
            { ColourVision::GreenWeak, "绿色觉辅助", "适用于难以区分绿色的情况。" },
            { ColourVision::RedWeak, "红色觉辅助", "适用于红色看起来较暗、与绿色难以区分的情况。" },
            { ColourVision::BlueWeak, "蓝色觉辅助", "适用于难以区分蓝色与绿色的情况。" },
        } };

        constexpr std::array<ScalingChoice, 4> kScaling{ {
            { ScalingMode::AspectRatio, "保持宽高比" },
            { ScalingMode::NoScaling, "不缩放" },
            { ScalingMode::FullScreen, "全屏拉伸" },
            { ScalingMode::Integer, "整数缩放" },
        } };
    }

    std::span<const SupportedGame> Games()
    {
        return kGames;
    }

    const SupportedGame* GameById(std::string_view id)
    {
        for (const SupportedGame& g : kGames)
        {
            if (id == g.id)
                return &g;
        }
        return nullptr;
    }

    std::vector<std::string> LookGames()
    {
        std::vector<std::string> games;
        for (const LookRow& row : Rows())
        {
            if (games.empty() || games.back() != row.game)
                games.emplace_back(row.game);
        }
        return games;
    }

    std::vector<LookPreset> LooksFor(std::string_view game)
    {
        std::vector<LookPreset> looks;
        for (const LookRow& row : Rows())
        {
            if (game == row.game)
                looks.push_back(LookPreset{ row.game, row.name, row.art, row.look });
        }
        return looks;
    }

    std::span<const PvpResolution> PvpResolutions()
    {
        return kPvp;
    }

    std::span<const VisionMode> VisionModes()
    {
        return kVision;
    }

    std::span<const Utility> Utilities()
    {
        static constexpr std::array<Utility, 1> kUtilities{ {
            { "winutil", "Windows Utility", "Chris Titus Tech",
                "安装应用、精简 Windows 并修复更新。",
                "批量安装常用程序，调整性能和隐私选项，移除预装应用并修复 Windows 更新。"
                "工具会打开独立窗口，选择操作后才会更改系统。",
                "irm https://christitus.com/win | iex", "https://github.com/ChrisTitusTech/winutil", true },
        } };
        return kUtilities;
    }

    std::span<const ScalingChoice> ScalingChoices()
    {
        return kScaling;
    }
}
