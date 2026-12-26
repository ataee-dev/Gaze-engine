#include "Display.hpp"
#include <iomanip>

// Deliberate synchronization for reproducible wall times. No swap or image encoding.
int main(int argc, char **argv) try {
    Settings options;
    options.quality = qualityIndex(argc > 1 ? argv[1] : "high");
    int n = argc > 2 ? std::stoi(argv[2]) : 20;
    if (n < 3 || n > 10000)
        throw std::runtime_error("Expected 3..10000 frames");
    Display display;
    display.start(640, 360, true);
    auto renderer = createOpenGL(Map("assets/Solis.glb"), options);
    Camera camera{{0, 2.1, 18}, {-1, 3.55, -10}, 44};
    std::cout << "frame,cpu_submission_ms,gpu_delayed_ms,wall_ms,draws,triangles\n";
    for (int i = 0; i <= n; ++i) {
        auto begin = std::chrono::steady_clock::now();
        auto stats = renderer->draw(camera, 640, 360, i / 60.f);
        glFinish();
        auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        std::cout << i << ',' << stats.cpuMs << ',' << stats.gpuMs << ',' << ms << ',' << stats.draws << ','
                  << stats.triangles << std::endl;
    }
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
