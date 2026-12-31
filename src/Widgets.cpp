#include "Widgets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <imgui.h>
#include <glm/common.hpp>
#include <imgui_internal.h>
#include <imgui_stdlib.h>
#include <IconsLucide.h>
#include <Colors.h>
#include "SceneEdit.h"
#include <numeric>

namespace Widgets
{
    void ContourEdit(ContourView& v, std::vector<glm::i32vec2>& points,
                     const std::function<void()>& before_change)
    {
        ImGui::SeparatorText(ICON_LC_VECTOR_SQUARE " Contour");
        ImGuiIO& io = ImGui::GetIO();
        if (v.previous != points)
        {
            v.end_gesture();
            v.zoom = 0; // external edit, gizmo or restored snapshot
        }

        auto extent = edit::contour_size(points);
        if (v.original.empty()) v.target = extent;
        const float inner = ImGui::GetStyle().ItemInnerSpacing.x;
        const float panel_width = ImGui::GetContentRegionAvail().x;
        const float controls = panel_width - ImGui::CalcTextSize("Size").x - inner;
        const bool stacked = controls < 5.f*ImGui::GetFontSize();
        if (stacked) ImGui::TextUnformatted("Size");
        ImGui::SetNextItemWidth(stacked ? -1.f : controls);
        ImGui::BeginDisabled(points.size() < 2);
        if (ImGui::DragInt2(stacked ? "##Size" : "Size", &v.target.x, .15f, 1, 10000000, "%d", ImGuiSliderFlags_AlwaysClamp))
        {
            if (v.original.empty()) v.original = points;
            auto next = v.original;
            edit::rescale(next, edit::contour_size(v.original), v.target);
            if (next != points)
            {
                before_change();
                points = std::move(next);
                v.zoom = 0;
            }
        }
        if (!ImGui::IsItemActive()) v.original.clear();
        ImGui::EndDisabled();
        const float right_edge = ImGui::GetCursorScreenPos().x + panel_width;
        if (ImGui::Button("Fit")) v.zoom = 0;
        ImGui::SameLine();
        if (ImGui::Button("Clear") && !points.empty())
        {
            before_change();
            points.clear();
            v.end_gesture();
            v.zoom = 0;
        }
        const auto count = std::to_string(points.size()) + " pts";
        auto fits = [right_edge](const char* label) {
            return ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + ImGui::CalcTextSize(label).x
                   <= right_edge;
        };
        if (fits(count.c_str())) ImGui::SameLine();
        ImGui::TextDisabled("%s", count.c_str());
        if (fits("(?)"))
        {
            ImGui::SameLine();
            ImGui::TextDisabled("(?)");
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("LMB: draw / drag    RMB: remove\nCtrl+LMB: insert on edge\nWheel: zoom    MMB: pan");
        }

        const float width = std::max(1.f, ImGui::GetContentRegionAvail().x);
        float available = ImGui::GetContentRegionAvail().y - 2*ImGui::GetFrameHeightWithSpacing() - 10;
        ImVec2 size(width, std::clamp(std::min(width,available), 155.f, 410.f));
        ImVec2 start = ImGui::GetCursorScreenPos();
        ImVec2 end(start.x+size.x, start.y+size.y);
        glm::vec2 middle(start.x+size.x*.5f, start.y+size.y*.5f);
        ImGui::InvisibleButton("##canvas", size, ImGuiButtonFlags_MouseButtonLeft |
            ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
        bool hovered = ImGui::IsItemHovered();
        bool active = ImGui::IsItemActive();

        auto bounds = [&]() {
            glm::ivec2 lo(0), hi(8);
            if (!points.empty()) lo = hi = points.front();
            for (auto pt : points) { lo=glm::min(lo,pt); hi=glm::max(hi,pt); }
            return std::pair<glm::vec2,glm::vec2>(lo,hi);
        };
        if (v.zoom <= 0)
        {
            auto [lo,hi] = bounds();
            v.center = (lo+hi)*.5f;
            glm::vec2 span = glm::max(hi-lo,glm::vec2(2));
            v.zoom = std::min({std::max(1.f,width-30.f)/span.x, (size.y-30)/span.y, 72.f});
        }
        auto screen = [&](glm::vec2 pt) {
            glm::vec2 pos = middle + (pt-v.center)*v.zoom;
            return ImVec2(pos.x,pos.y);
        };
        glm::vec2 mouse(io.MousePos.x,io.MousePos.y);
        if (hovered)
        {
            ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
            if (io.MouseWheel != 0)
            {
                auto focus = v.center+(mouse-middle)/v.zoom;
                v.zoom = std::clamp(v.zoom*std::pow(1.2f,io.MouseWheel), .0000001f, 240.f);
                v.center = focus-(mouse-middle)/v.zoom;
            }
        }
        if (active && ImGui::IsMouseDragging(ImGuiMouseButton_Middle))
            v.center -= glm::vec2(io.MouseDelta.x,io.MouseDelta.y)/v.zoom;
        v.center = glm::clamp(v.center,glm::vec2(-1e7f),glm::vec2(1e7f));
        glm::vec2 gridMouse = v.center + (mouse-middle)/v.zoom;
        glm::ivec2 snap(glm::round(glm::clamp(gridMouse,glm::vec2(-1e7f),glm::vec2(1e7f))));
        int nearest = -1, edge = -1;
        float best = 10;
        if (hovered && v.dragged < 0)
        {
            for (int i=0; i<int(points.size()); ++i)
            {
                float distance = glm::distance(gridMouse,glm::vec2(points[i]))*v.zoom;
                if (distance < best) { best=distance; nearest=i; }
            }
            if (io.KeyCtrl && nearest < 0 && points.size() > 1)
            {
                // Pick the closest lattice point strictly inside a segment.
                for (int i=0; i<int(points.size()); ++i)
                {
                    auto a=points[i], d=points[(i+1)%points.size()]-a;
                    int steps=std::gcd(d.x,d.y);
                    if (steps < 2) continue;
                    glm::vec2 unit(d/steps);
                    float t = glm::dot(gridMouse-glm::vec2(a),unit)/glm::dot(unit,unit);
                    glm::ivec2 candidate = a+(d/steps)*int(std::clamp(std::round(t),1.f,float(steps-1)));
                    glm::vec2 projected=glm::vec2(a)+std::clamp(t,0.f,float(steps))*unit;
                    float distance=glm::distance(gridMouse,projected)*v.zoom;
                    if (distance < best) { best=distance; edge=i; snap=candidate; }
                }
            }
        }
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            v.dragged=nearest;
            if (nearest<0 && (edge>=0 || !io.KeyCtrl) && points.size()<kMaxContourPoints)
            {
                before_change();
                v.dragged = edge>=0 ? edge+1 : int(points.size());
                points.insert(points.begin()+v.dragged,snap);
            }
        }
        if (hovered && nearest>=0 && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        {
            before_change();
            points.erase(points.begin()+nearest);
            v.dragged=nearest=-1;
        }
        if (!active || !io.MouseDown[0]) v.dragged=-1;
        if (v.dragged>=0 && v.dragged<int(points.size()) && ImGui::IsMouseDragging(0) && points[v.dragged]!=snap)
        {
            before_change();
            points[v.dragged]=snap;
        }

        auto* draw=ImGui::GetWindowDrawList();
        draw->AddRectFilled(start,end,ImGui::GetColorU32(ImGuiCol_WindowBg),4);
        draw->PushClipRect(start,end,true);
        float step=1.f;
        while (step*v.zoom < 10.f) step*=2.f;
        for (int axis=0; axis<2; ++axis)
        {
            float length = axis==0 ? size.x : size.y;
            float anchor = middle[axis]-v.center[axis]*v.zoom;
            float gap = step*v.zoom;
            float origin = axis==0 ? start.x : start.y;
            int first=int(std::floor((origin-anchor)/gap));
            for (int i=first; i<=first+int(length/gap)+2; ++i)
            {
                float p = anchor+i*gap;
                auto color = i==0 ? IM_COL32(105,154,230,135) :
                    IM_COL32(140,153,176,(i%4==0 ? 74 : 32));
                if (axis==0) draw->AddLine({p,start.y},{p,end.y},color);
                else draw->AddLine({start.x,p},{end.x,p},color);
            }
        }
        bool collapsed=false;
        for (int i=0; i<int(points.size()) && points.size()>1; ++i)
        {
            int j=(i+1)%points.size();
            collapsed |= points[i]==points[j];
            draw->AddLine(screen(points[i]),screen(points[j]),i==edge ? IM_COL32(255,183,94,255) :
                          ImGui::GetColorU32(j==0 ? Colors::PlotLineClosing : Colors::PlotLine),2);
        }
        if (!points.empty())
        {
            auto [lo,hi] = bounds();
            ImVec2 c=screen((lo+hi)*.5f);
            draw->AddLine({c.x-4,c.y},{c.x+4,c.y},IM_COL32_WHITE);
            draw->AddLine({c.x,c.y-4},{c.x,c.y+4},IM_COL32_WHITE);
        }
        for (int i=0; i<int(points.size()); ++i)
        {
            ImVec2 p=screen(points[i]);
            draw->AddCircleFilled(p,5,ImGui::GetColorU32(i==v.dragged ? Colors::PlotPointActive :
                i==nearest ? Colors::PlotPointHovered : Colors::PlotPoint));
            draw->AddCircle(p,5,IM_COL32(0,0,0,130));
        }
        if (hovered && nearest<0 && v.dragged<0 && (!io.KeyCtrl || edge>=0))
            draw->AddCircle(screen(snap),4,IM_COL32_WHITE,0,1.5f);
        draw->PopClipRect();
        draw->AddRect(start,end,ImGui::GetColorU32(ImGuiCol_Border),4);
        if (hovered && !io.MouseDown[2])
        {
            glm::ivec2 pos = nearest>=0 && v.dragged<0 ? points[nearest] : snap;
            ImGui::SetTooltip("%d, %d  |  grid %.0f",pos.x,pos.y,step);
        }
        if (collapsed) ImGui::TextColored(Colors::TextDanger,"Overlapping points");
        else if (points.size()<3) ImGui::TextDisabled("Add at least 3 points");
        else if (points.size()>=kMaxContourPoints) ImGui::TextDisabled("Point limit reached");
        else
        {
            bool flat = true;
            glm::dvec2 first(points[0]), dir=glm::dvec2(points[1])-first;
            for (auto pt : points)
            {
                glm::dvec2 delta=glm::dvec2(pt)-first;
                if (dir.x*delta.y != dir.y*delta.x) { flat=false; break; }
            }
            if (flat) ImGui::TextColored(Colors::TextDanger,"Points form a line");
        }
        v.previous=points;
    }

    SceneTreeNodeOutput SceneTreeNode(const char* str_id, SceneTreeNodeFlags flags,
                                      int child_count, const char* icon, std::string& name)
    {
        SceneTreeNodeOutput out;
        auto* window = ImGui::GetCurrentWindow();
        if (window->SkipItems) return out;

        const auto& style = ImGui::GetStyle();
        const ImVec2 pos = ImGui::GetCursorScreenPos();
        const float width = std::max(1.f, ImGui::GetContentRegionAvail().x);
        const float height = ImGui::GetFrameHeight();
        const float pad = std::round(ImGui::GetFontSize() * .35f);
        const float gap = style.ItemInnerSpacing.x;
        const float y = pos.y + style.FramePadding.y;
        const ImRect row(pos, {pos.x + width, pos.y + height});
        const char* eye = flags.visible ? ICON_LC_EYE : ICON_LC_EYE_OFF;
        const float eye_end = pos.x + pad*2 + ImGui::CalcTextSize(eye).x;
        const float name_x = eye_end + ImGui::CalcTextSize(icon).x + gap;
        const auto count = flags.is_group && !flags.is_renaming ? std::to_string(child_count) : std::string{};
        const float count_x = row.Max.x - pad - ImGui::CalcTextSize(count.c_str()).x;
        const bool show_count = !count.empty() && count_x > name_x + 2*height;
        const float name_end = show_count ? count_x - pad : row.Max.x - pad;

        if (!flags.is_renaming)
        {
            ImGui::InvisibleButton(str_id, row.GetSize());
            if (!ImGui::IsItemVisible()) return out;
            if (ImGui::IsItemHovered())
            {
                const float x = ImGui::GetMousePos().x;
                const bool click = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
                out.visibility_toggled = click && x < eye_end;
                out.open_toggled = flags.is_group && click && x >= eye_end && x < name_x;
                out.clicked = click && x >= eye_end;
                out.right_clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Right);
                out.name_double_clicked = x >= name_x && x < name_end && ImGui::IsMouseDoubleClicked(0);
            }
        }

        auto* draw = window->DrawList;
        if (flags.is_selected || (!flags.is_renaming && ImGui::IsItemHovered()))
            draw->AddRectFilled(row.Min, row.Max, ImGui::GetColorU32(
                flags.is_selected ? ImGuiCol_Header : ImGuiCol_HeaderHovered), style.FrameRounding);

        const auto text = ImGui::GetColorU32(ImGuiCol_Text);
        const auto dim = ImGui::GetColorU32(ImGuiCol_TextDisabled);
        draw->PushClipRect(row.Min, row.Max, true);
        draw->AddText({pos.x + pad, y}, flags.visible ? text : dim, eye);
        draw->AddText({eye_end, y}, text, icon);
        if (show_count) draw->AddText({count_x, y}, dim, count.c_str());
        if (!flags.is_renaming && name_end > name_x)
            ImGui::RenderTextEllipsis(draw, {name_x,y}, {name_end,row.Max.y}, name_end,
                                      name.data(), name.data()+name.size(), nullptr);
        draw->PopClipRect();

        const ImGuiID focus_id = ImGui::GetID("##rename_focus");
        auto* storage = ImGui::GetStateStorage();
        if (flags.is_renaming)
        {
            const float start = std::max(pos.x, std::min(name_x - gap, row.Max.x - 2*height));
            ImGui::SetCursorScreenPos({start, pos.y});
            ImGui::SetNextItemWidth(std::max(1.f, row.Max.x - start));
            ImGui::PushStyleVarX(ImGuiStyleVar_FramePadding, gap);
            if (!storage->GetBool(focus_id))
            {
                ImGui::SetKeyboardFocusHere();
                storage->SetBool(focus_id, true);
            }
            out.rename_submitted = ImGui::InputText("##NameInput", &name,
                ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue);
            out.rename_submitted |= ImGui::IsItemDeactivated();
            if (out.rename_submitted) storage->SetBool(focus_id, false);
            ImGui::PopStyleVar();
        }
        else storage->SetBool(focus_id, false);
        return out;
    }
}
