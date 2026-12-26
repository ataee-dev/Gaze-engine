#include "Display.hpp"
#include "World.hpp"
#include <unordered_set>
namespace ph = gaze::physics;
using ph::Id;
constexpr Id none = ~Id(0);
constexpr float dt = 1.f / 120;
enum Part {
    Crate,
    Grille,
    Side,
    Lid,
    Load,
    Shot,
    Bay,
    Warm,
    Strip,
    Link,
    Washer,
    Fridge,
    Tire,
    Drum,
    Salvage
};
struct Item {
    Id body;
    Part part;
    vec3 scale;
    ph::Pose before;
    vec3 tint;
};
struct Lab {
    ph::World world;
    std::vector<Item> items;
    std::vector<Placement> scenery;
    int broken = 0;
    Id held = none;
    float reach = 0;
    Id spawn(Part part, vec3 p, vec3 half, float kg, quat q = {1, 0, 0, 0}, vec3 tint = vec3(1)) {
        ph::Body b;
        b.half = half;
        b.pose = {p, q};
        b.mass = kg;
        if (part == Shot) {
            b.shape = ph::Shape::Sphere;
            b.ccd = true;
        }
        if (part != Load)
            b.material = ph::steel;
        if (part == Drum || part == Tire)
            b.shape = ph::Shape::Cylinder;
        if (part == Tire)
            b.material = ph::rubber;
        Id x = world.add(b);
        items.push_back({x, part, part == Shot ? half : part == Link ? 2.f * half : vec3(1), b.pose, tint});
        return x;
    }
    void wall(vec3 p, vec3 half) {
        ph::Body b;
        b.motion = ph::Motion::Static;
        b.pose.position = p;
        b.half = half;
        b.material = ph::concrete;
        world.add(b);
    }
    void yard() {
        for (int i : {0, 1, 2, 3, 7, 8, 9})
            scenery.push_back({Salvage + i, false, mat4(1), {1, 1, 1, 0}});
        wall({0, .3, 0}, {22, .2, 22});
        wall({0, 3.55, -9}, {13, 3, .48});
        for (float s : {-1.f, 1.f})
            wall({s * 6.4f, 1.67f, .4f}, {1.58, 1.165, 6.73});
        for (vec4 car :
             {vec4(-.56, 1.16, .38, .77), vec4(-1.22, 1.16, -4.3, 1.24), vec4(-1.22, 2.52, -4.3, 1.41)}) {
            ph::Body b;
            b.motion = ph::Motion::Static;
            b.pose = {vec3(car), angleAxis(car.w, vec3(0, 1, 0))};
            b.half = {.94, .63, 2.19};
            world.add(b);
        }
        for (int i = 0; i < 4; i++) {
            float x = 1.44f + i * .78f;
            spawn(Washer, {x, 1.015, -3.56}, {.37, .51, .40}, 62);
            spawn(Fridge, {x, 1.425, -5}, {.37, .92, .424}, 48);
        }
        for (int i = 0; i < 5; i++)
            for (int k = 0; k < 2 + i % 4; k++)
                spawn(Tire, {3.14f + i * .34f, .635f + k * .264f, 2.4f - i * .96f}, {.44, .13, .44}, 9);
        for (int i = 0; i < 11; i++)
            spawn(Drum, {-3.8f + .43f * (i % 2), .99f, i * .72f - 4.35f}, {.339, .485, .339}, 16,
                  quat(1, 0, 0, 0), i % 2 ? vec3(1) : vec3(.39, .55, .72));
        for (int i = 0; i < 3; i++)
            spawn(Crate, {1.44f, .846f + .684f * i, .7f}, {.5, .34, .38}, 18);
        world.optimize();
    }
    explicit Lab(bool salvage) {
        if (salvage) {
            yard();
            return;
        }
        wall({0, -.2, 0}, {18, .2, 18});
        wall({0, 4, -9}, {15, 6, .25});
        scenery.push_back({Bay, true, mat4(1), vec4(1, 1, 1, 0)});
        for (float s : {-1.f, 1.f}) {
            wall({s * 8, 3, 0}, {.48, 3, 9});
            for (float z : {-6.f, -2.f, 2.f}) {
                scenery.push_back({Warm, true, translate(mat4(1), {s * 4.55, 1.35, z}), {1, 1, 1, 0}});
                scenery.push_back({Strip, true, translate(mat4(1), {s * 1.65, 4.6, z}), {1, 1, 1, 0}});
            }
        }
        for (int y = 0; y < 5; ++y)
            for (int x = 0; x < 6 - y / 2; ++x)
                spawn(Crate, {(x - 2.5f + .5f * (y / 2)) * 1.012f, .342f + .682f * y, 0}, {.5, .34, .38}, 18,
                      quat(1, 0, 0, 0), (x + 3 * y) % 4 == 0 ? vec3(.69, .85, .98) : vec3(1));
        ph::Body a;
        a.motion = ph::Motion::Static;
        a.half = vec3(.07f);
        a.pose.position = {-3.55, 5, -1.7};
        Id last = world.add(a);
        for (int i = 1; i <= 12; ++i) {
            bool ball = i == 12;
            vec3 pos = a.pose.position - vec3(0, i * .245f + (ball ? .17f : 0), 0);
            Id x =
                spawn(ball ? Shot : Link, pos, ball ? vec3(.29f) : vec3(.038, .121, .038), ball ? 42.f : 1.f);
            vec3 pivot = pos + vec3(0, ball ? .292 : .1225, 0);
            world.join(last, x, ph::Joint::Point, pivot, pivot);
            last = x;
        }
        world.impulse(last, {98, 0, 28});
        world.optimize();
    }
    void fire(vec3 eye, vec3 dir) {
        if (held != none) {
            world.impulse(held, dir * 90.f);
            held = none;
            return;
        }
        if (items.size() > 1700)
            return;
        Id x = spawn(Shot, eye + dir * .52f, vec3(.245f), 53);
        world.velocity(x, dir * 26.f);
    }
    void grab(vec3 eye, vec3 dir) {
        float f;
        auto hit = world.ray(eye, dir * 12.f, f);
        for (auto &i : items)
            if (i.body == hit) {
                held = hit;
                reach = std::max(1.3f, f * 12.f);
                break;
            }
    }
    void fracture(ph::Pose pose, vec3 v, vec3 tint) {
        ++broken;
        auto part = [&](Part kind, vec3 offset, vec3 h, float mass, float yaw = 0) {
            vec3 r = pose.rotation * offset;
            auto x =
                spawn(kind, pose.position + r, h, mass, pose.rotation * angleAxis(yaw, vec3(0, 1, 0)), tint);
            world.velocity(x, v + 2.6f * r);
        };
        for (float s : {-1.f, 1.f}) {
            part(Grille, {0, 0, s * .36f}, {.5, .294, .018}, 1.2f);
            part(Side, {s * .48f, 0, 0}, {.335, .294, .018}, .9f, half_pi<float>());
            part(Lid, {0, s * .317f, 0}, {.5, .022, .38}, 1.5f);
        }
        for (int x = 0; x < 4; ++x)
            for (int y = 0; y < 3; ++y)
                for (int z = 0; z < 3; ++z)
                    part(Load, {(x - 1.5f) * .22f, (y - 1) * .178f, (z - 1) * .211f}, {.102, .085, .101},
                         .3f);
    }
    void tick(vec3 eye, vec3 dir) {
        if (held != none)
            world.springGrab(held, eye + dir * reach, 1100, 160, 1400);
        for (auto &i : items)
            i.before = world.pose(i.body);
        world.step();
        std::unordered_set<Id> impacts;
        for (auto &e : world.contacts())
            if (e.phase == ph::Contact::Enter && e.speed > 6.f) {
                impacts.insert(e.a);
                impacts.insert(e.b);
            }
        for (size_t n = items.size(); n-- > 0;) {
            auto i = items[n];
            auto p = world.pose(i.body);
            bool smash = i.part == Crate && impacts.contains(i.body);
            if (smash || p.position.y < -15) {
                auto velocity = world.velocity(i.body);
                if (held == i.body)
                    held = none;
                world.remove(i.body);
                items.erase(items.begin() + n);
                if (smash)
                    fracture(p, velocity, i.tint);
            }
        }
    }
    void sync(Renderer &r, float t) {
        auto list = scenery;
        for (auto &i : items) {
            auto p = world.pose(i.body);
            p.position = mix(i.before.position, p.position, t);
            p.rotation = slerp(i.before.rotation, p.rotation, t);
            list.push_back({i.part, true, scale(p.matrix(), i.scale), vec4(i.tint, 0)});
        }
        r.sync(list);
    }
};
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
