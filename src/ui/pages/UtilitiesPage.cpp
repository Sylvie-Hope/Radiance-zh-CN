#include "ui/pages/UtilitiesPage.h"

#include "core/Catalog.h"
#include "ui/Widgets.h"
#include "ui/pages/Shared.h"

#include <algorithm>
#include <cstdio>

namespace radiance::ui
{
    void UtilitiesPage::Draw(ImVec2 area)
    {
        TwoPanels(area, 0.46f, [&] { DrawList(); }, [&] { DrawDetail(); });
    }

    void UtilitiesPage::DrawList()
    {
        const auto tools = catalog::Utilities();
        SectionTitle("工具", std::to_string(tools.size()) + (tools.size() == 1 ? " 项工具" : " 项工具"));
        for (size_t i = 0; i < tools.size(); ++i)
        {
            CardSpec card;
            card.title = tools[i].name;
            card.tag = tools[i].author;
            card.info = tools[i].summary;
            card.icon = Icon::Terminal;
            card.selected = i == selected_;
            card.height = 74;
            char id[48];
            std::snprintf(id, sizeof(id), "##utility_%s", tools[i].id);
            if (Card(id, card) == CardResult::Clicked && i != selected_)
            {
                selected_ = i;
                status_.clear();
            }
        }
        Caption("以下工具通过 PowerShell 运行作者网站上的脚本。运行前可查看源码。");
    }

    void UtilitiesPage::DrawDetail()
    {
        const auto tools = catalog::Utilities();
        if (tools.empty())
            return;
        const Utility& tool = tools[std::min(selected_, tools.size() - 1)];
        SectionTitle(tool.name, tool.author);
        Caption(tool.description);
        InfoRow("运行权限", tool.elevated ? "管理员（Windows 将请求确认）" : "当前用户");

        // The exact command, so nothing runs that you haven't seen.
        SectionTitle("命令");
        {
            const float w = ImGui::GetContentRegionAvail().x;
            const float pad = S(12);
            const float h = TextHeight(Type::Mono) + pad * 2;
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(w, h));
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(at, at + ImVec2(w, h), Col(c::element::filling), S(c::control::choiceRounding));
            dl->AddRect(at, at + ImVec2(w, h), Col(c::element::stroke), S(c::control::choiceRounding));
            PaintClipped(dl, Type::Mono, ImRect(at + ImVec2(pad, 0), at + ImVec2(w - pad, h)), Col(c::text::text_active), tool.command);
        }

        const float half = Split(2);
        if (Button("运行##utility", ImVec2(half, 36), ButtonKind::Accent, Icon::Terminal))
        {
            statusGood_ = platform::RunPowerShell(tool.command, tool.elevated);
            status_ = statusGood_ ? std::string("已在 PowerShell 中启动。") + tool.name + " 就绪后会打开独立窗口。"
                                  : "启动失败，可能已取消管理员授权或缺少 PowerShell。";
        }
        ImGui::SameLine();
        if (Button("查看源码##utility", ImVec2(half, 36), ButtonKind::Normal, Icon::ExternalLink))
            ctx_.host.OpenUrl(tool.source);
        Tip(tool.source);
        if (!status_.empty())
            Note(statusGood_ ? "已启动" : "未启动", status_);
    }
}
