/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <cstring>
#include <UiMontserrat24.h>
#include <UiMontserrat28.h>
#include <mooncake_ui/render/canvas.h>

namespace view {

inline constexpr int TunerMaxTunings      = 12;
inline constexpr int TunerSceneCommands   = 48;

struct TunerScene {
    bool choosing           = true;
    const char* const* names = nullptr;
    int tuning_count        = 0;
    int tuning_index        = 0;

    char title[24]   = "Tuning";
    char note[12]    = "--";
    char cents[48]   = "play a string";
    char notes[6][8] = {};
    int active_string = -1;
    float needle_frac = 0.0f;
    bool in_tune      = false;
};

inline void draw_tuner_scene(mcui::render::Canvas& canvas, const mcui::render::Rect& screen,
                             const TunerScene& scene, float list_scroll)
{
    using namespace mcui::render;

    constexpr auto Bg         = Color::FromHex(0x000000);
    constexpr auto White      = Color::FromHex(0xffffff);
    constexpr auto Dim        = Color::FromHex(0x96969b);
    constexpr auto Dimmer     = Color::FromHex(0x6e6e73);
    constexpr auto BarColor   = Color::FromHex(0x46464b);
    constexpr auto NeedleIdle = Color::FromHex(0x78787d);
    constexpr auto Green      = Color::FromHex(0x50e678);
    constexpr auto Amber      = Color::FromHex(0xe6be5a);
    constexpr auto Orange     = Color::FromHex(0xeba046);
    constexpr auto RowBg      = Color::FromHex(0x2e343a);
    constexpr auto RowBorder  = Color::FromHex(0x5ad1a0);

    const int cx = screen.x + screen.width / 2;
    const int cy = screen.y + screen.height / 2;

    canvas.FillRect(1, screen, Bg);

    const auto centered_text = [&](uint32_t id, int center_x, int top_y, const char* str,
                                   const BitmapFont& font, Color color) {
        const auto size = font.MeasureText(str, std::strlen(str));
        canvas.Text(id, {int16_t(center_x - size.width / 2), int16_t(top_y)}, str, font, color);
    };

    if (scene.choosing) {
        centered_text(2, cx, 60, "Tuning", UiMontserrat28, White);

        // Scrollable list of tunings.
        constexpr int ListX = 98, ListY = 110, ListW = 270, ListH = 300;
        constexpr int RowH = 52, RowPitch = 56;
        canvas.PushClip({ListX, ListY, ListW, ListH});
        const int scroll = int(list_scroll + 0.5f);
        for (int i = 0; i < scene.tuning_count && i < TunerMaxTunings; ++i) {
            const int y = ListY + i * RowPitch - scroll;
            if (y + RowH <= ListY || y >= ListY + ListH) {
                continue;
            }
            const bool selected = i == scene.tuning_index;
            canvas.RoundRect(20 + i, {ListX + 4, int16_t(y), ListW - 8, RowH}, RowH / 2, RowBg,
                             selected ? 2 : 0, selected ? RowBorder : Color{});
            centered_text(40 + i, cx, y + RowH / 2 - UiMontserrat24.line_height / 2,
                          scene.names != nullptr ? scene.names[i] : "", UiMontserrat24, White);
        }
        canvas.PopClip();
        return;
    }

    centered_text(2, cx, 72, scene.title, UiMontserrat24, Dim);
    centered_text(3, cx, cy - 50 - UiMontserrat28.line_height / 2, scene.note, UiMontserrat28,
                  scene.in_tune ? Green : White);

    // Centre mark and moving needle.
    canvas.RoundRect(4, {int16_t(cx - 2), int16_t(cy + 40 - 20), 4, 40}, 2, BarColor);
    const float frac = scene.needle_frac < -1.0f ? -1.0f : (scene.needle_frac > 1.0f ? 1.0f : scene.needle_frac);
    const int needle_x = cx + int(frac * 170.0f);
    canvas.RoundRect(5, {int16_t(needle_x - 5), int16_t(cy + 40 - 15), 10, 30}, 5,
                     scene.in_tune ? Green : Orange);

    centered_text(6, cx, cy + 82 - UiMontserrat24.line_height / 2, scene.cents, UiMontserrat24,
                  scene.in_tune ? Green : Amber);
    if (scene.notes[0][0] != 0) {
        constexpr int gap = 8;
        int total = 0;
        int widths[6] = {};
        for (int i = 0; i < 6; ++i) {
            widths[i] = UiMontserrat24.MeasureText(scene.notes[i], std::strlen(scene.notes[i])).width;
            total += widths[i] + (i ? gap : 0);
        }
        int x = cx - total / 2;
        const int top = cy + 118 - UiMontserrat24.line_height / 2;
        for (int i = 0; i < 6; ++i) {
            const bool active = i == scene.active_string;
            canvas.Text(7 + i, {int16_t(x), int16_t(top)}, scene.notes[i], UiMontserrat24,
                        active ? White : Dimmer);
            x += widths[i] + gap;
        }
    }
}

}  // namespace view
