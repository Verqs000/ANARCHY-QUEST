// The look both programs share: colours, fonts and a few building blocks.
#pragma once
#include "ui.h"
#include "core/util.h"
#include <imgui.h>
#include <imgui_internal.h>
namespace anarchy::ui {
constexpr ImU32 rgb(u32 h, u32 a = 255) { return IM_COL32(h >> 16 & 255, h >> 8 & 255, h & 255, a); }
// One blue family; green, amber and red are kept for meaning only.
constexpr ImU32 kBg = rgb(0x07101F), kSide = rgb(0x0A1629), kCard = rgb(0x0E1D36), kCardHi = rgb(0x142847), kLine = rgb(0x1D3558), kBlue = rgb(0x2F7BFF), kBlueHi = rgb(0x5A9BFF), kText = rgb(0xE8F0FF), kDim = rgb(0x8FA6C9), kGood = rgb(0x35D0A5), kWarn = rgb(0xFFB84D), kBad = rgb(0xFF5C6C);
inline ImVec4 v4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }
inline ImFont *fBody, *fBold, *fTitle, *fSmall; inline float S = 1;
// ---- building blocks ----
inline float px(float v) { return v * S; }
inline void text(ImFont* f, ImU32 c, const char* t) { ImGui::PushFont(f); ImGui::PushStyleColor(ImGuiCol_Text, c); ImGui::TextUnformatted(t); ImGui::PopStyleColor(); ImGui::PopFont(); }
inline void wrap(ImU32 c, const std::string& t, ImFont* f = nullptr) { if (f) ImGui::PushFont(f); ImGui::PushStyleColor(ImGuiCol_Text, c); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(t.data(), t.data() + t.size()); ImGui::PopTextWrapPos(); ImGui::PopStyleColor(); if (f) ImGui::PopFont(); }
inline bool button(const char* l, bool primary = false, ImVec2 sz = {}) { if (primary) { ImGui::PushStyleColor(ImGuiCol_Button, v4(kBlue)); ImGui::PushStyleColor(ImGuiCol_ButtonHovered, v4(kBlueHi)); ImGui::PushStyleColor(ImGuiCol_ButtonActive, v4(rgb(0x1F63DB))); } bool r = ImGui::Button(l, sz); if (primary) ImGui::PopStyleColor(3); return r; }
inline void dot(ImU32 c, float r = 4.5f) { auto p = ImGui::GetCursorScreenPos(); float h = ImGui::GetTextLineHeight(); ImGui::GetWindowDrawList()->AddCircleFilled({ p.x + px(r), p.y + h / 2 }, px(r), c, 20); ImGui::Dummy({ px(r * 2 + 4), h }); ImGui::SameLine(0, px(4)); }
inline bool card(const char* id, ImVec2 size = { 0, 0 }) { ImGui::PushStyleColor(ImGuiCol_ChildBg, v4(kCard)); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { px(18), px(14) }); return ImGui::BeginChild(id, size, ImGuiChildFlags_AlwaysUseWindowPadding | (size.y == 0 ? ImGuiChildFlags_AutoResizeY : 0) | ImGuiChildFlags_Borders); }
inline void endCard() { ImGui::EndChild(); ImGui::PopStyleVar(); ImGui::PopStyleColor(); }
inline void title(const char* t, const char* sub) { text(fTitle, kText, t); wrap(kDim, sub); ImGui::Dummy({ 0, px(8) }); }
inline void logo(ImVec2 c, float r, ImU32 col) { auto d = ImGui::GetWindowDrawList(); d->PathLineTo({ c.x, c.y - r }); d->PathLineTo({ c.x + r * .82f, c.y - r * .68f }); d->PathLineTo({ c.x + r * .82f, c.y + r * .05f }); d->PathBezierCubicCurveTo({ c.x + r * .8f, c.y + r * .6f }, { c.x + r * .35f, c.y + r * .85f }, { c.x, c.y + r }); d->PathBezierCubicCurveTo({ c.x - r * .35f, c.y + r * .85f }, { c.x - r * .8f, c.y + r * .6f }, { c.x - r * .82f, c.y + r * .05f }); d->PathLineTo({ c.x - r * .82f, c.y - r * .68f }); d->PathFillConvex(col); ImVec2 a{ c.x, c.y - r * .5f }, b{ c.x + r * .42f, c.y + r * .5f }, e{ c.x - r * .42f, c.y + r * .5f }; d->AddLine(a, b, rgb(0xFFFFFF), r * .17f); d->AddLine(a, e, rgb(0xFFFFFF), r * .17f); d->AddLine({ c.x - r * .27f, c.y + r * .17f }, { c.x + r * .27f, c.y + r * .17f }, rgb(0xFFFFFF), r * .15f); }
inline void stat(const char* id, const char* label, const std::string& value, ImU32 c, float w) { card(id, { w, px(76) }); text(fSmall, kDim, label); text(fBold, c, value.c_str()); endCard(); }
}
