#include "Scene.hpp"
#include <iostream>
using namespace gaze;
int main(int argc, char **argv) try {
    if (argc < 3)
        throw std::invalid_argument(
            "gaze-cli check|migrate|bundle|replay PROJECT [OUT | linux|windows OUT | SPEC PNG]");
    auto p = Project::read(fs::absolute(argv[2]));
    std::string op = argv[1];
    Runtime session;
    if ((op == "check" || op == "bundle") && !session.compileProject(p))
        throw std::runtime_error(session.messages.back());
    if (op == "replay" && argc == 5) {
        replay(p, argv[3], argv[4]);
    } else if (op == "bundle" && argc == 5) {
        std::string platform = argv[3];
        if (platform != "windows" && platform != "linux")
            throw std::invalid_argument("Expected windows or linux");
        bundle(p, fs::absolute(argv[0]).parent_path(), fs::absolute(argv[4]), platform == "windows");
    } else if (op == "migrate" && argc == 4) {
        if (fs::exists(argv[3]))
            throw std::runtime_error("Choose a new project file");
        p.save(argv[3]);
        Project::read(argv[3]);
    } else if (op == "check" && argc == 3) {
        auto data = assemble(p);
        std::cout << data.batches.size() << " mesh batches\n";
    } else
        throw std::invalid_argument("Unknown command or invalid arguments");
    std::cout << p.title << " / " << p.actors.size() << " actors\n";
} catch (const std::exception &error) {
    std::cerr << "gaze-cli: " << error.what() << '\n';
    return 1;
}
