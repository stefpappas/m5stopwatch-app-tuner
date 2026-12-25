/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "view/tuner_view.h"
#include <apps/common/key_manager/key_manager.h>
#include <mooncake.h>
#include <memory>
#include <string>
#include <vector>

/**
 * Tuner - a chromatic guitar tuner with drop tunings, using the watch's microphone.
 * Pitch is found by autocorrelation with parabolic interpolation.
 */
class AppTuner : public mooncake::AppAbility {
public:
    AppTuner();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Stage {
        Choosing,
        Tuning,
    };

    void show_choices();
    void show_tuner();
    void update_readout(float freq, float rms);
    void set_tuning(int index);
    void refresh_scene();

    Stage _stage       = Stage::Choosing;
    int _tuning_index  = 1;  // Drop D by default
    std::vector<int16_t> _samples;

    std::unique_ptr<input::KeyManager> _key_manager;
    std::unique_ptr<view::TunerView> _view;
    view::TunerScene _scene;

    std::string _last_note;
    std::string _last_cents;
    std::string _last_strings;

    float _smooth        = 0.0f;
    int _smooth_string   = -1;
    bool _have_smooth    = false;

    std::vector<float> _work;
    std::vector<float> _corr;
};
