#include "Controls.hpp"
#include "PlaySession.hpp"
#include "Runtime.hpp"
#include "Scene.hpp"
#include "World06.hpp"
#include <iostream>
using namespace gaze;
using namespace gaze::game;
void require(bool b) {
    if (!b)
        throw std::runtime_error("Game test failed");
}
template <class F> void reject(F f) {
    try {
        f();
    } catch (const std::exception &) {
        return;
    }
    require(false);
}
int main(int argc, char **argv) try {
    if (argc != 2)
        return 2;
    fs::path root = argv[1];
    fs::create_directories(root);
    World world;
    world.define("HitPoints", [](auto &v) { return v.is_number_integer() && v >= 0; });
    world.define("Tag", [](auto &v) { return v.is_string(); });
    for (int i = 0; i < 1000; i++) {
        auto h = world.create();
        world.put(h, "HitPoints", i);
        world.put(h, "Tag", "actor");
        world.remove(h, "Tag");
        require(world.get(h).components.size() == 1);
    }
    auto first = world.entities().front();
    auto id = world.get(first).uuid;
    reject([&] { world.put(first, "HitPoints", "bad"); });
    reject([&] { world.put(first, "unregistered", 12); });
    auto p = Project::read("studio/projects/Aerofoil.gaze");
    auto data = world.snapshot();
    p.gameData = Json{{"entities", data}}.dump();
    p.save(root / "copy.gaze");
    world.load(Json::parse(Project::read(root / "copy.gaze").gameData).at("entities"));
    require(!world.valid(first) && world.valid(world.find(id)) && world.snapshot() == data);
    reject([&] { world.get(first); });
    std::cout << "C01 1000 entities reloaded in order, UUID lookup and stale handle checks passed\n";

    auto graph = Project::empty();
    for (int i = 1; i <= 3; i++) {
        Actor a;
        a.id = i;
        a.parent = i - 1;
        a.transform.position = {float(i), 0, 0};
        graph.actors.push_back(a);
    }
    auto &nodes = graph.actors;
    require(worldOf(nodes, 3)[3].x == 6 && !reparent(nodes, 1, 3));
    nodes[0].transform.rotation = {0, 42, 0};
    nodes[0].transform.scale = V(2);
    auto pose = worldOf(nodes, 3);
    require(reparent(nodes, 3, 0, true));
    for (int i = 0; i < 4; i++)
        require(glm::length(worldOf(nodes, 3)[i] - pose[i]) < .001f);
    require(reparent(nodes, 3, 2) && nodes[2].transform.position == V(pose[3]));
    graph.eraseTree(2);
    require(nodes.size() == 1 && nodes.front().id == 1);
    std::cout << "C02 three level hierarchy, rejected cycle, world/local modes, recursive delete passed\n";

    World actors;
    std::vector<Phase> events;
    int updates = 0;
    Lifecycle loop(actors, [&](Handle h, Phase phase) {
        if (actors.get(h).uuid == "next") {
            updates += phase == Phase::Update;
            return;
        }
        events.push_back(phase);
        if (phase == Phase::Update) {
            loop.destroy(h);
            loop.destroy(h);
            loop.spawn("next");
            require(actors.valid(h));
        }
    });
    loop.spawn("old");
    loop.tick();
    require(events ==
                std::vector{Phase::Init, Phase::Enable, Phase::Update, Phase::Disable, Phase::Destroy} &&
            updates == 0);
    loop.tick();
    require(updates == 1);
    std::cout
        << "C03 queued spawn and repeated destroy, exactly one lifecycle, new entity updates next tick\n";

    auto library = Json::parse(
        R"({"switch":{"components":{"range":4,"color":"gray"}},"gate":{"children":{"control":{"prefab":"switch"}}},"variant":{"prefab":"gate","components":{"delay":5}}})");
    auto patch = Json::parse(R"({"prefab":"variant","children":{"control":{"components":{"color":"red"}}}})");
    auto a = instantiate(library, patch);
    require(a["children"]["control"]["components"]["color"] == "red");
    library["switch"]["components"]["range"] = 9;
    library["switch"]["components"]["color"] = "blue";
    auto b = instantiate(library, Json{{"prefab", "variant"}});
    a = instantiate(library, patch);
    auto control = a["children"]["control"]["components"];
    require(control["range"] == 9 && control["color"] == "red" &&
            b["children"]["control"]["components"]["color"] == "blue");
    library["switch"]["prefab"] = "gate";
    reject([&] { instantiate(library, patch); });
    std::cout << "C04 two variants retain independent nested overrides after base changes, cycle rejected\n";

    SceneJob job;
    Project current = Project::empty();
    job.begin(root / "copy.gaze");
    require(job.finish(current) && current.title == p.title && job.progress() == 100);
    writeText(root / "broken.gaze", "{");
    job.begin(root / "broken.gaze");
    reject([&] { job.finish(current); });
    require(current.title == p.title);
    job.begin(root / "copy.gaze");
    job.cancel();
    require(!job.finish(current));
    std::cout
        << "C05 async load committed, corrupt scene and cancelled replacement preserved current scene\n";

    auto linked = p;
    linked.title = "صحنه آزمایشی";
    linked.actors.emplace_back();
    linked.actors.back().id = linked.nextId();
    linked.actors.back().parent = 1;
    auto links = data;
    links[0]["actor"] = 1;
    links[1]["actor"] = linked.actors.back().id;
    links[0]["components"]["Target"] = {{"uuid", links[1]["uuid"]}, {"version", 1}};
    linked.gameData = Json{{"entities", links}, {"extension", {"آسمان", 7}}}.dump();
    auto file = root / "آزمون 1.gaze";
    linked.save(file);
    job.begin(file);
    require(job.finish(current) && current.actors.back().parent == 1 && current.title == linked.title &&
            current.gameData == linked.gameData);
    links[0]["actor"] = 777;
    linked.gameData = Json{{"entities", links}}.dump();
    linked.save(file);
    job.begin(file);
    reject([&] { job.finish(current); });
    std::cout << "C06 UTF8 scene round trip preserves hierarchy, component order, UUID reference and "
                 "extension data. Dangling actor rejected\n";

    World pool;
    int notifications = 0;
    Lifecycle reuse(pool, [&](Handle h, Phase phase) {
        if (phase == Phase::Update) {
            notifications++;
            reuse.destroy(h);
        }
    });
    for (int round = 0; round < 100; round++) {
        for (int i = 0; i < 100; i++)
            reuse.spawn(std::to_string(i));
        reuse.tick();
        require(pool.entities().empty() && pool.capacity() == 100);
    }
    require(notifications == 10000);
    std::cout << "C07 100 rounds x 100 deferred spawns and destroys retained 100 slots, 10000 updates\n";

    auto records = Json::parse(
        R"({"level":{"file":"copy.gaze","depends":["mesh"]},"mesh":{"file":"wing.gltf","importer":"glTF2","depends":[]}})");
    writeText(root / "wing.gltf", readText("tests/assets/wing/wing.gltf"));
    Catalog cat(root, records);
    require(cat.reachable("level").size() == 2);
    auto original = cat.bytes("mesh");
    reject([&] { cat.move("mesh", "../outside"); });
    cat.move("mesh", "relocated/نام.gltf");
    auto moved = cat.bytes("mesh");
    require(cat.reachable("level").size() == 2 && original != moved && *original == *moved);
    cat.move("mesh", "wing.gltf");
    records["mesh"]["file"] = "missing";
    reject([&] { Catalog(root, records).reachable("level"); });
    std::cout << "C08 relocated glTF with unchanged ID, reachable set, invalidation and missing dependency "
                 "checked\n";

    for (int count = 0; count < 25; count++) {
        auto buffer = cat.bytes("mesh");
        require(buffer == cat.bytes("mesh") && cat.resident() == buffer->size());
        job.begin("studio/projects/Aerofoil.gaze");
        require(job.finish(current) && current.actors.size() == 1);
    }
    require(cat.resident() == 0);
    std::cout << "C09 25 async scene swaps, cached glTF buffers released to zero bytes after final owner\n";

    for (int rate : {30, 60, 120}) {
        FixedClock t;
        int calls = 0;
        auto step = [&](double) { calls++; };
        for (int i = 0; i < rate * 4; i++)
            t.advance(1. / rate, step);
        require(calls == 240 && t.fraction < .0000001);
        t.paused = true;
        t.advance(1, step);
        require(calls == 240);
        t.advance(0, step, true);
        require(calls == 241);
        t.paused = false;
        t.scale = .5;
        t.advance(1. / 30, step);
        require(calls == 242);
    }
    std::cout << "C10 30/60/120 Hz gave 240 steps, pause, single step and half speed verified\n";

    SaveStore storage{root / "checkpoint.json"};
    writeText(storage.file, R"({"version":1,"data":{"stage":3}})");
    require(storage.load()["stage"] == 3);
    storage.save(Json{{"stage", 4}});
    require(SaveStore{storage.file}.load()["stage"] == 4);
    writeText(storage.file, "bad");
    require(storage.load()["stage"] == 3);
    std::cout << "C11 v1 save read, atomic v2 replacement, fresh store reload and fallback after corruption "
                 "passed\n";

    auto configured = p;
    configured.gameData = R"({"id":"example","actions":{"accept":[32,257]}})";
    require(Config::read(configured).actions.at("accept").size() == 2 &&
            Config::read(configured).startup == "main");
    configured.gameData = R"({"id":"../etc"})";
    reject([&] { Config::read(configured); });
    std::cout << "C12 configuration defaults, alternative keys and invalid save ID verified\n";

    auto scriptProject = Project::read("studio/projects/Aerofoil.gaze");
    scriptProject.script = "function on_frame(t,dt) if t==0 then signal('open',true) end end";
    auto spec = Json::parse(
        R"({"signals":{"open":"boolean"},"entities":[{"uuid":"left","actor":1,"components":{"Script":{"module":"item","properties":{"step":2}}}},{"uuid":"right","actor":1,"components":{"Script":{"module":"item","properties":{"step":5}}}}]})");
    spec["modules"]["item"] = R"(
        local n=0
        function on_enable() log(self_uuid..' enabled') end
        function on_update(dt) n=n+property('step'); log(self_uuid..' '..n) end
        function on_signal(topic,value) if value and self_uuid=='left' then destroy_self() end end
        function on_destroy() log(self_uuid..' destroyed') end
    )";
    scriptProject.gameData = spec.dump();
    Runtime scripts;
    require(scripts.compileProject(scriptProject));
    scripts.evaluate(scriptProject, 0);
    scripts.evaluate(scriptProject, .02f);
    auto logged = [&](auto text) {
        return std::find(scripts.messages.begin(), scripts.messages.end(), text) != scripts.messages.end();
    };
    for (auto &message : scripts.messages)
        std::cerr << message << "\n";
    require(scripts.healthy() && logged("left destroyed") && logged("right 10") && !logged("left 4"));
    std::cout << "G01 independent copies of one module received different properties. Signal removed only "
                 "one instance\n";

    spec["modules"]["item"] = R"(
        function on_start() log(self_uuid..' start') end
        function on_enable() log(self_uuid..' on') end
        function on_update(dt) log(self_uuid..' update') end
        function on_fixed_update(step) log(self_uuid..' step') end
        function on_disable() log(self_uuid..' off') end
        function on_destroy() log(self_uuid..' gone') end
    )";
    scriptProject.gameData = spec.dump();
    scriptProject.save(root / "instances.gaze");
    auto reopened = Project::read(root / "instances.gaze");
    require(reopened.gameData == scriptProject.gameData && scripts.compileProject(reopened));
    scripts.evaluate(reopened, 0);
    scripts.evaluate(reopened, 1.f / 60);
    scripts.reset();
    for (auto label : {"left start", "left on", "left update", "left step", "left off", "left gone"})
        require(logged(label));
    std::cout << "G02 all six callbacks on reopened scene containing typed properties passed\n";

    scriptProject.script = "function on_frame() signal('open',5) end";
    require(scripts.compileProject(scriptProject));
    scripts.evaluate(scriptProject, 0);
    require(!scripts.healthy());
    std::cout
        << "G04 typed boolean signal received, removed listener stayed removed, numeric payload rejected\n";

    scriptProject.script = "function on_frame() log('running prior version') end";
    require(scripts.compileProject(scriptProject));
    auto bad = scriptProject;
    bad.script = "function on_frame(";
    require(!scripts.compileProject(bad));
    scripts.evaluate(scriptProject, 0);
    require(scripts.healthy() && logged("running prior version"));
    require(scripts.compile("function on_start() io.open('bad') end"));
    scripts.evaluate(scriptProject, 0);
    require(!scripts.healthy());
    std::cout << "G08 invalid hot edit retained running state and Lua filesystem access was rejected\n";

    auto persistence = Project::read("samples/game06/PuzzleRoom/PuzzleRoom.gaze");
    auto savePath = fs::absolute(root / "persist").string();
#ifdef _WIN32
    _putenv_s("GAZE_USER_DATA", savePath.c_str());
#else
    setenv("GAZE_USER_DATA", savePath.c_str(), 1);
#endif
    Runtime one;
    int key = 257;
    one.key = [&](int k) { return k == key; };
    require(one.compileProject(persistence, true));
    one.evaluate(persistence, 0);
    key = 87;
    auto frame = one.evaluate(persistence, .05f);
    key = 75;
    one.evaluate(persistence, .06f);
    require(one.healthy());
    Runtime two;
    key = 76;
    two.key = one.key;
    require(two.compileProject(persistence, true));
    auto reloaded = two.evaluate(persistence, 0);
    require(two.healthy() && frame.camera.eye == reloaded.camera.eye);
    auto saved = SaveStore{Config::read(persistence).saveFile()}.load();
    require(saved.at("game.room").is_number_integer());
    std::cout << "Save regression retained integer room identity and camera coordinates across sessions\n";

    auto edit = Project::read("samples/game06/PuzzleRoom/PuzzleRoom.gaze");
    edit.save(root / "before.gaze");
    {
        PlaySession play(edit);
        int key = 257;
        play.runtime.input = [&](int code) { return code == key ? 1.f : 0.f; };
        play.update(.02, false);
        key = 87;
        play.update(.1, false);
        auto position = play.frame.camera.eye;
        play.clock.paused = true;
        play.update(1.0, false);
        require(play.frame.camera.eye == position && play.clock.ticks == 7);
        play.update(0, true);
        require(play.clock.ticks == 8 && play.frame.camera.eye.z < position.z);
        play.frame.actors.front().transform.position.x = 123;
        play.frame.actors.push_back(Actor{});
    }
    auto author = readText(root / "before.gaze");
    edit.save(root / "after.gaze");
    require(author == readText(root / "after.gaze"));
    require(edit.actors.front().transform.position.x != 123);
    std::cout << "E12 pause freezes, step advances once and discarded play changes leave authoring file "
                 "identical\n";

    auto stereo = [](V point) {
        Frame input;
        input.camera.eye = {0, 1, 0};
        input.camera.target = {0, 1, -1};
        input.sounds.push_back({400, .06f, .9f, point});
        EffectsMixer mix;
        mix.submit(input);
        float pcm[9600];
        mix.render(pcm, 4800);
        std::array<double, 2> power{};
        for (size_t i = 0; i < 9600; i++) {
            power[i % 2] += pcm[i] * pcm[i];
            if (i > 6000)
                require(pcm[i] == 0);
        }
        return power;
    };
    auto left = stereo({-2, 1, -1}), right = stereo({2, 1, -1}), far = stereo({20, 1, -10});
    require(left[0] > left[1] * 2 && right[1] > right[0] * 2 && far[1] < right[1] / 10);
    std::cout << "S04 stereo power L/R " << left[0] << "/" << left[1] << " opposite " << right[0] << "/"
              << right[1] << " far " << far[1] << " retired\n";


    {
        Frame room;
        room.usesLayers=true;
        room.layers[0]={128,.55f,.5f,2500,.5f,.8f};
        EffectsMixer a,b;
        a.submit(room);b.submit(room);
        std::vector<float> x(16000),y(16000);
        a.render(x.data(),8000);
        b.render(y.data(),2000);b.render(y.data()+4000,6000);
        require(x==y);
        double l=0,r=0;
        for(int i=0;i<8000;i++){l+=x[2*i]*x[2*i];r+=x[2*i+1]*x[2*i+1];}
        require(r>2*l && l>0);
        a.submit(Frame{});
        a.render(x.data(),8000);
        require(std::abs(x.back())>.00001f);
        for(int i=0;i<10;i++)a.render(x.data(),8000);
        require(std::abs(x.back())<.00001f);
        std::cout<<"S05 deterministic layered audio, stereo power "<<l<<" / "<<r<<" and decaying room tail verified\n";
    }
    auto settingsProject=Project::read("studio/projects/Aerofoil.gaze");
    settingsProject.gameData=R"({"id":"control-test","startup":"play","actions":{"thrust":[600,65]},"quality":3,"deadzone":0.25,"sensitivity":1.5,"volume":0.2})";
    settingsProject.script="function on_frame() assert(startup_scene=='play'); move(1,axis('thrust'),read_value('quality'),read_value('volume')) end";
    Runtime controls;
    float stick=.22f;
    controls.input=[&](int key){return key==600?stick:0.f;};
    require(controls.compileProject(settingsProject));
    auto pose1=controls.evaluate(settingsProject,0).actors[0].transform.position;
    require(pose1==V(0,3,.2f));
    stick=.5f;
    require(controls.evaluate(settingsProject,.1f).actors[0].transform.position.x==.5f);
    controls.input=[](int key){return key==65?1.f:0.f;};
    require(controls.evaluate(settingsProject,.2f).actors[0].transform.position.x==1.f);
    std::cout<<"G06 startup defaults, signed axis dead zone, sensitivity and keyboard fallback passed\n";


    auto coast=Project::read("samples/game06/CoastalSkies/CoastalSkies.gaze");
    auto assembled=assemble(coast);
    require(assembled.outdoor && assembled.fogVolumes.size()==1);
    require(std::any_of(assembled.batches.begin(),assembled.batches.end(),[](auto &b){return b.response==Response::Water;}));
    std::cout<<"X05 custom model retains outdoor sky, water response and local fog volume in Studio scenes\n";

    return 0;
} catch (std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
