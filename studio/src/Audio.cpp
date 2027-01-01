// miniaudio pulls in the Windows SDK. Keep min/max macros out of the mixer.
#if defined(_WIN32) && !defined(NOMINMAX)
#define NOMINMAX
#endif
#include <algorithm>
#include <cmath>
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
    EffectsMixer mixer;
    bool started = false;
    static void mix(ma_device *d, void *output, const void *, ma_uint32 n) {
        auto &self = *static_cast<Impl *>(d->pUserData);
        auto *samples = static_cast<float *>(output);
        std::lock_guard lock(self.guard);
        self.mixer.render(samples, n);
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
    if (f.sounds.empty() && !f.usesLayers && !output)
        return;
    if (!output)
        output = std::make_unique<Impl>();
    if (!output->started)
        return;
    std::lock_guard lock(output->guard);
    output->mixer.submit(f);
}
void EffectsMixer::render(float *samples, unsigned n) {
    std::fill(samples, samples + 2 * n, 0.f);

    if (ambient) for (unsigned i=0;i<n;++i) {
        float left=0,right=0,sendL=0,sendR=0;
        for(auto &o:oscillators) {
            const auto &l=o.target;
            if(l.volume==0 && o.gain<.00001f)continue;
            if(o.hz==0)o.hz=l.hz;
            o.hz+=(l.hz-o.hz)*.0015f;
            o.gain+=(l.volume-o.gain)*.002f;
            o.pan+=(l.pan-o.pan)*.002f;
            o.phase+=o.hz*.000130899694f;
            if(o.phase>6.2831853f)o.phase-=6.2831853f;
            random=random*1664525u+1013904223u;
            float grain=float(random>>8)/8388608.f-1.f;
            float source=std::sin(o.phase)*(1-l.noise)+grain*l.noise;
            // One-pole low pass, with separate delay lines for early room reflections.
            float k=.000130899694f*l.cutoff;
            o.low+=(source-o.low)*(k/(1+k));
            float v=.36f*o.low*o.gain;
            float a=v*(1-o.pan),b=v*(1+o.pan);
            left+=a;right+=b;
            sendL+=a*l.wet;sendR+=b*l.wet;
        }
        float dl=reflectionsL[(index+4096-1987)%4096],dr=reflectionsR[(index+4096-3067)%4096];
        reflectionsL[index]=sendL+.46f*dr;
        reflectionsR[index]=sendR+.49f*dl;
        samples[i*2]=left+.42f*dl;
        samples[i*2+1]=right+.42f*dr;
        index=(index+1)%4096;
    }
    for (auto &v : voices) {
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

void EffectsMixer::submit(const Frame &f) {
    ambient=ambient || f.usesLayers;
    if(ambient)for(size_t i=0;i<oscillators.size();++i)oscillators[i].target=f.layers[i];
    for (auto &sound : f.sounds) {
        auto offset = sound.position - f.camera.eye;
        float distance = glm::length(offset);
        auto right = glm::normalize(glm::cross(f.camera.target - f.camera.eye, V(0, 1, 0)));
        float pan = glm::dot(right, offset) / std::max(.01f, distance);
        float gain = .32f * sound.volume / (1.f + .04f * distance * distance);
        auto &voice = voices[cursor++ % 32];
        voice = {0, 0, gain * std::sqrt(std::max(0.f, 1 - pan)), gain * std::sqrt(std::max(0.f, 1 + pan)),
                 sound};
    }
}
} // namespace gaze
