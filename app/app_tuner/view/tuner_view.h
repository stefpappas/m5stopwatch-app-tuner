/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "tuner_scene.h"
#include <array>
#include <cstdint>
#include <mooncake_ui/core/animator.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <vector>

namespace view {

enum TunerAction : int {
    kTunerNone   = -1,
    kTunerBack   = 200,
    kTunerRowBase = 300,
};

class TunerView {
public:
    TunerView();

    /** @brief push UI state, poll touch/scroll; returns an action (or kTunerNone) */
    int update(const TunerScene& scene);

private:
    static constexpr int16_t StripRows = 16;

    void render(const TunerScene& scene);
    int row_at(int x, int y, float scroll) const;

    bool _touch_down     = false;
    bool _touch_list     = false;
    bool _drag_moved     = false;
    int _touch_start_x   = 0;
    int _touch_start_y   = 0;
    int _touch_last_y    = 0;
    uint32_t _touch_motion_at = 0;
    float _scroll_velocity = 0.0f;
    mcui::core::ScrollState _list_scroll;
    int _pending_action  = kTunerNone;
    bool _drawn_valid    = false;
    TunerScene _drawn{};
    float _drawn_scroll  = 0.0f;

    const mcui::render::DisplayCaps _caps;
    std::vector<uint16_t> _strip;
    std::array<mcui::render::DrawCmd, TunerSceneCommands> _commands{};
    std::array<mcui::render::DrawCmd, TunerSceneCommands> _previous{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
};

}  // namespace view
