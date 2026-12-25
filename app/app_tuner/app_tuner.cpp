/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_tuner.h"

#include <icon_tuner.h>
#include <hal/hal.h>
#include <mooncake.h>
#include <mooncake_log.h>

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace mooncake;

namespace {

constexpr int   k_record_ms   = 150;
constexpr float k_min_freq    = 55.0f;
constexpr float k_max_freq    = 380.0f;
constexpr float k_in_tune     = 5.0f;
constexpr float k_silence_rms = 200.0f;

const char* const k_names[12] = {"C", "C#", "D", "D#", "E", "F",
                                 "F#", "G", "G#", "A", "A#", "B"};

struct Tuning {
    const char* name;
    int midi[6];
};

constexpr Tuning k_tunings[] = {
    {"Standard E", {40, 45, 50, 55, 59, 64}},
    {"Drop D", {38, 45, 50, 55, 59, 64}},
    {"Drop C#", {37, 44, 49, 54, 58, 63}},
    {"Drop C", {36, 43, 48, 53, 57, 62}},
    {"Drop B", {35, 42, 47, 52, 56, 61}},
    {"Drop A", {33, 40, 45, 50, 54, 59}},
    {"DADGAD", {38, 45, 50, 55, 57, 62}},
    {"Open G", {38, 43, 50, 55, 59, 62}},
    {"Half step down", {39, 44, 49, 54, 58, 63}},
};
constexpr int k_tuning_count = sizeof(k_tunings) / sizeof(k_tunings[0]);

const char* const k_tuning_names[k_tuning_count] = {
    "Standard E", "Drop D", "Drop C#", "Drop C", "Drop B",
    "Drop A",     "DADGAD", "Open G",  "Half step down",
};

float midi_to_freq(int midi)
{
    return 440.0f * powf(2.0f, (midi - 69) / 12.0f);
}

std::string note_label(int midi)
{
    char buf[16];
    snprintf(buf, sizeof(buf), "%s%d", k_names[midi % 12], midi / 12 - 1);
    return std::string(buf);
}

float cents_between(float freq, float target)
{
    return 1200.0f * log2f(freq / target);
}

float rms_of(const std::vector<int16_t>& x)
{
    if (x.empty()) {
        return 0.0f;
    }
    double sum = 0;
    for (int16_t v : x) {
        sum += static_cast<double>(v) * v;
    }
    return static_cast<float>(sqrt(sum / x.size()));
}

float detect_pitch(const std::vector<int16_t>& raw, int sample_rate, std::vector<float>& work,
                   std::vector<float>& corr)
{
    const int n = static_cast<int>(raw.size());
    if (n < 1024) {
        return 0.0f;
    }

    double mean = 0;
    for (int16_t v : raw) {
        mean += v;
    }
    mean /= n;

    work.resize(n);
    for (int i = 0; i < n; ++i) {
        work[i] = static_cast<float>(raw[i] - mean);
    }
    const std::vector<float>& x = work;

    const int lag_min = static_cast<int>(sample_rate / k_max_freq);
    const int lag_max = static_cast<int>(sample_rate / k_min_freq);
    if (lag_max + 2 >= n) {
        return 0.0f;
    }

    float r0 = 0;
    for (int i = 0; i < n; ++i) {
        r0 += x[i] * x[i];
    }
    if (r0 <= 0) {
        return 0.0f;
    }

    corr.assign(lag_max + 2, 0.0f);
    std::vector<float>& r = corr;
    for (int lag = lag_min; lag <= lag_max; ++lag) {
        float s = 0;
        for (int i = 0; i + lag < n; ++i) {
            s += x[i] * x[i + lag];
        }
        r[lag] = s / r0;
    }

    float best     = 0;
    int best_lag   = 0;
    for (int lag = lag_min; lag <= lag_max; ++lag) {
        if (r[lag] > best) {
            best     = r[lag];
            best_lag = lag;
        }
    }
    if (best < 0.30f || best_lag <= lag_min) {
        return 0.0f;
    }

    const float threshold = best * 0.9f;
    int lag               = lag_min + 1;
    for (; lag <= best_lag; ++lag) {
        if (r[lag] >= threshold && r[lag] > r[lag - 1] && r[lag] >= r[lag + 1]) {
            break;
        }
    }
    if (lag > best_lag) {
        lag = best_lag;
    }

    const float denom = r[lag - 1] - 2.0f * r[lag] + r[lag + 1];
    const float shift = (fabsf(denom) > 1e-9f) ? 0.5f * (r[lag - 1] - r[lag + 1]) / denom : 0.0f;
    const float period = lag + shift;
    if (period <= 1.0f) {
        return 0.0f;
    }
    return sample_rate / period;
}

}  // namespace

AppTuner::AppTuner()
{
    setAppInfo().name = "Tuner";
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_tuner);
}

void AppTuner::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppTuner::refresh_scene()
{
    _scene.choosing     = _stage == Stage::Choosing;
    _scene.names        = k_tuning_names;
    _scene.tuning_count = k_tuning_count;
    _scene.tuning_index = _tuning_index;
    std::snprintf(_scene.title, sizeof(_scene.title), "%.23s", k_tunings[_tuning_index].name);
}

void AppTuner::show_choices()
{
    _stage = Stage::Choosing;
    refresh_scene();
}

void AppTuner::show_tuner()
{
    _stage = Stage::Tuning;
    refresh_scene();

    for (int i = 0; i < 6; ++i) {
        const std::string n = note_label(k_tunings[_tuning_index].midi[i]);
        std::snprintf(_scene.notes[i], sizeof(_scene.notes[i]), "%.7s", n.c_str());
    }
    _scene.active_string = -1;
    std::snprintf(_scene.note, sizeof(_scene.note), "--");
    std::snprintf(_scene.cents, sizeof(_scene.cents), "play a string");
    _scene.needle_frac = 0.0f;
    _scene.in_tune     = false;
    _last_note.clear();
    _last_cents.clear();
    _have_smooth  = false;
    _smooth_string = -1;

    mclog::tagInfo(getAppInfo().name, "tuning screen: {}", k_tunings[_tuning_index].name);
}

void AppTuner::set_tuning(int index)
{
    if (index < 0 || index >= k_tuning_count) {
        return;
    }
    _tuning_index = index;
    mclog::tagInfo(getAppInfo().name, "tuning: {}", k_tunings[_tuning_index].name);
    show_tuner();
}

void AppTuner::update_readout(float freq, float rms)
{
    if (freq <= 0.0f) {
        if (_last_note != "--") {
            _last_note = "--";
            std::snprintf(_scene.note, sizeof(_scene.note), "--");
            std::snprintf(_scene.cents, sizeof(_scene.cents), "%s",
                          rms >= k_silence_rms ? "listening..." : "play a string");
            _scene.in_tune     = false;
            _scene.needle_frac = 0.0f;
            _scene.active_string = -1;
            _last_cents.clear();
        }
        return;
    }

    const Tuning& tuning = k_tunings[_tuning_index];
    int best_i           = 0;
    float best_cents     = 1e9f;
    for (int i = 0; i < 6; ++i) {
        const float c = cents_between(freq, midi_to_freq(tuning.midi[i]));
        if (fabsf(c) < fabsf(best_cents)) {
            best_cents = c;
            best_i     = i;
        }
    }

    if (!_have_smooth || best_i != _smooth_string) {
        _smooth        = freq;
        _smooth_string = best_i;
        _have_smooth   = true;
    } else {
        _smooth = _smooth * 0.55f + freq * 0.45f;
    }
    freq = _smooth;

    best_cents = cents_between(freq, midi_to_freq(tuning.midi[best_i]));

    const bool in_tune = fabsf(best_cents) <= k_in_tune;
    const std::string want = note_label(tuning.midi[best_i]);
    if (_last_note != want) {
        _last_note = want;
        std::snprintf(_scene.note, sizeof(_scene.note), "%.11s", want.c_str());
    }
    _scene.in_tune = in_tune;

    char line[64];
    if (in_tune) {
        snprintf(line, sizeof(line), "in tune  (%.1f Hz)", freq);
    } else {
        snprintf(line, sizeof(line), "%+.0f cents   %.1f Hz", best_cents, freq);
    }
    if (_last_cents != line) {
        _last_cents = line;
        std::snprintf(_scene.cents, sizeof(_scene.cents), "%.47s", line);
    }

    float frac = best_cents / 50.0f;
    if (frac > 1.0f) frac = 1.0f;
    if (frac < -1.0f) frac = -1.0f;
    _scene.needle_frac = frac;

    if (_scene.active_string != best_i) {
        _scene.active_string = best_i;
    }
}

void AppTuner::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");
    _key_manager = std::make_unique<input::KeyManager>();
    _view        = std::make_unique<view::TunerView>();
    _scene       = {};
    show_choices();
}

void AppTuner::onRunning()
{
    const auto event = _key_manager ? _key_manager->update() : input::KeyEvent::None;
    if (event == input::KeyEvent::GoHome) {
        close();
        return;
    }

    if (!_view) {
        return;
    }

    const int action = _view->update(_scene);
    if (action >= view::kTunerRowBase) {
        set_tuning(action - view::kTunerRowBase);
    } else if (action == view::kTunerBack) {
        show_choices();
    }

    if (_stage == Stage::Choosing) {
        return;
    }

    if (event == input::KeyEvent::GoNext) {
        set_tuning((_tuning_index + 1) % k_tuning_count);
        return;
    }
    if (event == input::KeyEvent::GoPrevious) {
        set_tuning((_tuning_index + k_tuning_count - 1) % k_tuning_count);
        return;
    }

    const int rate = GetHAL().getAudioSampleRate() > 0 ? GetHAL().getAudioSampleRate() : 44100;
    GetHAL().audioRecord(_samples, k_record_ms, 30.0f);
    const float rms  = rms_of(_samples);
    const float freq = detect_pitch(_samples, rate, _work, _corr);
    update_readout(freq, rms);
}

void AppTuner::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    _key_manager.reset();
    _view.reset();
}
