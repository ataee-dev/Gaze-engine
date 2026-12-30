#include "Controls.hpp"
#include <mutex>
#define MA_NO_ENGINE
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_GENERATION
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
namespace gaze {
struct AudioOutput::Impl {
    ma_device device{};
    std::mutex guard;
    struct Voice {
        float age = 0, phase = 0, left = 0, right = 0;
        EffectSound sound;
    };
    Voice voices[32]{};
    unsigned cursor = 0;
    bool started = false;
    static void mix(ma_device *d, void *output, const void *, ma_uint32 n) {
        auto &self = *static_cast<Impl *>(d->pUserData);
        auto *samples = static_cast<float *>(output);
        std::fill(samples, samples + 2 * n, 0.f);
        std::lock_guard lock(self.guard);
        for (auto &v : self.voices) {
            for (unsigned i = 0; i < n && v.age < v.sound.seconds; i++) {
                float envelope = 1 - v.age / v.sound.seconds;
                float sample = std::sin(v.phase) * envelope * std::min(v.age * 300, 1.f);
                v.phase += 6.283185f * v.sound.hz * (.55f + .45f * envelope) / 48000.f;
                v.age += 1.f / 48000;
                samples[2 * i] += sample * v.left;
                samples[2 * i + 1] += sample * v.right;
            }
        }
        for (unsigned i = 0; i < 2 * n; i++)
            samples[i] = std::clamp(samples[i], -1.f, 1.f);
    }
    Impl() {
        auto cfg = ma_device_config_init(ma_device_type_playback);
        cfg.playback.format = ma_format_f32;
        cfg.playback.channels = 2;
        cfg.sampleRate = 48000;
        cfg.dataCallback = mix;
        cfg.pUserData = this;
        if (ma_device_init(nullptr, &cfg, &device) != MA_SUCCESS)
            return;
        started = ma_device_start(&device) == MA_SUCCESS;
        if (!started)
            ma_device_uninit(&device);
    }
    ~Impl() {
        if (started)
            ma_device_uninit(&device);
    }
};
AudioOutput::AudioOutput() = default;
AudioOutput::~AudioOutput() = default;
void AudioOutput::play(const Frame &f) {
    if (f.sounds.empty())
        return;
    if (!output)
        output = std::make_unique<Impl>();
    if (!output->started)
        return;
    std::lock_guard lock(output->guard);
    for (auto &sound : f.sounds) {
        auto offset = sound.position - f.camera.eye;
        float distance = glm::length(offset);
        auto right = glm::normalize(glm::cross(f.camera.target - f.camera.eye, V(0, 1, 0)));
        float pan = glm::dot(right, offset) / std::max(.01f, distance);
        float gain = .32f * sound.volume / (1.f + .04f * distance * distance);
        auto &voice = output->voices[output->cursor++ % 32];
        voice = {0, 0, gain * std::sqrt(std::max(0.f, 1 - pan)), gain * std::sqrt(std::max(0.f, 1 + pan)),
                 sound};
    }
}
} // namespace gaze
