#include "World06.hpp"
#include <algorithm>
#include <random>
namespace gaze::game {
std::string World::newId() {
    static thread_local std::mt19937_64 random(std::random_device{}());
    std::string s = "xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx";
    for (auto &c : s)
        if (c == 'x' || c == 'y')
            c = "0123456789abcdef"[c == 'x' ? random() % 16 : 8 + random() % 4];
    return s;
}
bool World::valid(Handle h) const {
    return h.generation && h.slot < slots.size() && slots[h.slot].generation == h.generation &&
           !slots[h.slot].value.uuid.empty();
}
const Entity &World::get(Handle h) const {
    if (!valid(h))
        throw std::invalid_argument("Stale entity handle");
    return slots[h.slot].value;
}
World::Slot &World::checked(Handle h) {
    get(h);
    return slots[h.slot];
}
void World::define(std::string name, std::function<bool(const Json &)> check) {
    if (name.empty() || !check || !types.emplace(name, check).second)
        throw std::invalid_argument("Invalid component registration: " + name);
}
Handle World::find(const std::string &uuid) const {
    auto i = identities.find(uuid);
    return i == identities.end() ? Handle{} : i->second;
}
Handle World::create(std::string uuid, int actor) {
    if (uuid.empty())
        uuid = newId();
    if (identities.contains(uuid))
        throw std::invalid_argument("Duplicate entity UUID: " + uuid);
    uint32_t i;
    if (free.empty()) {
        i = uint32_t(slots.size());
        slots.emplace_back();
    } else {
        i = free.back();
        free.pop_back();
    }
    auto &s = slots[i];
    s.value = {uuid, actor};
    Handle h{i, s.generation};
    identities.emplace(uuid, h);
    order.push_back(h);
    return h;
}
void World::destroy(Handle h) {
    auto &slot = checked(h);
    identities.erase(slot.value.uuid);
    slot.value = {};
    if (++slot.generation)
        free.push_back(h.slot);
    std::erase(order, h);
}
void World::put(Handle h, const std::string &name, Json v) {
    auto &s = checked(h);
    auto i = types.find(name);
    if (i == types.end() || !i->second(v))
        throw std::invalid_argument("Invalid component: " + name);
    s.value.components[name] = std::move(v);
}
void World::remove(Handle h, const std::string &name) { checked(h).value.components.erase(name); }
Json World::snapshot() const {
    auto list = Json::array();
    for (auto h : order) {
        auto &e = get(h);
        list.push_back({{"uuid", e.uuid}, {"actor", e.actor}, {"components", e.components}});
    }
    return list;
}
void World::load(const Json &list) {
    if (!list.is_array())
        throw std::invalid_argument("Expected entities array");
    World staged;
    staged.types = types;
    for (auto &item : list) {
        auto id = item.at("uuid").get<std::string>();
        if (id.empty() || !item.at("components").is_object() || item.size() != 3)
            throw std::invalid_argument("Invalid entity fields");
        auto h = staged.create(id, item.at("actor"));
        for (auto &[key, v] : item.at("components").items())
            staged.put(h, key, v);
    }
    while (!order.empty())
        destroy(order.back());
    for (auto h : staged.order) {
        auto &e = staged.checked(h).value;
        auto created = create(e.uuid, e.actor);
        slots[created.slot].value.components = std::move(e.components);
    }
}

void Lifecycle::spawn(std::string uuid, int actor) {
    queue.emplace_back([=, this] {
        auto h = w.create(uuid, actor);
        notify(h, Phase::Init);
        active.push_back(h);
        notify(h, Phase::Enable);
    });
}
void Lifecycle::enable(Handle h, bool yes) {
    queue.emplace_back([=, this] {
        if (!w.valid(h))
            return;
        auto found = std::find(active.begin(), active.end(), h);
        if (yes && found == active.end()) {
            active.push_back(h);
            notify(h, Phase::Enable);
        }
        if (!yes && found != active.end()) {
            active.erase(found);
            notify(h, Phase::Disable);
        }
    });
}
void Lifecycle::destroy(Handle h) {
    queue.emplace_back([=, this] {
        if (!w.valid(h))
            return;
        if (std::erase(active, h))
            notify(h, Phase::Disable);
        notify(h, Phase::Destroy);
        w.destroy(h);
    });
}
void Lifecycle::flush() {
    for (size_t n = 0; !queue.empty(); n++) {
        if (n == 65536)
            throw std::runtime_error("Runaway lifecycle callbacks");
        auto fn = std::move(queue.front());
        queue.pop_front();
        fn();
    }
}
void Lifecycle::tick() {
    if (running)
        throw std::logic_error("Reentrant game update");
    running = true;
    try {
        flush();
        for (auto h : active)
            if (w.valid(h))
                notify(h, Phase::Update);
        flush();
    } catch (...) {
        running = false;
        throw;
    }
    running = false;
}

Json instantiate(const Json &library, const Json &instance) {
    std::set<std::string> path;
    int budget = 4096;
    std::function<Json(const Json &, int)> expand = [&](const Json &node, int depth) -> Json {
        if (depth > 64 || --budget < 0 || !node.is_object())
            throw std::invalid_argument("Invalid prefab structure");
        Json result = Json::object();
        auto name = node.value("prefab", std::string{});
        if (!name.empty()) {
            if (!path.insert(name).second)
                throw std::invalid_argument("Cyclic prefab: " + name);
            result = expand(library.at(name), depth + 1);
            path.erase(name);
        }
        auto patch = node;
        patch.erase("prefab");
        result.merge_patch(patch);
        if (result.contains("children")) {
            auto &children = result.at("children");
            if (!children.is_object())
                throw std::invalid_argument("Prefab children need keys");
            for (auto &[key, child] : children.items())
                if (child.is_object() && (child.contains("prefab") || node.contains("children")))
                    child = expand(child, depth + 1);
                else if (!child.is_object())
                    throw std::invalid_argument("Invalid prefab child");
        }
        return result;
    };
    return expand(instance, 0);
}

void SceneJob::begin(fs::path file) {
    if (job.valid())
        throw std::logic_error("Scene load in progress");
    state = std::make_shared<State>();
    job = std::async(std::launch::async, [s = state, file = std::move(file)] {
        s->progress = 5;
        auto p = Project::read(file);
        s->progress = 60;
        auto data = Json::parse(p.gameData);
        if (data.contains("entities")) {
            const auto &list = data.at("entities");
            if (!list.is_array())
                throw std::runtime_error("Expected entity list");
            std::set<std::string> seen;
            for (auto &e : list) {
                if (s->cancel)
                    break;
                auto obj = instantiate(data.value("prefabs", Json::object()), e);
                auto id = obj.at("uuid").get<std::string>();
                if (id.empty() || !seen.insert(id).second)
                    throw std::runtime_error("Duplicate or empty UUID");
                int owner = obj.value("actor", 0);
                if (owner && !p.find(owner))
                    throw std::runtime_error("Unknown referenced actor");
                s->progress = 60 + int(35 * seen.size() / list.size());
            }
        }
        s->progress = 100;
        return p;
    });
}
bool SceneJob::ready() const {
    return job.valid() && job.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}
void SceneJob::cancel() {
    if (state)
        state->cancel = true;
}
bool SceneJob::finish(Project &target) {
    if (!job.valid())
        throw std::logic_error("No pending scene");
    if (state->cancel) {
        job.wait();
        job = {};
        return false;
    }
    auto next = job.get();
    target = std::move(next);
    return true;
}

static fs::path contained(const fs::path &root, const fs::path &path) {
    auto absolute = fs::weakly_canonical(root / path);
    auto relative = absolute.lexically_relative(root);
    if (path.is_absolute() || relative.empty() || *relative.begin() == "..")
        throw std::invalid_argument("Outside asset root");
    return absolute;
}
fs::path Catalog::resolve(const std::string &key) const {
    auto path = contained(root, assets.at(key).at("file").get<std::string>());
    if (!fs::is_regular_file(path))
        throw std::runtime_error("Missing asset: " + key);
    return path;
}
std::vector<std::string> Catalog::reachable(const std::string &key) const {
    std::vector<std::string> list;
    std::set<std::string> visited;
    std::vector<std::string> todo{key};
    while (!todo.empty()) {
        auto k = todo.back();
        todo.pop_back();
        if (!visited.insert(k).second)
            continue;
        resolve(k);
        list.push_back(k);
        const auto &deps = assets.at(k).at("depends");
        if (!deps.is_array())
            throw std::invalid_argument("Expected dependency array");
        for (auto &id : deps)
            todo.push_back(id.get<std::string>());
    }
    return list;
}
void Catalog::move(const std::string &key, const fs::path &destination) {
    auto src = resolve(key), dst = contained(root, destination);
    if (fs::exists(dst))
        throw std::invalid_argument("Asset already exists");
    Json stage = assets;
    stage.at(key)["file"] = destination.generic_string();
    fs::create_directories(dst.parent_path());
    fs::rename(src, dst);
    assets.swap(stage);
    cache.clear();
}
std::shared_ptr<const std::string> Catalog::bytes(const std::string &key) {
    auto path = resolve(key);
    if (auto p = cache[key].lock())
        return p;
    auto p = std::make_shared<const std::string>(readText(path));
    cache[key] = p;
    return p;
}
size_t Catalog::resident() const {
    size_t count = 0;
    for (auto &[key, ref] : cache)
        if (auto p = ref.lock())
            count += p->size();
    return count;
}

void FixedClock::advance(double delta, const std::function<void(double)> &simulate, bool single) {
    if (!std::isfinite(delta) || !std::isfinite(scale) || delta < 0 || scale < 0 || scale > 8)
        throw std::invalid_argument("Invalid clock input");
    real += delta;
    if (paused) {
        if (single) {
            ++ticks;
            simulate(seconds());
        }
        return;
    }
    fraction += std::min(delta, .25) * scale / step;
    while (fraction + 1e-10 >= 1) {
        fraction = std::max(0., fraction - 1);
        ++ticks;
        simulate(seconds());
    }
}

static Json readSave(const fs::path &file) {
    auto doc = Json::parse(readText(file));
    auto version = doc.at("version").get<int>();
    if (version != 1 && version != 2)
        throw std::runtime_error("Unsupported save version");
    auto state = doc.at(version == 1 ? "data" : "state");
    if (!state.is_object())
        throw std::runtime_error("Invalid save");
    return state;
}
void SaveStore::save(const Json &data) const {
    if (!data.is_object() || data.dump().size() > 1024 * 1024)
        throw std::invalid_argument("Invalid save payload");
    fs::create_directories(fs::absolute(file).parent_path());
    if (fs::is_regular_file(file)) {
        bool valid = false;
        try {
            readSave(file);
            valid = true;
        } catch (const std::exception &) {
        }
        if (valid)
            writeText(file.string() + ".bak", readText(file));
    }
    writeText(file, Json{{"version", 2}, {"state", data}}.dump());
}
Json SaveStore::load() const {
    try {
        return readSave(file);
    } catch (const std::exception &) {
        return readSave(file.string() + ".bak");
    }
}

Config Config::read(const Project &p) {
    auto j = Json::parse(p.gameData);
    Config c;
    c.id = j.value("id", std::string{});
    if (c.id.size() > 64 ||
        c.id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") !=
            std::string::npos)
        throw std::invalid_argument("Invalid game identifier");
    c.startup = j.value("startup", "main");
    c.deadzone=j.value("deadzone",.18f);
    c.sensitivity=j.value("sensitivity",1.f);
    c.volume=j.value("volume",.6f);
    c.quality=j.value("quality",1);
    if(!(c.deadzone>=0 && c.deadzone<=.85f && c.sensitivity>=.1f && c.sensitivity<=3 &&
         c.quality>=0 && c.quality<=4 && c.volume>=0 && c.volume<=1))
        throw std::invalid_argument("Out of range game setting");
    if (j.contains("actions"))
        c.actions = j.at("actions").get<decltype(c.actions)>();
    for (auto &[key, codes] : c.actions)
        for (auto code : codes)
            if (code < 0 || code > 999)
                throw std::invalid_argument("Invalid input code for " + key);
    return c;
}
fs::path Config::saveFile() const {
    if (id.empty())
        return {};
    auto dir = std::getenv("GAZE_USER_DATA");
    if (dir && *dir)
        return fs::absolute(dir) / id / "save.json";
#ifdef _WIN32
    dir = std::getenv("LOCALAPPDATA");
    if (dir && *dir)
        return fs::path(dir) / "Gaze" / id / "save.json";
#else
    dir = std::getenv("XDG_DATA_HOME");
    if (dir && *dir)
        return fs::path(dir) / "gaze" / id / "save.json";
    dir = std::getenv("HOME");
    if (dir && *dir)
        return fs::path(dir) / ".local/share/gaze" / id / "save.json";
#endif
    return {};
}
} // namespace gaze::game
