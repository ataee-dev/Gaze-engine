#include "Display.hpp"
int main(int argc, char **argv) try {
    Settings options;
    int w = 1280, h = 720, index = 0;
    fs::path file;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        auto next = [&]() {
            if (++i >= argc)
                throw std::runtime_error("Missing argument");
            return argv[i];
        };
        if (arg == "--quality") options.quality=qualityIndex(next());
        else if (arg == "--capture")
            file = fs::absolute(next());
        else if (arg == "--size") {
            w = std::stoi(next());
            h = std::stoi(next());
        } else if (arg == "--view")
            index = std::stoi(next()) - 1;
        else if (arg == "--balanced")
            options.balanced = true;
        else if (arg == "--unculled")
            options.cull = false;
        else
            throw std::runtime_error("Unknown option " + arg);
    }
    if (w < 64 || h < 64 || w > 8192 || h > 8192 || index < 0 || index >= 3)
        throw std::runtime_error("Use sizes 64..8192, views 1..3");
    if (!fs::exists("assets/Solis.glb"))
        fs::current_path(fs::absolute(argv[0]).parent_path());
    const std::array<Camera, 3> views{{{{0, 2.1, 18}, {-1, 3.55, -10}, 44},
                                       {{-8, 2.3, 6}, {5.4, 3.63, -10}, 39},
                                       {{-6, 9, 25}, {-.5, 4.2, -13}, 42}}};
    Camera camera = views[index];
    Display display;
    display.start(w, h, !file.empty());
    auto renderer = createOpenGL(Map("assets/Solis.glb"), options);
    if (!file.empty()) {
        auto start = std::chrono::steady_clock::now();
        auto stats = renderer->draw(camera, w, h, 0.f);
        glFinish();
        std::cout << "Main pass: " << stats.draws << " draws, " << stats.instances << "/" << stats.submitted
                  << " instances, " << stats.triangles << " triangles. All passes (cold): "
                  << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()
                  << " s\n";
        renderer->save(file);
        std::cout << "Saved " << file << '\n';
        return 0;
    }
    auto win = display.win;
    glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    double x, y;
    glfwGetCursorPos(win, &x, &y);
    auto prev = glfwGetTime();
    bool snap = false;
    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();
        glfwGetFramebufferSize(win, &w, &h);
        if (w < 1 || h < 1) {
            glfwWaitEvents();
            continue;
        }
        double now = glfwGetTime();
        float dt = float(std::min(.15, now - prev));
        prev = now;
        auto key = [&](int k) { return glfwGetKey(win, k) == GLFW_PRESS; };
        if (key(GLFW_KEY_ESCAPE))
            break;
        double X, Y;
        glfwGetCursorPos(win, &X, &Y);
        vec3 dir = normalize(camera.target - camera.eye);
        float yaw = atan2(dir.x, -dir.z) + float(X - x) * .002f;
        float pitch = clamp(asin(dir.y) + float(y - Y) * .002f, -1.54f, 1.54f);
        x = X;
        y = Y;
        dir = {sin(yaw) * cos(pitch), sin(pitch), -cos(yaw) * cos(pitch)};
        vec3 up(0, 1, 0);
        camera.eye +=
            dt * (key(GLFW_KEY_LEFT_SHIFT) ? 18.f : 4.f) *
            (dir * float(key('W') - key('S')) + normalize(cross(dir, up)) * float(key('D') - key('A')) +
             up * float(key('E') - key('Q')));
        camera.eye.y = std::max(camera.eye.y, .12f);
        camera.target = camera.eye + dir;
        for (int j = 0; j < 3; j++)
            if (key('1' + j))
                camera = views[j];
        renderer->draw(camera, w, h, float(now));
        if (key(GLFW_KEY_F12) && !snap)
            renderer->save("Solis-" + std::to_string(int(now * 1000)) + ".png");
        snap = key(GLFW_KEY_F12);
        renderer->present();
        glfwSwapBuffers(win);
    }
    return 0;
} catch (const std::exception &e) {
    std::cerr << "Solis: " << e.what() << '\n';
    return 1;
}
