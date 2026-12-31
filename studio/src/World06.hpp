#pragma once
#include "Project.hpp"
#include <atomic>
#include <future>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <span>
#include <stdexcept>

namespace gaze::game {
using Json = nlohmann::json;
struct Handle {
    uint32_t slot = 0, generation = 0;
    bool operator==(const Handle &) const = default;
};
struct Entity {
    std::string uuid;
    int actor = 0;
    Json components = Json::object();
};
class World {
    struct Slot {
        uint32_t generation = 1;
        Entity value;
    };
    std::deque<Slot> slots;
    std::vector<uint32_t> free;
    std::map<std::string, Handle> identities;
    std::map<std::string, std::function<bool(const Json &)>> types;
    std::vector<Handle> order;
    std::string newId();
    Slot &checked(Handle);

  public:
    void define(std::string name, std::function<bool(const Json &)> check);
    Handle create(std::string uuid = {}, int actor = 0);
    void destroy(Handle);
    bool valid(Handle h) const;
    const Entity &get(Handle h) const;
    void put(Handle h, const std::string &kind, Json value);
    void remove(Handle h, const std::string &kind);
    Handle find(const std::string &uuid) const;
    size_t capacity() const { return slots.size(); }
    const std::vector<Handle> &entities() const { return order; }
    Json snapshot() const;
    void load(const Json &entities);
};

enum class Phase { Init, Enable, Update, Disable, Destroy };
class Lifecycle {
    World &w;
    std::deque<std::function<void()>> queue;
    std::vector<Handle> active;
    bool running = false;
    void flush();

  public:
    using Listener = std::function<void(Handle, Phase)>;
    Listener notify;
    explicit Lifecycle(World &world, Listener fn) : w(world), notify(std::move(fn)) {}
    void spawn(std::string uuid, int actor = 0);
    void destroy(Handle);
    void enable(Handle, bool);
    void tick();
};
Json instantiate(const Json &library, const Json &instance);

class SceneJob {
    struct State {
        std::atomic<int> progress{0};
        std::atomic<bool> cancel{false};
    };
    std::shared_ptr<State> state;
    std::future<Project> job;

  public:
    void begin(fs::path);
    int progress() const { return state ? state->progress.load() : 0; }
    bool ready() const;
    void cancel();
    bool finish(Project &target);
};

class Catalog {
    fs::path root;
    Json assets;
    std::map<std::string, std::weak_ptr<const std::string>> cache;
    fs::path resolve(const std::string &key) const;

  public:
    Catalog(fs::path base, Json records) : root(fs::canonical(base)), assets(std::move(records)) {}
    void move(const std::string &key, const fs::path &destination);
    std::vector<std::string> reachable(const std::string &key) const;
    std::shared_ptr<const std::string> bytes(const std::string &key);
    size_t resident() const;
    const Json &manifest() const { return assets; }
};

struct FixedClock {
    double real = 0, scale = 1, fraction = 0;
    uint64_t ticks = 0;
    bool paused = false;
    static constexpr double step = 1.0 / 60;
    double seconds() const { return ticks * step; }
    void advance(double dt, const std::function<void(double)> &simulate, bool single = false);
};

struct SaveStore {
    fs::path file;
    void save(const Json &state) const;
    Json load() const;
};

struct Config {
    std::string id, startup;
    float deadzone=.18f,sensitivity=1,volume=.6f;
    int quality=1;
    std::map<std::string, std::vector<int>> actions;
    static Config read(const Project &p);
    fs::path saveFile() const;
};
} // namespace gaze::game
