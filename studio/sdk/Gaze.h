#ifndef GAZE_PLUGIN_H
#define GAZE_PLUGIN_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#if defined(_WIN32) && defined(GAZE_HOST)
#define GAZE_EXPORT
#elif defined(_WIN32)
#define GAZE_EXPORT __declspec(dllexport)
#else
#define GAZE_EXPORT __attribute__((visibility("default")))
#endif
#define GAZE_ABI 1u
/* All pointers are borrowed and are valid only during the call. */
typedef struct GazeFrame {
    uint32_t size;
    float seconds, delta, duration;
    float eye[3], target[3], fov;
    float exposure, saturation, warmth, bloom, focus, blur, bars, fade;
    float strength;
    void *user;
    void (*log)(void *user, const char *message);
    int (*move)(void *user, int actor, float x, float y, float z);
} GazeFrame;
typedef struct GazePlugin {
    uint32_t abi, size;
    const char *name;
    const char *description;
    void (*start)(void);
    void (*event)(const char *name, float time);
    void (*frame)(GazeFrame *frame);
    void (*stop)(void);
} GazePlugin;
typedef const GazePlugin *(*GazeEntry)(uint32_t version);
GAZE_EXPORT const GazePlugin *gaze_plugin(uint32_t version);
#ifdef __cplusplus
}
#endif
#endif
