#include "hub_style.hpp"
#include <modrelay/ui/game_hub.hpp>
#include <imgui_internal.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#if defined(__arm__)
#include <modrelay/ui/fonts.hpp>
#endif

namespace zelda3ds::hub {
namespace ui = modrelay::ui;
namespace kit = modrelay::ui::game_style;
using modrelay::ui::game_hub::tr;
namespace {

// The game's palette (with Theme's colours).
constexpr ImU32 Plaque = IM_COL32(14, 12, 10, 240),
                PlaqueEdge = IM_COL32(200, 196, 182, 255), PlaqueInner = IM_COL32(86, 82, 72, 255),
                StoneTop = IM_COL32(228, 220, 196, 255), StoneBottom = IM_COL32(186, 176, 148, 255),
                StoneEdge = IM_COL32(92, 80, 56, 255), StoneLight = IM_COL32(248, 242, 224, 255),
                Ink = IM_COL32(56, 46, 32, 255), White = IM_COL32(252, 250, 244, 255),
                Pale = IM_COL32(222, 212, 186, 255), Gold = IM_COL32(250, 216, 64, 255),
                GoldDark = IM_COL32(92, 62, 8, 255), Shadow = IM_COL32(0, 0, 0, 120),
                BlueTop = IM_COL32(112, 152, 222, 255), BlueBottom = IM_COL32(58, 94, 176, 255),
                RedTop = IM_COL32(214, 98, 88, 255), RedBottom = IM_COL32(158, 50, 44, 255),
                GreenTop = IM_COL32(138, 206, 84, 255), GreenBottom = IM_COL32(62, 150, 40, 255),
                BrownTop = IM_COL32(184, 136, 86, 255), BrownBottom = IM_COL32(132, 88, 48, 255),
                Groove = IM_COL32(28, 24, 16, 255);
// Text sizes, in pixels of the 320x240 screen.
constexpr float Body = 12.f, Small = 11.f;
// The share of a row the value takes, on its right.
constexpr float ValueShare = .42f;
// Owns L and R each frame, for the nested pages.
constexpr ImGuiID Shoulders = 0x4f6f5452;

ImU32 alpha(ImU32 c, float a) {
    return (c & ~IM_COL32_A_MASK) | (ImU32(((c >> IM_COL32_A_SHIFT) & 0xff) * a) << IM_COL32_A_SHIFT);
}
// A rectangle shaded from top to bottom.
void gradient(ImDrawList* d, ImVec2 a, ImVec2 b, ImU32 top, ImU32 bottom, float rounding = 0) {
    if (rounding <= 0) {
        d->AddRectFilledMultiColor(a, b, top, top, bottom, bottom);
        return;
    }
    const int start = d->VtxBuffer.Size;
    d->AddRectFilled(a, b, IM_COL32_WHITE, rounding);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(d, start, d->VtxBuffer.Size, a, {a.x, b.y}, top, bottom);
    const float top_alpha = float((top >> IM_COL32_A_SHIFT) & 0xff) / 255.f;
    for (int i = start; i < d->VtxBuffer.Size; ++i) d->VtxBuffer[i].col = alpha(d->VtxBuffer[i].col, top_alpha);
}
// Text up to "###" (an ImGui id suffix).
const char* text_end(const char* text) {
    const char* id = strstr(text, "###");
    return id ? id : text + strlen(text);
}
ImVec2 measure(ImFont* font, float size, const char* text, float wrap = 0) {
    return font->CalcTextSizeA(size, 100000.f, wrap, text, text_end(text));
}
// The game's lettering: white on colour has a dark shadow under it.
void text(ImDrawList* d, ImFont* font, float size, ImVec2 p, ImU32 color, const char* s, float wrap = 0,
          bool shadow = false) {
    p = {floorf(p.x + .5f), floorf(p.y + .5f)};
    if (shadow) d->AddText(font, size, {p.x + 1.f, p.y + 1.f}, alpha(Shadow, ((color >> 24) & 0xff) / 255.f), s, text_end(s), wrap);
    d->AddText(font, size, p, color, s, text_end(s), wrap);
}
// Text centred in a box.
void centred(ImDrawList* d, ImFont* font, float size, ImVec2 a, ImVec2 b, ImU32 color, const char* s, bool shadow = false) {
    const ImVec2 m = measure(font, size, s);
    text(d, font, size, {(a.x + b.x - m.x) * .5f, (a.y + b.y - m.y) * .5f}, color, s, 0, shadow);
}
// A letter centred on c by its drawn shape, not its line box.
void letter(ImDrawList* d, ImFont* font, float size, ImVec2 c, ImU32 color, const char* s) {
    const ImFontGlyph* glyph = font->GetFontBaked(size)->FindGlyph(ImWchar(s[0]));
    if (!glyph) return;
    d->AddText(font, size, {floorf(c.x - (glyph->X0 + glyph->X1) * .5f + .5f), floorf(c.y - (glyph->Y0 + glyph->Y1) * .5f + .5f)},
               color, s, s + 1);
}
// A pad button as the game draws it: a white disc with its dark letter.
void pad_glyph(ImDrawList* d, ImFont* font, ImVec2 c, float k, const char* name) {
    d->AddCircleFilled(c, k * 6.5f, IM_COL32(40, 34, 24, 255), 14);
    d->AddCircleFilled(c, k * 5.5f, White, 14);
    letter(d, font, k * 9.f, c, IM_COL32(40, 34, 24, 255), name);
}
// The cursor of the game's menus: four gold brackets on the corners, breathing
// in and out.
void brackets(ImDrawList* d, ImVec2 a, ImVec2 b, float k, float t) {
    if (t <= 0.f) return;
    const float out = k * (1.5f + 1.f * sinf(float(ImGui::GetTime()) * 5.f)), arm = k * 6.f, w = k * 2.f;
    a = {a.x - out, a.y - out};
    b = {b.x + out, b.y + out};
    const ImU32 gold = alpha(Gold, t), dark = alpha(GoldDark, t);
    const ImVec2 corners[4] = {a, {b.x, a.y}, {a.x, b.y}, b};
    for (int i = 0; i < 4; ++i) {
        const ImVec2 c = corners[i];
        const float sx = (i & 1) ? -1.f : 1.f, sy = (i & 2) ? -1.f : 1.f;
        // Each bracket: its outline, then the gold.
        for (int pass = 0; pass < 2; ++pass) {
            const float g = pass ? 0.f : k;
            const ImU32 col = pass ? gold : dark;
            const ImVec2 h0{c.x - sx * g, c.y - sy * g}, h1{c.x + sx * (arm + g), c.y + sy * (w + g)};
            const ImVec2 v0{c.x - sx * g, c.y - sy * g}, v1{c.x + sx * (w + g), c.y + sy * (arm + g)};
            d->AddRectFilled({fminf(h0.x, h1.x), fminf(h0.y, h1.y)}, {fmaxf(h0.x, h1.x), fmaxf(h0.y, h1.y)}, col);
            d->AddRectFilled({fminf(v0.x, v1.x), fminf(v0.y, v1.y)}, {fmaxf(v0.x, v1.x), fmaxf(v0.y, v1.y)}, col);
        }
    }
}
// Hot-state easing kept per item: 0 at rest, 1 when chosen.
float ease(ImGuiID id, bool hot) {
    ImGuiStorage* storage = ImGui::GetStateStorage();
    float t = storage->GetFloat(id, 0.f);
    t += (hot ? 1.f : -1.f) * ImGui::GetIO().DeltaTime * 12.f;
    t = t < 0.f ? 0.f : t > 1.f ? 1.f : t;
    storage->SetFloat(id, t);
    return t;
}
// A coloured face in a pale stone rim, as the game's buttons (Start, Save).
void stone_button(ImDrawList* d, ImVec2 a, ImVec2 b, float k, ImU32 top, ImU32 bottom, float fade) {
    const float r = k * 5.f;
    d->AddRectFilled({a.x, a.y + k * 2.f}, {b.x, b.y + k * 2.f}, alpha(Shadow, fade), r);
    gradient(d, a, b, alpha(StoneLight, fade), alpha(IM_COL32(150, 144, 126, 255), fade), r);
    gradient(d, {a.x + k * 2.f, a.y + k * 2.f}, {b.x - k * 2.f, b.y - k * 2.f}, alpha(top, fade), alpha(bottom, fade), r - k);
    d->AddLine({a.x + r, a.y + k * 3.f}, {b.x - r, a.y + k * 3.f}, alpha(IM_COL32(255, 255, 255, 90), fade), k);
}
// Left and right arrows inside a value case.
void arrows(ImDrawList* d, ImVec2 a, ImVec2 b, float k, bool left, bool right, ImU32 color) {
    const float cy = (a.y + b.y) * .5f, s = k * 3.5f;
    if (left) d->AddTriangleFilled({a.x + k * 5.f, cy}, {a.x + k * 5.f + s, cy - s}, {a.x + k * 5.f + s, cy + s}, color);
    if (right) d->AddTriangleFilled({b.x - k * 5.f, cy}, {b.x - k * 5.f - s, cy - s}, {b.x - k * 5.f - s, cy + s}, color);
}
// The carved background of the bottom screen: dark stone with a few vines.
void background(ImDrawList* d, const Theme& theme, float W, float H, float k) {
    d->AddRectFilledMultiColor({0, 0}, {W, H}, theme.ground, theme.ground, theme.ground_low, theme.ground_low);
    const float t = k * 2.f;
    for (float side = -1; side <= 1; side += 2) {
        const float x = side < 0 ? 0.f : W;
        for (int i = 0; i < 3; ++i) {
            const float y = H * (.18f + .3f * float(i));
            d->AddBezierCubic({x, y}, {x - side * k * 40.f, y - k * 30.f}, {x - side * k * 70.f, y + k * 20.f},
                              {x - side * k * 34.f, y + k * 34.f}, theme.carving, t, 8);
        }
    }
}

}

void Style::load_fonts() {
    if (font) return;
#if defined(__arm__)
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;
    const auto manrope = ui::fonts::manrope();
    font = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<void*>(manrope.data), int(manrope.size), Body, &config);
#endif
    if (!font) font = ImGui::GetFont();
}

void Style::frame(ui::Frame& f) {
    load_fonts();
    const float W = f.width, H = f.height, k = k_ = (H / 240.f < W / 320.f ? H / 240.f : W / 320.f);
    description_[0] = 0;
    section_[0] = 0;
    chat_index_ = 0;
    reset_hint_ = false;
    static char shown[64];
    bool turned = strcmp(shown, f.active) != 0;
    snprintf(shown, sizeof shown, "%s", f.active);
    const ui::Page* page = f.pages;
    unsigned active = 0;
    for (unsigned i = 0; i < f.count; ++i)
        if (!strcmp(f.pages[i].id, f.active)) page = &f.pages[i], active = i;

    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({W, H});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {k * 4.f, k * 3.f});
    ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32(0, 0, 0, 0));
    ImGui::Begin("##HyruleHub", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
    // Opening the Hub puts the choice on the page's first row, as turning a page does.
    turned |= ImGui::IsWindowAppearing();
    ImDrawList* d = ImGui::GetWindowDrawList();
    background(d, theme_, W, H, k);
    // L and R are the nested pages' alone, as ZL and ZR: the Hub's pages
    // don't turn with them.
    ImGui::SetKeyOwner(ImGuiKey_GamepadL1, Shoulders, ImGuiInputFlags_LockThisFrame);
    ImGui::SetKeyOwner(ImGuiKey_GamepadR1, Shoulders, ImGuiInputFlags_LockThisFrame);

    // The page: its rows between the plaque and the tabs, scrolled with the choice.
    const float top = k * 44.f, bottom = H - k * 40.f, left = k * 6.f, right = W - k * 6.f;
    // A page turned shows from its top: the list keeps its scroll otherwise.
    if (turned) ImGui::SetNextWindowFocus(), ImGui::SetNextWindowScroll({0, 0});
    ImGui::SetCursorScreenPos({left, top});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {k * 5.f, k * 4.f});
    ImGui::BeginChild("page", {right - left, bottom - top}, ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
    if (turned) ImGui::SetKeyboardFocusHere();
    ImGui::PushID(page->id);
    f.content(f, *page);
    ImGui::PopID();
    ImGui::Dummy({0, k * 2.f});
    // A thin stone mark at the right shows where the list is.
    if (ImGui::GetScrollMaxY() > 0.f) {
        ImDrawList* cd = ImGui::GetWindowDrawList();
        const ImVec2 wa = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        const float span = ws.y - k * 8.f, part = ws.y / (ws.y + ImGui::GetScrollMaxY());
        const float y0 = wa.y + k * 4.f + span * (1.f - part) * (ImGui::GetScrollY() / ImGui::GetScrollMaxY());
        cd->AddRectFilled({wa.x + ws.x - k * 3.f, wa.y + k * 4.f}, {wa.x + ws.x - k, wa.y + ws.y - k * 4.f}, IM_COL32(0, 0, 0, 90));
        cd->AddRectFilled({wa.x + ws.x - k * 3.f, y0}, {wa.x + ws.x - k, y0 + span * part}, Pale);
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    // The black plaque at the top tells what the chosen item does, as the
    // game's tells what to do ("Choose a file.").
    {
        const ImVec2 a{k * 6.f, k * 4.f}, b{W - k * 6.f, k * 40.f};
        d->AddRectFilled(a, b, Plaque, k * 7.f);
        d->AddRect(a, b, PlaqueEdge, k * 7.f, 0, k * 1.5f);
        d->AddRect({a.x + k * 3.f, a.y + k * 3.f}, {b.x - k * 3.f, b.y - k * 3.f}, PlaqueInner, k * 5.f, 0, k);
        const char* about = description_[0] ? description_ : kit::page_about(*page);
        if (!about) about = tr("Play with your friends: they see you as soon as you are connected.",
                               "Jouez avec vos amis : ils vous voient dès que vous êtes connecté.");
        // Y, when the chosen row goes back to its default with it: on the
        // plaque's right, the description beside it.
        float end = b.x;
        if (reset_hint_) {
            const char* label = tr("Default", "Défaut");
            const ImVec2 lm = measure(font, k * 10.f, label);
            const float cy = (a.y + b.y) * .5f, x = b.x - k * 10.f - lm.x;
            text(d, font, k * 10.f, {x, cy - lm.y * .5f}, Pale, label);
            pad_glyph(d, font, {x - k * 9.f, cy}, k, "Y");
            end = x - k * 18.f;
            d->AddLine({end, a.y + k * 7.f}, {end, b.y - k * 7.f}, PlaqueInner, k);
        }
        const float wrap = end - a.x - k * 20.f;
        const ImVec2 m = measure(font, k * Small, about, wrap);
        text(d, font, k * Small, {(a.x + end - m.x) * .5f, (a.y + b.y - m.y) * .5f}, White, about, wrap);
    }

    // The red Back tab in the corner, with B.
    {
        const ImVec2 a{0, H - k * 36.f}, b{k * 44.f, H};
        ImGui::SetCursorScreenPos(a);
        if (ImGui::InvisibleButton("back", {b.x - a.x, b.y - a.y})) f.close = true;
        const bool held = ImGui::IsItemActive();
        d->AddRectFilled(a, {b.x + k * 2.f, b.y}, IM_COL32(20, 16, 10, 255), k * 8.f, ImDrawFlags_RoundCornersTopRight);
        gradient(d, {a.x, a.y + k * 2.f}, b, held ? RedBottom : RedTop, RedBottom, k * 7.f);
        pad_glyph(d, font, {(a.x + b.x) * .5f, a.y + k * 11.f}, k, "B");
        centred(d, font, k * 10.f, {a.x, a.y + k * 18.f}, {b.x, b.y}, White, tr("Back", "Retour"), true);
    }

    // The pages as the game's Gear, Map and Items tabs: coloured stone, the
    // page shown raised. Touched only: L and R turn the nested pages.
    {
        const float x0 = k * 50.f, x1 = W - k * 4.f, gap = k * 4.f;
        // Each tab as wide as its label, the room left shared between them.
        const unsigned count = f.count < 8 ? f.count : 8;
        float widths[8], total = 0;
        for (unsigned i = 0; i < count; ++i) total += widths[i] = measure(font, k * Body, f.pages[i].label).x + k * 12.f;
        const float space = x1 - x0 - gap * float(count > 1 ? count - 1 : 0);
        float x = x0;
        for (unsigned i = 0; i < count; ++i) {
            const auto& p = f.pages[i];
            const bool selected = i == active;
            const float slot = space >= total ? widths[i] + (space - total) / float(count) : widths[i] * space / total;
            const ImVec2 a{x, H - (selected ? k * 38.f : k * 33.f)}, b{x + slot, H + k * 4.f};
            x += slot + gap;
            ImGui::SetCursorScreenPos({a.x, H - k * 38.f});
            ImGui::PushID(int(i));
            if (ImGui::InvisibleButton("page", {slot, k * 38.f})) f.active = p.id;
            ImGui::PopID();
            const ImU32* colors = theme_.tabs[i % (sizeof theme_.tabs / sizeof *theme_.tabs)];
            const float fade = selected ? 1.f : .72f;
            d->AddRectFilled({a.x, a.y + k * 2.f}, {b.x, b.y}, Shadow, k * 6.f);
            gradient(d, a, b, alpha(StoneLight, 1.f), IM_COL32(150, 144, 126, 255), k * 6.f);
            const ImU32 top_color = selected ? colors[0] : IM_COL32((colors[0] & 0xff) * 3 / 4, ((colors[0] >> 8) & 0xff) * 3 / 4,
                                                                    ((colors[0] >> 16) & 0xff) * 3 / 4, 255);
            gradient(d, {a.x + k * 3.f, a.y + k * 3.f}, {b.x - k * 3.f, b.y}, top_color, colors[1], k * 4.f);
            // The label as large as fits.
            float size = k * Body;
            const float room = slot - k * 10.f;
            const float width = measure(font, size, p.label).x;
            if (width > room) size = floorf(size * room / width);
            centred(d, font, size, {a.x, a.y + k * 2.f}, {b.x, H}, alpha(White, fade > .9f ? 1.f : .85f), p.label, true);
            if (p.unread) d->AddCircleFilled({b.x - k * 6.f, a.y + k * 6.f}, k * 3.f, Gold, 10);
        }
    }

    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

bool Style::row(const char* id, const char* label, bool* hot, bool interactive) {
    const float k = k_, w = ImGui::GetContentRegionAvail().x;
    // A long label gets smaller, then takes two lines in a taller row.
    const float room = w * (1.f - ValueShare) - k * 14.f;
    float size = k * Body, wrap = 0;
    ImVec2 m = measure(font, size, label);
    if (m.x > room) {
        size = fmaxf(k * 10.f, floorf(size * room / m.x));
        m = measure(font, size, label);
        if (m.x > room) m = measure(font, size, label, wrap = room);
    }
    const float h = fmaxf(k * 24.f, ceilf(m.y + k * 6.f));
    const ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + w, a.y + h};
    // A row that only shows a value takes neither a touch nor the focus.
    bool pressed = false;
    if (interactive) pressed = ImGui::InvisibleButton(id, {w, h}, ImGuiButtonFlags_EnableNav);
    else ImGui::Dummy({w, h});
    const bool chosen = interactive && (ImGui::IsItemHovered() || ImGui::IsItemFocused());
    const bool disabled = ImGui::GetItemFlags() & ImGuiItemFlags_Disabled;
    *hot = chosen && !disabled;
    // Rows scrolled out of the page are not drawn: the GPU would only clip them.
    if (!ImGui::IsItemVisible()) return pressed && !disabled;
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float fade = disabled ? .55f : 1.f;
    if (interactive) {
        // A pale stone slab, as the game's file slots.
        gradient(d, a, b, alpha(StoneTop, fade), alpha(StoneBottom, fade), k * 4.f);
        d->AddRect(a, b, alpha(StoneEdge, fade), k * 4.f, 0, k);
        d->AddLine({a.x + k * 4.f, a.y + k * 1.5f}, {b.x - k * 4.f, a.y + k * 1.5f}, alpha(StoneLight, fade), k);
        text(d, font, size, {a.x + k * 8.f, a.y + (h - m.y) * .5f}, alpha(Ink, fade), label, wrap);
    } else {
        // Sunk in the carving: there is nothing to change here.
        d->AddRectFilled(a, b, IM_COL32(0, 0, 0, 80), k * 4.f);
        d->AddRect(a, b, IM_COL32(150, 136, 100, 70), k * 4.f, 0, k);
        text(d, font, size, {a.x + k * 8.f, a.y + (h - m.y) * .5f}, alpha(Pale, fade), label, wrap);
    }
    return pressed && !disabled;
}

ImVec4 Style::value_case() const {
    const ImVec2 rmin = ImGui::GetItemRectMin(), rmax = ImGui::GetItemRectMax();
    const float w = (rmax.x - rmin.x) * ValueShare, cy = (rmin.y + rmax.y) * .5f;
    return {rmax.x - w, cy - k_ * 9.f, rmax.x - k_ * 3.f, cy + k_ * 9.f};
}

void Style::section(const char* title) {
    const float k = k_;
    snprintf(section_, sizeof section_, "%s", title);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x, h = k * 16.f;
    ImDrawList* d = ImGui::GetWindowDrawList();
    const ImVec2 m = measure(font, k * Small, title);
    const float cx = p.x + w * .5f, cy = p.y + h * .5f;
    text(d, font, k * Small, {cx - m.x * .5f, cy - m.y * .5f}, theme_.title, title, 0, true);
    for (float side = -1; side <= 1; side += 2) {
        const float x0 = cx + side * (m.x * .5f + k * 8.f), x1 = cx + side * w * .46f;
        d->AddLine({x0, cy}, {x1, cy}, theme_.rule, k);
        d->AddCircleFilled({x1, cy}, k * 1.5f, theme_.rule, 6);
    }
    ImGui::Dummy({w, h});
}
void Style::end_section() { ImGui::Dummy({0, k_ * 2.f}); }
void Style::separator() {
    const float k = k_, w = ImGui::GetContentRegionAvail().x;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float cy = p.y + k * 5.f, cx = p.x + w * .5f;
    d->AddLine({p.x + w * .15f, cy}, {p.x + w * .85f, cy}, theme_.rule, k);
    const ImVec2 diamond[4] = {{cx, cy - k * 3.f}, {cx + k * 3.f, cy}, {cx, cy + k * 3.f}, {cx - k * 3.f, cy}};
    d->AddConvexPolyFilled(diamond, 4, theme_.title);
    ImGui::Dummy({w, k * 10.f});
}

// Nested pages: a bar of tabs over the chosen page; L or ZL and R or ZR turn them.
bool Style::begin_pages() {
    const float k = k_;
    const bool back = ImGui::IsKeyPressed(ImGuiKey_GamepadL1, 0, Shoulders) || ImGui::IsKeyPressed(ImGuiKey_GamepadL2, false);
    const bool next = ImGui::IsKeyPressed(ImGuiKey_GamepadR1, 0, Shoulders) || ImGui::IsKeyPressed(ImGuiKey_GamepadR2, false);
    pages_.begin(ImGui::GetID("pages"), int(next) - int(back));
    ImGuiStorage* storage = ImGui::GetStateStorage();
    // A page turned (here, or touched on the last frame) shows from its top,
    // its first row chosen.
    const bool turned = pages_.selected != storage->GetInt(pages_.id, 0) || storage->GetBool(pages_.id + 2, false);
    storage->SetBool(pages_.id + 2, false);
    page_shown_ = pages_.selected;
    if (turned) ImGui::SetScrollY(0.f);
    bar_ = ImGui::GetCursorScreenPos();
    // A single page needs no bar (its count is known from the last frame).
    bar_shown_ = pages_.count > 1;
    const float w = ImGui::GetContentRegionAvail().x;
    if (bar_shown_) {
        ImGui::GetWindowDrawList()->AddRectFilled(bar_, {bar_.x + w, bar_.y + k * 24.f}, IM_COL32(0, 0, 0, 90), k * 5.f);
        ImGui::Dummy({w, k * 24.f});
    }
    if (turned) ImGui::SetKeyboardFocusHere();
    bar_cursor_ = ImGui::GetCursorScreenPos();
    // The tabs centred on the bar (their width is known from the last frame).
    const float tabs = storage->GetFloat(pages_.id + 3, 0.f);
    bar_x_ = bar_start_ = bar_.x + (w - tabs > k * 4.f ? (w - tabs) * .5f : k * 2.f);
    return true;
}
bool Style::page(const char* label) {
    const float k = k_;
    if (!bar_shown_) return pages_.next(false);
    const ImVec2 back = pages_.index ? ImGui::GetCursorScreenPos() : bar_cursor_;
    const ImVec2 m = measure(font, k * Body, label);
    const float w = m.x + k * 20.f, h = k * 20.f;
    ImGui::SetCursorScreenPos({bar_x_, bar_.y + k * 2.f});
    ImGui::PushID(pages_.index);
    // Touched: the pad's choice stays on the rows.
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    const bool touched = ImGui::InvisibleButton("tab", {w, h});
    ImGui::PopItemFlag();
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();
    const bool selected = pages_.next(touched);
    ImDrawList* d = ImGui::GetWindowDrawList();
    const ImVec2 a{bar_x_, bar_.y + k * 2.f}, b{bar_x_ + w, bar_.y + k * 2.f + h};
    if (selected) gradient(d, a, b, BlueTop, BlueBottom, k * 4.f);
    else if (hovered) d->AddRectFilled(a, b, IM_COL32(255, 255, 255, 30), k * 4.f);
    centred(d, font, k * Body, a, b, selected ? White : alpha(Pale, .8f), label, selected);
    bar_x_ += w + k * 2.f;
    ImGui::SetCursorScreenPos(back);
    return selected;
}
void Style::end_page() {}
void Style::end_pages() {
    pages_.end();
    if (pages_.selected != page_shown_) ImGui::GetStateStorage()->SetBool(pages_.id + 2, true);
    if (bar_shown_) ImGui::GetStateStorage()->SetFloat(pages_.id + 3, bar_x_ - bar_start_ - k_ * 2.f);
    ImGui::Dummy({0, 0});
}

bool Style::begin_checklist(const char* title, int columns, char*, size_t) {
    // No search here: the pad has no keyboard for it. A list under a section
    // of the same name keeps one title.
    if (*title && strcmp(title, section_)) section(title);
    const int fit = int(ImGui::GetContentRegionAvail().x / (k_ * 130.f));
    columns_ = columns < fit ? columns : fit < 1 ? 1 : fit;
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, {k_ * 2.f, k_ * 2.f});
    if (ImGui::BeginTable("choices", columns_, ImGuiTableFlags_SizingStretchSame)) return true;
    ImGui::PopStyleVar();
    return false;
}
void Style::checklist_item() { ImGui::TableNextColumn(); }
// A small stone slab with the game's check box: a dark square, green and ticked
// when checked.
bool Style::check_tile(const char* label, bool* checked) {
    const float k = k_, w = ImGui::GetContentRegionAvail().x, h = k * 22.f;
    const ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + w, a.y + h};
    const bool pressed = ImGui::InvisibleButton(label, {w, h}, ImGuiButtonFlags_EnableNav);
    const bool disabled = ImGui::GetItemFlags() & ImGuiItemFlags_Disabled;
    const bool chosen = !disabled && (ImGui::IsItemHovered() || ImGui::IsItemFocused());
    const float t = ease(ImGui::GetItemID(), chosen);
    if (pressed && !disabled) *checked = !*checked;
    if (!ImGui::IsItemVisible()) return pressed && !disabled;
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float fade = disabled ? .55f : 1.f;
    gradient(d, a, b, alpha(StoneTop, fade), alpha(StoneBottom, fade), k * 3.f);
    d->AddRect(a, b, alpha(StoneEdge, fade), k * 3.f, 0, k);
    const ImVec2 ba{a.x + k * 5.f, a.y + (h - k * 12.f) * .5f}, bb{ba.x + k * 12.f, ba.y + k * 12.f};
    if (*checked) {
        gradient(d, ba, bb, alpha(GreenTop, fade), alpha(GreenBottom, fade), k * 2.f);
        const ImVec2 tick[3] = {{ba.x + k * 2.5f, ba.y + k * 6.f}, {ba.x + k * 5.f, ba.y + k * 9.f}, {ba.x + k * 9.5f, ba.y + k * 3.f}};
        d->AddPolyline(tick, 3, alpha(White, fade), 0, k * 2.f);
    } else {
        d->AddRectFilled(ba, bb, alpha(Groove, fade), k * 2.f);
    }
    d->AddRect(ba, bb, alpha(StoneEdge, fade), k * 2.f, 0, k);
    const float x = bb.x + k * 5.f;
    d->PushClipRect({x, a.y}, {b.x - k * 3.f, b.y}, true);
    const ImVec2 m = measure(font, k * Small, label);
    text(d, font, k * Small, {x, a.y + (h - m.y) * .5f}, alpha(Ink, fade), label);
    d->PopClipRect();
    brackets(d, a, b, k, t);
    return pressed && !disabled;
}
void Style::end_checklist_item() {}
void Style::end_checklist() {
    ImGui::EndTable();
    ImGui::PopStyleVar();
}

// On or off as the game's Save and Don't Save buttons: blue for on, red for off.
bool Style::toggle(const char* title, bool* value) {
    bool hot;
    const bool changed = kit::toggle(row(title, title, &hot), value);
    const float t = ease(ImGui::GetItemID(), hot);
    if (!ImGui::IsItemVisible()) return changed;
    const float k = k_;
    const ImVec2 rmin = ImGui::GetItemRectMin(), rmax = ImGui::GetItemRectMax();
    const ImVec4 c = value_case();
    ImDrawList* d = ImGui::GetWindowDrawList();
    const ImVec2 a{c.x, c.y}, b{c.z, c.w};
    gradient(d, a, b, *value ? BlueTop : RedTop, *value ? BlueBottom : RedBottom, k * 3.f);
    d->AddRect(a, b, IM_COL32(40, 30, 20, 160), k * 3.f, 0, k);
    centred(d, font, k * Body, a, b, White, *value ? kit::on_text() : kit::off_text(), true);
    arrows(d, a, b, k, !*value, *value, alpha(White, .8f));
    brackets(d, rmin, rmax, k, t);
    return changed;
}

// A number in a dark groove that fills in green, as the game's magic meter.
ui::SliderResult Style::slider(const ui::Slider& s, mr_config_value* value) {
    bool hot;
    row(s.title, s.title, &hot);
    const ImGuiID id = ImGui::GetItemID();
    auto result = ui::SliderResult::None;
    const int direction = kit::pad_direction();
    if (s.reset && ImGui::IsItemFocused()) {
        reset_hint_ = true;
        if (kit::pad_pressed(ImGuiKey_GamepadFaceLeft)) result = ui::SliderResult::Reset;
    }
    const ImVec4 c = value_case();
    // A touch that starts on the groove sets the value under the finger, and
    // follows it while it slides.
    float touched = -1.f;
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsItemActive() && GImGui->ActiveIdSource == ImGuiInputSource_Mouse && io.MouseDown[0] &&
        io.MouseClickedPos[0].x >= c.x) {
        const float x = (io.MousePos.x - c.x - k_ * 2.f) / (c.z - c.x - k_ * 4.f);
        touched = x < 0.f ? 0.f : x > 1.f ? 1.f : x;
    }
    if (kit::slider(s, value, direction, touched) == ui::SliderResult::Changed) result = ui::SliderResult::Changed;
    const kit::SliderValue shown = kit::slider_value(s, *value);
    const float t = ease(id, hot);
    if (!ImGui::IsItemVisible()) return result;
    const float k = k_;
    ImDrawList* d = ImGui::GetWindowDrawList();
    const ImVec2 a{c.x, c.y}, b{c.z, c.w};
    d->AddRectFilled(a, b, Groove, k * 3.f);
    // A gauge fills the groove up to the value; without one it is lit whole, in blue.
    const float fill = s.gauge ? shown.fill : 1.f;
    if (fill > 0) {
        const float x = a.x + k * 2.f + (b.x - a.x - k * 4.f) * fill;
        if (s.gauge) gradient(d, {a.x + k * 2.f, a.y + k * 2.f}, {x, b.y - k * 2.f}, GreenTop, GreenBottom, k * 2.f);
        else gradient(d, {a.x + k * 2.f, a.y + k * 2.f}, {x, b.y - k * 2.f}, BlueTop, BlueBottom, k * 2.f);
    }
    d->AddRect(a, b, IM_COL32(40, 30, 20, 200), k * 3.f, 0, k);
    centred(d, font, k * Body, a, b, White, shown.text, true);
    arrows(d, a, b, k, !shown.low, !shown.high, White);
    brackets(d, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), k, t);
    return result;
}

// A choice among several: the brown of the game's Options button, with arrows.
bool Style::select(const char* title, const ui::SelectOption* options, unsigned count, int32_t* value) {
    bool hot;
    unsigned at;
    const bool changed = kit::select(row(title, title, &hot), options, count, value, &at);
    const float t = ease(ImGui::GetItemID(), hot);
    if (!ImGui::IsItemVisible()) return changed;
    const float k = k_;
    ImDrawList* d = ImGui::GetWindowDrawList();
    const ImVec4 c = value_case();
    const ImVec2 a{c.x, c.y}, b{c.z, c.w};
    gradient(d, a, b, BrownTop, BrownBottom, k * 3.f);
    d->AddRect(a, b, IM_COL32(40, 30, 20, 160), k * 3.f, 0, k);
    centred(d, font, k * Body, a, b, White, count ? options[at].label : "", true);
    arrows(d, a, b, k, true, true, White);
    brackets(d, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), k, t);
    return changed;
}

bool Style::input(const char* title, char* text_value, size_t size) {
    bool hot;
    ImGui::SetNextItemAllowOverlap();
    row(title, title, &hot, false);
    // Typed on a keyboard (emulators); the pad has none.
    const float k = k_;
    const ImVec4 c = value_case();
    const ImVec2 rmin = ImGui::GetItemRectMin(), rmax = ImGui::GetItemRectMax();
    ImGui::SetCursorScreenPos({c.x, c.y});
    ImGui::SetNextItemWidth(c.z - c.x);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, Groove);
    ImGui::PushStyleColor(ImGuiCol_Text, White);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {k * 4.f, (c.w - c.y - k * Body) * .5f});
    ImGui::PushFont(font, k * Body);
    const bool changed = ImGui::InputText("##value", text_value, size);
    ImGui::PopFont();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    ImGui::SetCursorScreenPos({rmin.x, rmax.y + ImGui::GetStyle().ItemSpacing.y});
    ImGui::Dummy({0, 0});
    return changed;
}

// A button as the game's Start: blue in a pale stone rim.
bool Style::button(const char* title) {
    const float k = k_, avail = ImGui::GetContentRegionAvail().x;
    const float w = measure(font, k * Body, title).x + k * 40.f, h = k * 24.f;
    const ImVec2 start = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos({start.x + (avail - w) * .5f, start.y + k * 3.f});
    const ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + w, a.y + h};
    const bool pressed = ImGui::InvisibleButton(title, {w, h}, ImGuiButtonFlags_EnableNav);
    const bool disabled = ImGui::GetItemFlags() & ImGuiItemFlags_Disabled;
    const bool chosen = !disabled && (ImGui::IsItemHovered() || ImGui::IsItemFocused());
    const float t = ease(ImGui::GetItemID(), chosen), fade = disabled ? .45f : 1.f;
    if (ImGui::IsItemVisible()) {
        ImDrawList* d = ImGui::GetWindowDrawList();
        // Held, it sinks as the game's buttons do.
        const float sink = ImGui::IsItemActive() ? k : 0.f;
        stone_button(d, {a.x, a.y + sink}, {b.x, b.y + sink}, k, BlueTop, BlueBottom, fade);
        centred(d, font, k * Body, {a.x, a.y + sink}, {b.x, b.y + sink}, alpha(White, fade), title, true);
        brackets(d, a, b, k, t);
    }
    // Spacing without an item of its own: the description still reads the button.
    ImGui::SetCursorScreenPos({start.x, b.y + k * 6.f});
    ImGui::ItemSize(ImVec2{0, 0});
    return pressed && !disabled;
}

void Style::readout(const char* title, mr_config_type type, const mr_config_value& value) {
    bool hot;
    row(title, title, &hot, false);
    if (!ImGui::IsItemVisible()) return;
    char shown[64];
    kit::value_text(type, value, shown, sizeof shown);
    // Right-aligned, as plain text: a value shown, not one to change.
    const float k = k_;
    const ImVec2 rmax = ImGui::GetItemRectMax(), rmin = ImGui::GetItemRectMin();
    const ImVec2 m = measure(font, k * Body, shown);
    text(ImGui::GetWindowDrawList(), font, k * Body, {rmax.x - k * 8.f - m.x, rmin.y + (rmax.y - rmin.y - m.y) * .5f}, White,
         shown);
}

// A readout to choose: a stone slab like the others, the value in the brown case.
bool Style::readout_button(const char* title, mr_config_type type, const mr_config_value& value) {
    bool hot;
    const bool pressed = row(title, title, &hot);
    const float t = ease(ImGui::GetItemID(), hot);
    if (!ImGui::IsItemVisible()) return pressed;
    char shown[64];
    kit::value_text(type, value, shown, sizeof shown);
    const float k = k_;
    ImDrawList* d = ImGui::GetWindowDrawList();
    const ImVec4 c = value_case();
    const ImVec2 a{c.x, c.y}, b{c.z, c.w};
    gradient(d, a, b, BrownTop, BrownBottom, k * 3.f);
    d->AddRect(a, b, IM_COL32(40, 30, 20, 160), k * 3.f, 0, k);
    centred(d, font, k * Body, a, b, White, shown, true);
    brackets(d, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), k, t);
    return pressed;
}

void Style::description(const char* text_value) {
    if (*text_value && (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) || ImGui::IsItemFocused()))
        snprintf(description_, sizeof description_, "%s", text_value);
}

// A chat line: the others' sunk in the carving with their name in gold, the
// player's own on a pale stone slab, to the right. A note without a name sits
// alone in the middle.
void Style::chat_line(const char* name, const char* message, bool own) {
    const float k = k_, avail = ImGui::GetContentRegionAvail().x;
    const float w = name ? avail * .86f : avail, pad = k * 6.f, wrap = w - pad * 2.f;
    const ImVec2 m = measure(font, k * Small, message, wrap);
    const float name_h = name ? k * 13.f : 0.f, h = m.y + name_h + pad * 1.5f;
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const ImVec2 a{own && name ? start.x + avail - w : start.x, start.y}, b{a.x + w, a.y + h};
    ImGui::SetCursorScreenPos(a);
    // Reached with the pad, to read back.
    ImGui::PushID(chat_index_++);
    ImGui::InvisibleButton("line", {w, h}, ImGuiButtonFlags_EnableNav);
    ImGui::PopID();
    const float t = ease(ImGui::GetItemID(), ImGui::IsItemHovered() || ImGui::IsItemFocused());
    if (ImGui::IsItemVisible()) {
        ImDrawList* d = ImGui::GetWindowDrawList();
        if (!name) {
            text(d, font, k * Small, {a.x + (w - m.x) * .5f, a.y + pad * .75f}, alpha(Pale, .75f), message, wrap);
        } else {
            if (own) {
                gradient(d, a, b, StoneTop, StoneBottom, k * 4.f);
                d->AddRect(a, b, StoneEdge, k * 4.f, 0, k);
            } else {
                d->AddRectFilled(a, b, IM_COL32(0, 0, 0, 110), k * 4.f);
                d->AddRect(a, b, IM_COL32(150, 136, 100, 90), k * 4.f, 0, k);
            }
            text(d, font, k * 10.f, {a.x + pad, a.y + pad * .75f}, own ? IM_COL32(58, 94, 176, 255) : theme_.title,
                 name);
            text(d, font, k * Small, {a.x + pad, a.y + pad * .75f + name_h}, own ? Ink : White, message, wrap);
            brackets(d, a, b, k, t);
        }
    }
    ImGui::SetCursorScreenPos({start.x, b.y + k * 4.f});
    ImGui::Dummy({0, 0});
}

}
