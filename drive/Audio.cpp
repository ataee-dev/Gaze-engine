#if defined(_WIN32) && !defined(NOMINMAX)
#define NOMINMAX
#endif
#include "Audio.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#define MA_NO_ENGINE
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_GENERATION
#define MA_NO_FLAC
#define MA_NO_MP3
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

namespace pass {
constexpr unsigned rate = 48000;
struct Sound::Output {
    ma_device audio;
};
Sound::Sound() = default;
Sound::~Sound() {
    if (device)
        ma_device_uninit(&device->audio);
}
void Sound::start() {
    auto cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 1;
    cfg.sampleRate = rate;
    cfg.pUserData = this;
    cfg.dataCallback = [](ma_device *d, void *out, const void *, ma_uint32 count) {
        static_cast<Sound *>(d->pUserData)->render(static_cast<float *>(out), count);
    };
    device = std::make_unique<Output>();
    if (ma_device_init(nullptr, &cfg, &device->audio) != MA_SUCCESS) {
        device.reset();
        std::cerr << "Audio unavailable\n";
    } else if (ma_device_start(&device->audio) != MA_SUCCESS)
        std::cerr << "Cannot start audio\n";
}
void Sound::update(const Race &r, bool quiet) {
    auto &c = r.car;
    int gear = 1 + int(c.speed / 10);
    pitch = 28 + 1.35f * c.speed + 6.6f * (c.speed - (gear - 1) * 10);
    load = c.throttle;
    road = std::min(1.f, c.speed / 38) * (1 + .53f * r.weather.wet);
    rain = r.weather.rain;
    contact = c.impact;
    slip = c.slip * (1 - r.weather.cover * .71f);
    gain = quiet ? 0.f : 1.f;
}
void Sound::render(float *out, unsigned count) {
    // Smooth frame-rate control inputs on the audio thread.
    const float hz = pitch, gas = load, skid = slip, wind = road, drops = rain, impact = contact,
                level = gain;
    constexpr float tau = 6.2831853f;
    for (unsigned i = 0; i < count; i++) {
        seed = 1664525u * seed + 1013904223u;
        float noise = float(seed >> 8) / 8388608.f - 1;
        air += (noise - air) * .21f;
        growl += (noise - growl) * .021f;
        frequency += (hz - frequency) * .00047f;
        power += (gas - power) * .00059f;
        volume += (level - volume) * .003f;
        phase += tau * frequency / rate;
        if (phase > tau)
            phase -= tau;
        squeal += tau * (850.f + 63.f * std::sin(phase) + 500.f * growl) / rate;
        if (squeal > tau)
            squeal -= tau;
        float motor = .87f * std::sin(phase) + .47f * std::sin(phase * 2 + .81f) +
                      .91f * std::sin(phase * 3) + .33f * std::sin(phase * 6 + .14f) +
                      .23f * std::sin(phase * 9);
        float exhaust = motor * (.059f + .125f * power) * (1 + growl * .58f);
        float tire = skid * (.12f * std::sin(squeal) + air * .16f) + wind * (.16f * air + .31f * growl);
        float weather = drops * (noise * .048f + air * .092f);
        out[i] = volume * std::tanh(exhaust + tire + weather + impact * (growl * 6 + noise * .32f));
    }
}
void Sound::record(Race &race, bool demo, const std::filesystem::path &file, int frames, int fps) {
    auto format = ma_encoder_config_init(ma_encoding_format_wav, ma_format_s16, 1, rate);
    ma_encoder encoder;
    if (std::filesystem::exists(file) ||
        ma_encoder_init_file(file.string().c_str(), &format, &encoder) != MA_SUCCESS)
        throw std::runtime_error("Choose a new WAV path");
    std::array<float, rate / 120> wave;
    std::array<ma_int16, rate / 120> pcm;
    int remaining = int(static_cast<long long>(frames) * rate / fps);
    while (remaining > 0) {
        int n = std::min(remaining, int(wave.size()));
        update(race);
        render(wave.data(), n);
        for (int i = 0; i < n; ++i)
            pcm[i] = ma_int16(wave[i] * 30000);
        ma_uint64 written = 0;
        if (ma_encoder_write_pcm_frames(&encoder, pcm.data(), n, &written) != MA_SUCCESS ||
            written != unsigned(n)) {
            ma_encoder_uninit(&encoder);
            throw std::runtime_error("WAV write failed");
        }
        remaining -= n;
        race.step(demo ? race.assist() : Input{});
    }
    ma_encoder_uninit(&encoder);
}
} // namespace pass
