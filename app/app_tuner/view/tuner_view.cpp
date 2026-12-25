/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "tuner_view.h"
#include <hal/hal.h>
#include <algorithm>
#include <cmath>

namespace {

constexpr auto BackgroundColor = mcui::render::Color::FromHex(0x000000);
constexpr int ListX = 98, ListY = 110, ListW = 270, ListH = 300;
constexpr int RowH = 52, RowPitch = 56;
constexpr int MaxScroll = 9 * RowPitch - 4 - ListH;
constexpr mcui::core::ScrollConfig ScrollCfg{.deceleration = 6.0f, .max_overscroll = 36.0f};

bool same_scene(const view::TunerScene& a, const view::TunerScene& b, float scroll_a, float scroll_b)
{
    if (a.choosing != b.choosing || a.tuning_count != b.tuning_count ||
        a.tuning_index != b.tuning_index) {
        return false;
    }
    if (a.choosing && std::fabs(scroll_a - scroll_b) >= 0.5f) {
        return false;
    }
    if (a.choosing != b.choosing) return false;
    if (std::strcmp(a.title, b.title) != 0 || std::strcmp(a.note, b.note) != 0 ||
        std::strcmp(a.cents, b.cents) != 0 || a.active_string != b.active_string ||
        a.needle_frac != b.needle_frac || a.in_tune != b.in_tune) {
        return false;
    }
    for (int i = 0; i < 6; ++i) {
        if (std::strcmp(a.notes[i], b.notes[i]) != 0) return false;
    }
    return true;
}

}  // namespace

namespace view {

TunerView::TunerView()
    : _caps(GetHAL().getMooncakeDisplay().Caps()),
      _strip(_caps.width * StripRows),
      _list(_commands.data(), _commands.size()),
      _compositor(GetHAL().getMooncakeDisplay(), _rasterizer,
                  {.mode              = mcui::render::RenderMode::kPartialStrip,
                   .primary_surface   = {_strip.data(), _caps.width, StripRows, _caps.width, _caps.format},
                   .prev_cmd_storage  = _previous.data(),
                   .prev_cmd_capacity = _previous.size(),
                   .clear_color       = BackgroundColor})
{
    _list_scroll.SetRange(0, MaxScroll);
}

int TunerView::row_at(int x, int y, float scroll) const
{
    if (x < ListX || x >= ListX + ListW || y < ListY || y >= ListY + ListH) {
        return -1;
    }
    const int content_y = int(y - ListY + scroll + 0.5f);
    if (content_y < 0) {
        return -1;
    }
    const int row = content_y / RowPitch;
    if (content_y % RowPitch >= RowH) {
        return -1;
    }
    return row;
}

int TunerView::update(const TunerScene& scene)
{
    if (GetHAL().refreshMooncakeFrameIfNeeded(_compositor)) {
        _touch_down  = false;
        _touch_list  = false;
        _drawn_valid = false;
    }

    const mcui::render::Rect screen{0, 0, _caps.width, _caps.height};
    const uint32_t now = GetHAL().millis();
    const auto touch   = GetHAL().getTouchPoint();
    const bool down =
        touch.num > 0 && screen.Contains({int16_t(touch.x), int16_t(touch.y), 1, 1});

    if (scene.choosing) {
        if (down && !_touch_down) {
            _touch_list = (touch.x >= ListX && touch.x < ListX + ListW && touch.y >= ListY &&
                           touch.y < ListY + ListH);
            if (_touch_list) {
                _touch_start_x = touch.x;
                _touch_start_y = touch.y;
                _touch_last_y  = touch.y;
                _drag_moved    = false;
                _scroll_velocity = 0.0f;
                _touch_motion_at = now;
                _list_scroll.BeginDrag();
            }
        } else if (down && _touch_list) {
            if (touch.y != _touch_last_y) {
                const int delta = _touch_last_y - touch.y;
                _touch_last_y   = touch.y;
                if (std::abs(touch.y - _touch_start_y) > 6) {
                    _drag_moved = true;
                }
                const bool overscrolling =
                    (_list_scroll.offset <= 0 && delta < 0) ||
                    (_list_scroll.offset >= _list_scroll.max_offset && delta > 0);
                _list_scroll.DragBy(overscrolling ? delta * 0.5f : float(delta), ScrollCfg);
                const auto elapsed = std::max<uint32_t>(1, now - _touch_motion_at);
                _scroll_velocity   = std::clamp(delta * 1000.0f / elapsed, -1500.0f, 1500.0f);
                _touch_motion_at   = now;
            }
        } else if (!down && _touch_down) {
            if (_touch_list) {
                if (!_drag_moved) {
                    const int row = row_at(_touch_start_x, _touch_start_y, _list_scroll.offset);
                    if (row >= 0 && row < scene.tuning_count) {
                        _pending_action = kTunerRowBase + row;
                    }
                }
                _list_scroll.EndDrag(_drag_moved ? 0.0f : 0.0f);
                _touch_list = false;
            }
        }
        _list_scroll.Step(16, ScrollCfg);
    } else {
        if (down && !_touch_down) {
            // Tapping near the top returns to the tuning list.
            if (touch.y < 150) {
                _pending_action = kTunerBack;
            }
        }
        _touch_list = false;
    }
    _touch_down = down;

    const float scroll = _list_scroll.offset;
    if (!_drawn_valid || !same_scene(scene, _drawn, scroll, _drawn_scroll)) {
        render(scene);
        _drawn        = scene;
        _drawn_scroll = scroll;
        _drawn_valid  = true;
    }

    const int action = _pending_action;
    _pending_action  = kTunerNone;
    return action;
}

void TunerView::render(const TunerScene& scene)
{
    const mcui::render::Rect screen{0, 0, _caps.width, _caps.height};
    _list.Clear();
    mcui::render::Canvas canvas(_list, screen);
    draw_tuner_scene(canvas, screen, scene, _list_scroll.offset);
    _compositor.RenderFrame(_list);
}

}  // namespace view
