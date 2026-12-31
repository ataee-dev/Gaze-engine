#include "Canopy.hpp"
#include "Display.hpp"
#include "Audio.hpp"
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <iomanip>
#include <sstream>
#include <fstream>
#include <set>
#include <map>
using namespace pass;

struct Model {
    std::vector<Placement> scene;
    int body = -1, left = -1, right = -1;
    explicit Model(const Map &data) {
        std::set<int> known;
        for (auto &batch : data.batches)
            if (known.insert(batch.source).second) {
                if (batch.meshName == "GT body")
                    body = batch.source;
                else if (batch.meshName == "GT wheel -1")
                    left = batch.source;
                else if (batch.meshName == "GT wheel 1")
                    right = batch.source;
                else
                    scene.push_back({batch.source, false, mat4(1), {1, 1, 1, 0}});
            }
        if (std::min({body, left, right}) < 0)
            throw std::runtime_error("Missing car mesh");
    }
    void apply(Renderer &graphics, Race &race,bool traffic) {
        auto m = race.car.pose(race.route);
        auto n = scene.size();
        auto cabin = rotate(rotate(m, race.car.roll, V(0, 0, 1)), race.car.pitch, V(1, 0, 0));
        scene.push_back({body, true, cabin, {1, 1, 1, 0}});
        for (float side : {-1.f, 1.f})
            for (float end : {-1.f, 1.f}) {
                auto wheel = translate(m, V(.86f * side, .36f, end * 1.39f));
                wheel = rotate(wheel, end < 0 ? -race.car.steer : 0.f, V(0, 1, 0));
                wheel = rotate(wheel, -race.car.spin, V(1, 0, 0));
                scene.push_back({side < 0 ? left : right, true, wheel, {1, 1, 1, 0}});
            }
        if(traffic){
            // Cinematic pace cars follow the same sampled bank and grade as the player.
            const V tints[]={{.13,.91,2.1},{1.4,3.8,.22},{.085,.45,1.3},{1.4,2.2,2.8}};
            for(int i=0;i<4;i++){
                Car pace{};
                pace.along=race.car.along+8.f+i*10.f+2.f*std::sin(race.clock*.58f+i);
                pace.offset=i%2==0?-1.94f:1.88f;
                auto base=pace.pose(race.route);
                scene.push_back({body,true,base,vec4(tints[i],-.05f)});
                for(float s:{-1.f,1.f})for(float end:{-1.f,1.f}){
                    auto w=translate(base,V(.86f*s,.36f,end*1.39f));
                    scene.push_back({s<0?left:right,true,rotate(w,-pace.along/.36f,V(1,0,0)),{1,1,1,0}});
                }
            }
        }
        // The player and each pace car always emit one body and four wheels.
        for(size_t j=n;j<scene.size();++j)scene[j].id=1+j-n;
        graphics.sync(scene);
        scene.resize(n);
        graphics.atmosphere(race.frame());
    }
};
Camera camera(const Race &race, int id) {
    auto m = race.car.pose(race.route);
    auto point = [&](V v) { return V(m * vec4(v, 1)); };
    float bump = std::sin(race.clock * 44.f) * race.car.impact * .14f;
    Camera c{point({0, 2.62f + bump, 7.15f}), point({0, 1.38, -4.4}), 49 + race.car.speed * .16f};
    if (id == 2)
        c = {point({-3.57, 1.42, 5.08}), point({0, .91, -.25}), 34};
    if (id == 3)
        c = {point({-3.44, 1.15, -5.27}), point({0, .77, 0}), 32};
    if (id == 4)
        c = {point({-6.1, 2.1, 1.67}), point({0, .7, -.38}), 33};
    if (id == 5)
        c = {point({-28, 44, 47}), point({-23, 0, -36}), 53};
    if (id == 7)
        c = {point({3.43, 1.34, 4.35}), point({-.45, .85, -.26}), 37};
    if (id == 8)
        c = {point({-47, 1.75f - m[3].y, 17}), point({0, 4.25, -20}), 44};
    if (id == 6)
        c = {point({-.37, 1.14, -1.12}), point({-.37, .89, -11}), 64};
    c.eye.y = std::max(.28f, c.eye.y);
    c.grade.bloom = .64f;
    c.grade.exposure = .13f;
    c.grade.saturation = 1.05f;
    return c;
}
std::string stamp(float v) {
    char text[64];
    int ms = int(v * 1000);
    std::snprintf(text, sizeof text, "%02d:%02d.%03d", ms / 60000, ms / 1000 % 60, ms % 1000);
    return text;
}
struct Hud {
    ImFont *sm, *mid, *big, *digits;
    bool enabled = true;
    Hud() {
        ImGui::CreateContext();
        auto &io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        auto font = [&](int size, bool bold) {
            return io.Fonts->AddFontFromFileTTF(
                bold ? "studio/fonts/DejaVuSans-Bold.ttf" : "studio/fonts/DejaVuSans.ttf", float(size));
        };
        sm = font(19, false);
        mid = font(26, true);
        big = font(47, true);
        digits = font(88, true);
        if (!sm || !mid || !big || !digits || !ImGui_ImplOpenGL3_Init("#version 450 core"))
            throw std::runtime_error("HUD unavailable");
    }
    ~Hud() {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui::DestroyContext();
    }
    void draw(const Race &race, int w, int h, bool pause, bool help, bool bot, float best) {
        if (!enabled && !pause && !help && !race.finished)
            return;
        auto &io = ImGui::GetIO();
        io.DisplaySize = {float(w), float(h)};
        io.DeltaTime = 1.f / 60;
        ImGui_ImplOpenGL3_NewFrame();
        ImGui::NewFrame();
        auto *dl = ImGui::GetForegroundDrawList();
        const float k = std::min(w / 1600.f, h / 900.f), W = w / k, H = h / k;
        auto pos = [&](float x, float y) { return ImVec2(x * k, y * k); };
        auto bg = IM_COL32(6, 14, 24, 201), white = IM_COL32(247, 249, 248, 255),
             amber = IM_COL32(255, 154, 54, 255), grey = IM_COL32(193, 210, 220, 255),
             blue = IM_COL32(94, 235, 219, 255);
        auto rect = [&](float x, float y, float a, float b, ImU32 c, float rad = 7) {
            dl->AddRectFilled(pos(x, y), pos(x + a, y + b), c, rad * k);
        };
        auto text = [&](float x, float y, const std::string &s, ImFont *f, ImU32 color, float size,
                        bool centered = false) {
            float len = centered ? f->CalcTextSizeA(size, 9999, 0, s.c_str()).x * .5f : 0;
            dl->AddText(f, size * k, pos(x - len, y), color, s.c_str());
        };
        float speed = race.car.speed * 3.6f;
        const char *sky[] = {"CLEAR", "RAIN", "SNOW", "FOG"};
        rect(38, 33, 268, 114, bg);
        rect(38, 33, 5, 114, amber, 2);
        text(61, 49, "VESPER  /  PASS", mid, amber, 16);
        text(58, 72, stamp(race.time + race.penalty), big, white, 33);
        text(60, 115, "SECTOR  " + std::to_string(std::min(8, 1 + race.sector)) + " / 8", mid, grey, 14);
        text(211, 115, "+" + std::to_string(int(race.penalty * 10) * .1f).substr(0, 3) + " s", sm,
             race.penalty > 0 ? amber : grey, 14);
        float progress = 0;
        if (race.sector == 8)
            progress = 1;
        else {
            auto at = [&](int i) { return race.route.marks[i * race.route.points.size() / 8]; };
            progress =
                (race.sector + (race.car.along - at(race.sector)) / (at(race.sector + 1) - at(race.sector))) /
                8;
        }
        for (int i = 0; i < 8; i++) {
            float x = W / 2 - 181 + 46 * i;
            rect(x, 47, 42, 5, IM_COL32(0, 0, 0, 130), 2);
            if (progress * 8 > i)
                rect(x, 47, 42 * std::min(1.f, progress * 8 - i), 5, amber, 2);
        }
        rect(W - 252, 33, 214, 242, bg);
        auto mp = [&](V p) { return pos(W - 145 + p.x * .30f, 137 + p.z * .30f); };
        for (size_t i = 0; i < race.route.points.size(); i += 4) {
            size_t j = (i + 4) % race.route.points.size();
            dl->AddLine(mp(race.route.points[i]), mp(race.route.points[j]),
                        race.route.marks[i] < race.car.along ? amber : grey, 3 * k);
            if (i % (race.route.points.size() / 8) == 0)
                dl->AddCircleFilled(mp(race.route.points[i]), 3.2 * k, white, 12);
        }
        auto dot = mp(race.route.sample(race.car.along).p);
        dl->AddCircleFilled(dot, 9 * k, bg);
        dl->AddCircleFilled(dot, 6 * k, blue);
        int minutes = int(race.weather.hour * 60);
        char buffer[128];
        std::snprintf(buffer, sizeof buffer, "%02d:%02d    /    %s", minutes / 60, minutes % 60,
                      sky[race.weather.target]);
        text(W - 145, 238, buffer, mid, white, 17, true);
        rect(38, H - 158, 261, 123, bg);
        std::snprintf(buffer, sizeof buffer, "%03d", int(std::round(speed)));
        text(53, H - 148, buffer, digits, white, 71);
        text(215, H - 123, "KM/H", mid, grey, 17);
        text(215, H - 96, "G " + std::to_string(1 + int(speed / 36)), mid, amber, 19);
        for (int i = 0; i < 27; i++)
            rect(57 + 8.23 * i, H - 63, 6, 11,
                 i < speed / 6 + 1 ? (i > 22 ? amber : blue) : IM_COL32(89, 106, 120, 190), 1);
        rect(W - 290, H - 97, 252, 62, bg);
        text(W - 271, H - 83, bot ? "DEMO  /  AUTOPILOT" : "TARGET   01:30.000", mid, bot ? amber : white,
             16);
        text(W - 271, H - 60, "H   Controls       C   Camera", sm, grey, 14);
        if (!race.racing && !help && !pause) {
            rect(W / 2 - 193, H - 117, 386, 56, bg);
            text(W / 2, H - 99, "W  /  ACCELERATE TO START", mid, white, 18, true);
        }
        if (race.car.impact > 0)
            text(W * .5f, H * .25f, "CONTACT   +0.65 s", mid, amber, 22, true);
        if (help || pause || race.finished) {
            rect(W * .5f - 331, H * .5f - 205, 662, 410, IM_COL32(6, 14, 24, 245), 13);
            auto center = [&](int y, std::string s, ImFont *font, ImU32 c, int sz) {
                text(W * .5f, H * .5f + y, s, font, c, sz, true);
            };
            center(-166, "G A Z E    /    V E S P E R    P A S S", mid, amber, 18);
            if (race.finished) {
                center(-111, race.time + race.penalty <= 90 ? "TARGET BEATEN" : "LAP COMPLETE", big, white,
                       36);
                center(-42, stamp(race.time + race.penalty), digits, blue, 63);
                center(52, "Personal best    " + stamp(best), mid, grey, 23);
                center(127, "ENTER   /   RACE AGAIN", mid, amber, 20);
            } else {
                center(-115, pause ? "PAUSED" : "TIME TRIAL", big, white, 38);
                center(-44, "W / S    Accelerate / brake       A / D    Steer", sm, white, 21);
                center(-3, "Space   Handbrake      R   Recover (+2 s)", sm, white, 21);
                center(38, "1-4   Weather      T   Day cycle      J / K   Hour", sm, white, 21);
                center(79, "C  Camera    F  HUD    M  Audio    P  Pause    Esc  Quit", sm, white, 20);
                center(139, pause ? "P   /   RESUME" : "H   /   RETURN", mid, blue, 19);
            }
        }
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }
};
int main(int argc, char **argv) try {
    int w = 1280, h = 720, id = 1, climate = 0, frames = 1, fps = 24;
    float hour = 17.25f, seconds = 0, meters = 0;
    bool traffic=false,vegetation=false;
    int quality=-1;
    bool hud = true, demo = false, cycle = false, full = false;
    fs::path file, wav;
    bool muted = false;
    for (int i = 1; i < argc; i++) {
        std::string flag = argv[i];
        auto next = [&]() {
            if (++i >= argc)
                throw std::runtime_error("Missing argument " + flag);
            return std::string(argv[i]);
        };
        if (flag == "--traffic") traffic=true;
        else if (flag == "--vegetation") vegetation=true;
        else if (flag == "--quality") quality=qualityIndex(next());
        else if (flag == "--capture")
            file = fs::absolute(next());
        else if (flag == "--size") {
            w = std::stoi(next());
            h = std::stoi(next());
        } else if (flag == "--weather") {
            std::string a = next();
            climate = a == "clear" ? 0 : a == "rain" ? 1 : a == "snow" ? 2 : a == "fog" ? 3 : -1;
        } else if (flag == "--hour")
            hour = std::stof(next());
        else if (flag == "--meters")
            meters = std::stof(next());
        else if (flag == "--camera")
            id = std::stoi(next());
        else if (flag == "--seconds")
            seconds = std::stof(next());
        else if (flag == "--frames")
            frames = std::stoi(next());
        else if (flag == "--fps")
            fps = std::stoi(next());
        else if (flag == "--no-hud")
            hud = false;
        else if (flag == "--demo")
            demo = true;
        else if (flag == "--cycle")
            cycle = true;
        else if (flag == "--wav")
            wav = fs::absolute(next());
        else if (flag == "--mute")
            muted = true;
        else if (flag == "--full")
            full = true;
        else
            throw std::runtime_error("Unknown flag " + flag);
    }
    if (w < 128 || h < 72 || w > 8192 || h > 8192 || id < 1 || id > 8 || climate < 0 ||
        !(hour >= 0 && hour < 24) || !(seconds >= 0 && seconds < 3600) || fps < 1 || fps > 120 ||
        frames < 1 || frames > 24000)
        throw std::runtime_error("Invalid capture or climate settings");
    if (!fs::exists("assets/Vesper.track"))
        fs::current_path(fs::absolute(argv[0]).parent_path());
    Track tr("assets/Vesper.track");
    if (!(meters >= 0 && meters < tr.length))
        throw std::runtime_error("Position outside circuit");
    Race race(tr);
    race.weather.preset(Climate(climate));
    race.weather.hour = hour;
    race.weather.cycle = cycle;
    race.car.along = meters;
    if (meters > 0)
        demo = true;
    for (int i = 0; i < int(seconds * 120); i++)
        race.step(demo ? race.assist() : Input{});
    Sound sound;
    if (!wav.empty()) {
        if (!file.empty())
            throw std::runtime_error("Render audio and pictures in separate runs");
        sound.record(race, demo, wav, frames, fps);
        return 0;
    }
    Display display;
    display.start(w, h, !file.empty());
    Map data("assets/Vesper.glb");
    if(vegetation)gaze::prepareConifers(data);
    Model model(data);
    auto renderer = createOpenGL(data, {!full, true, quality});
    Hud overlay;
    overlay.enabled = hud;
    auto draw = [&](bool pause, bool help, float best) {
        model.apply(*renderer, race,traffic);
        auto stats = renderer->draw(camera(race, id), w, h, race.clock);
        overlay.draw(race, w, h, pause, help, demo, best);
        if (glGetError() != GL_NO_ERROR)
            throw std::runtime_error("HUD error");
        return stats;
    };
    if (!file.empty()) {
        if (frames > 1) {
            if (fs::exists(file) && !fs::is_empty(file))
                throw std::runtime_error("Choose empty take folder");
            fs::create_directories(file);
            std::ofstream(file / "fps.txt") << fps;
        }
        for (int i = 0; i < frames; i++) {
            for (int j = (i - 1) * 120 / fps; i > 0 && j < i * 120 / fps; j++)
                race.step(demo ? race.assist() : Input{});
            auto stats = draw(false, false, race.time + race.penalty);
            char name[64];
            std::snprintf(name, sizeof name, "frame-%06d.png", i);
            renderer->save(frames == 1 ? file : file / name);
            std::cout << "Frame " << i + 1 << " of " << frames << "   " << stats.triangles << " triangles   "
                      << race.car.along << " m" << std::endl;
        }
        return 0;
    }
    auto win = display.win;
    bool audioStarted = false;
    glfwSetWindowTitle(win, "Gaze / Vesper Pass     |     H for controls");
    bool pause = false, help = false, saved = false;
    float best = 1.e6;
    float record;
    if (std::ifstream("vesper-best.txt") >> record && record > 0)
        best = record;
    double before = glfwGetTime(), accumulator = 0;
    std::map<int, bool> previous;
    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();
        glfwGetFramebufferSize(win, &w, &h);
        if (!w || !h) {
            glfwWaitEvents();
            before = glfwGetTime();
            continue;
        }
        double now = glfwGetTime(), dt = std::min(.2, now - before);
        before = now;
        auto held = [&](int key) { return glfwGetKey(win, key) == GLFW_PRESS; };
        auto pressed = [&](int key) {
            bool b = held(key), old = previous[key];
            previous[key] = b;
            return b && !old;
        };
        if (held(GLFW_KEY_ESCAPE))
            break;
        if (pressed('M'))
            muted = !muted;
        if (pressed('P'))
            pause = !pause;
        if (pressed('H'))
            help = !help;
        if (pressed('F'))
            overlay.enabled = !overlay.enabled;
        if (pressed('C'))
            id = id % 8 + 1;
        if (pressed('T'))
            race.weather.cycle = !race.weather.cycle;
        if (pressed('R') && !race.finished)
            race.recover();
        if (pressed(GLFW_KEY_ENTER)) {
            race.restart();
            demo = pause = help = saved = false;
        }
        for (int j = 0; j < 4; j++)
            if (pressed('1' + j))
                race.weather.target = Climate(j);
        race.weather.hour = mod(race.weather.hour + float(dt) * 2.5f * (held('K') - held('J')), 24.f);
        if (!pause && !help) {
            accumulator += dt;
            Input keys{float(held('W') || held(GLFW_KEY_UP)), float(held('S') || held(GLFW_KEY_DOWN)),
                       float((held('D') || held(GLFW_KEY_RIGHT)) - (held('A') || held(GLFW_KEY_LEFT))),
                       held(GLFW_KEY_SPACE)};
            while (accumulator >= tick) {
                race.step(demo ? race.assist() : keys);
                accumulator -= tick;
            }
        }
        if (race.finished && !saved) {
            if (!demo && race.time + race.penalty < best) {
                best = race.time + race.penalty;
                std::ofstream("vesper-best.txt") << best;
            }
            saved = true;
        }
        if (!muted && !audioStarted) {
            sound.start();
            audioStarted = true;
        }
        sound.update(race, pause || help || muted);
        draw(pause, help, best < 1.e6 ? best : race.time + race.penalty);
        if (pressed(GLFW_KEY_F12))
            renderer->save("Vesper-" + std::to_string(int(now * 1000)) + ".png");
        renderer->present();
        glfwSwapBuffers(win);
    }
    return 0;
} catch (std::exception &e) {
    std::cerr << "Vesper: " << e.what() << '\n';
    return 1;
}
