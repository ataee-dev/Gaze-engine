#include "Lab.hpp"
int main(int argc, char **argv) try {
    int w = 1280, h = 720, quality = 2, frames = 1, fps = 24;
    bool salvage = false;
    float seconds = .7f;
    fs::path capture;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto next = [&]() {
            if (++i >= argc)
                throw std::invalid_argument("Missing value");
            return argv[i];
        };
        if (arg == "--size") {
            w = std::stoi(next());
            h = std::stoi(next());
        } else if (arg == "--salvage")
            salvage = true;
        else if (arg == "--seconds")
            seconds = std::stof(next());
        else if (arg == "--frames")
            frames = std::stoi(next());
        else if (arg == "--fps")
            fps = std::stoi(next());
        else if (arg == "--capture")
            capture = fs::absolute(next());
        else if (arg == "--quality")
            quality = qualityIndex(next());
        else
            throw std::invalid_argument(arg);
    }
    if (w < 32 || h < 32 || frames < 1 || fps < 1 || !(seconds >= 0 && seconds < 300))
        throw std::invalid_argument("Invalid range");
    if (!fs::exists("assets/Lab.glb"))
        fs::current_path(fs::absolute(argv[0]).parent_path());
    Display d;
    d.start(w, h, !capture.empty());
    auto win = d.win;
    Map map("assets/Lab.glb");
    if (salvage) {
        Map yard("assets/Salvage.glb");
        int offset = int(map.images.size());
        for (auto &image : yard.images)
            map.images.push_back(std::move(image));
        for (auto &b : yard.batches) {
            b.source += Salvage;
            for (int *index : {&b.color, &b.normal, &b.mr, &b.occlusion, &b.emission})
                if (*index >= 0)
                    *index += offset;
            map.batches.push_back(std::move(b));
        }
    }
    auto renderer = createOpenGL(map, {false, true, quality});
    auto lab = std::make_unique<Lab>(salvage);
    Camera cam{{2.55, 1.95, 7.45}, {0, 1.39, 0}, 37};
    cam.grade.exposure = -.72;
    cam.grade.focus = 8;
    cam.grade.blur = .10;
    if (salvage) {
        cam.eye = {2.1, 2.05, 7.36};
        cam.target = {1.44, 1.6, .7};
        cam.fov = 49;
        cam.grade.exposure = -.25f;
    }
    vec3 dir = normalize(cam.target - cam.eye);
    if (!capture.empty()) {
        int step = 0;
        for (int i = 0; i < frames; ++i) {
            float t = seconds + float(i) / fps;
            while ((step + 1) * dt <= t + .000001f) {
                if (step == 24 && salvage)
                    lab->fire(cam.eye, dir);
                else if (step == 24)
                    lab->fire({-1.6f, 1.55f, -6.8f}, normalize(vec3(1.6f, -.21f, 6.8f)));
                lab->tick(cam.eye, dir);
                ++step;
            }
            lab->sync(*renderer, 1);
            renderer->draw(cam, w, h, t);
            auto out = capture;
            if (frames > 1)
                out /= std::to_string(i) + ".png";
            renderer->save(out);
        }
        std::cout << lab->broken << " crates fractured, " << lab->items.size()
                  << " moving parts and bodies\n";
        return 0;
    }
    glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    double x, y;
    glfwGetCursorPos(win, &x, &y);
    double last = glfwGetTime();
    float t = 0, acc = 0;
    bool pause = false;
    bool prev[512] = {};
    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();
        glfwGetFramebufferSize(win, &w, &h);
        if (!w || !h) {
            glfwWaitEventsTimeout(.1);
            continue;
        }
        double now = glfwGetTime();
        float delta = std::min(.1f, float(now - last));
        last = now;
        auto key = [&](int k) { return glfwGetKey(win, k) == GLFW_PRESS; };
        auto pressed = [&](int k) {
            bool a = k < 3 ? glfwGetMouseButton(win, k) == GLFW_PRESS : key(k);
            bool edge = a && !prev[k];
            prev[k] = a;
            return edge;
        };
        if (key(GLFW_KEY_ESCAPE))
            break;
        if (pressed('R')) {
            lab = std::make_unique<Lab>(salvage);
            t = acc = 0;
        }
        if (pressed(' '))
            pause = !pause;
        double X, Y;
        glfwGetCursorPos(win, &X, &Y);
        float yaw = atan2(dir.x, -dir.z) + float(X - x) * .002f;
        float pitch = glm::clamp(asin(dir.y) + float(y - Y) * .002f, -1.5f, 1.5f);
        x = X;
        y = Y;
        dir = {sin(yaw) * cos(pitch), sin(pitch), -cos(yaw) * cos(pitch)};
        vec3 up(0, 1, 0);
        cam.eye += delta * 4.f *
                   (dir * float(key('W') - key('S')) +
                    normalize(cross(dir, up)) * float(key('D') - key('A')) + up * float(key('E') - key('Q')));
        cam.target = cam.eye + dir;
        if (pressed(1))
            lab->grab(cam.eye, dir);
        if (!prev[1])
            lab->held = none;
        if (pressed(0))
            lab->fire(cam.eye, dir);
        lab->reach = glm::clamp(lab->reach + delta * 3.f * float(key('F') - key('C')), 1.3f, 12.f);
        bool single = pressed('N');
        acc += pause ? (single ? dt : 0) : delta;
        while (acc >= dt) {
            lab->tick(cam.eye, dir);
            t += dt;
            acc -= dt;
        }
        lab->sync(*renderer, pause ? 1 : acc / dt);
        renderer->draw(cam, w, h, t);
        renderer->present();
        glfwSwapBuffers(win);
        auto title = std::string(salvage ? "Gaze 0.4 | Salvage   -   " : "Gaze 0.4 | Impact hall   -   ") +
                     std::to_string(lab->items.size()) +
                     " bodies   |   LMB fire   RMB grab   Space pause   N step   R reset";
        glfwSetWindowTitle(win, title.c_str());
    }
    return 0;
} catch (std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
