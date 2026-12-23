#pragma once
// The Hub drawn on the bottom screen of Ocarina of Time 3D and Majora's Mask
// 3D (one engine), in the look of Ocarina of Time 3D's own menus there: a dark carved background, the black plaque at
// the top that tells what the chosen item does, pale stone slabs for the
// rows, gold corner brackets on the chosen one, coloured stone tabs at the
// bottom (as Gear, Map and Items) and the red Back tab in the corner.
#include <modrelay/ui/game_style.hpp>
#include <imgui.h>

namespace zelda3ds::hub {

// The colours a game gives the look: the stone and the gold stay.
struct Theme {
    ImU32 ground, ground_low, carving;  // the background, top and bottom, and its vines
    ImU32 title, rule;                  // section titles, and the lines beside them
    ImU32 tabs[5][2];                   // the pages' tabs in order, top and bottom
};
// Ocarina of Time 3D's menus; Majora's Mask 3D's night violet and moon colours.
inline constexpr Theme Ocarina{IM_COL32(56, 48, 31, 255), IM_COL32(33, 29, 19, 255), IM_COL32(74, 64, 40, 255),
                               IM_COL32(236, 210, 136, 255), IM_COL32(160, 140, 92, 150),
                               // As Gear, Map and Items, then more.
                               {{IM_COL32(64, 156, 70, 255), IM_COL32(34, 108, 40, 255)},
                                {IM_COL32(168, 52, 50, 255), IM_COL32(118, 28, 28, 255)},
                                {IM_COL32(56, 90, 186, 255), IM_COL32(32, 56, 132, 255)},
                                {IM_COL32(170, 120, 60, 255), IM_COL32(120, 80, 34, 255)},
                                {IM_COL32(124, 70, 160, 255), IM_COL32(84, 44, 116, 255)}}};
inline constexpr Theme Majora{IM_COL32(46, 32, 66, 255), IM_COL32(22, 15, 34, 255), IM_COL32(80, 56, 104, 255),
                              IM_COL32(246, 212, 104, 255), IM_COL32(150, 118, 176, 150),
                              // Majora's violet, the Clock Town green, the moon's orange, the sky, the mask's red.
                              {{IM_COL32(146, 74, 182, 255), IM_COL32(94, 40, 130, 255)},
                               {IM_COL32(56, 152, 132, 255), IM_COL32(26, 104, 92, 255)},
                               {IM_COL32(218, 128, 54, 255), IM_COL32(158, 78, 24, 255)},
                               {IM_COL32(64, 104, 190, 255), IM_COL32(34, 62, 136, 255)},
                               {IM_COL32(184, 52, 74, 255), IM_COL32(124, 26, 44, 255)}}};

class Style final : public modrelay::ui::Style {
public:
    // Constant: the console runs no constructors of globals.
    constexpr explicit Style(const Theme& theme = Ocarina) : theme_(theme) {}
    // Manrope; loaded from the SDK on the first frame when null.
    ImFont* font = nullptr;

    void frame(modrelay::ui::Frame& frame) override;
    void section(const char* title) override;
    void end_section() override;
    void separator() override;
    bool begin_pages() override;
    bool page(const char* label) override;
    void end_page() override;
    void end_pages() override;
    bool begin_checklist(const char* title, int columns, char* search, size_t search_size) override;
    void checklist_item() override;
    bool check_tile(const char* label, bool* checked) override;
    void end_checklist_item() override;
    void end_checklist() override;
    bool toggle(const char* title, bool* value) override;
    modrelay::ui::SliderResult slider(const modrelay::ui::Slider& slider, mr_config_value* value) override;
    bool select(const char* title, const modrelay::ui::SelectOption* options, unsigned count, int32_t* value) override;
    bool input(const char* title, char* text, size_t size) override;
    bool button(const char* title) override;
    void readout(const char* title, mr_config_type type, const mr_config_value& value) override;
    bool readout_button(const char* title, mr_config_type type, const mr_config_value& value) override;
    void description(const char* text) override;
    void chat_line(const char* name, const char* text, bool own) override;

private:
    void load_fonts();
    // One row the width of the page, its label on the left: true when
    // pressed. A row that changes something is a stone slab, one that only
    // shows a value is sunk in the background. hot: hovered or chosen.
    bool row(const char* id, const char* label, bool* hot, bool interactive = true);
    // Where the value goes, on the right of the last row.
    ImVec4 value_case() const;

    Theme theme_;
    float k_ = 1;              // pixels per pixel of the 320x240 screen
    char description_[256] = {};
    char section_[96] = {};    // the last section's title
    bool reset_hint_ = false;  // the chosen row resets with Y
    // Nested pages: the bar is laid out before the pages' content.
    ImVec2 bar_{}, bar_cursor_{};
    float bar_x_ = 0, bar_start_ = 0;
    modrelay::ui::game_style::Pages pages_;
    int page_shown_ = 0;       // chosen before the tabs are touched
    bool bar_shown_ = false;
    int columns_ = 1;
    int chat_index_ = 0;       // chat lines drawn this frame
};

}
