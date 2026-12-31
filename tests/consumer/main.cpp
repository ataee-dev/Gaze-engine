#include <Scene.hpp>
#include <iostream>
int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    auto project = gaze::Project::read(argv[1]);
    gaze::Runtime session;
    if (!session.compile(project.script))
        return 1;
    auto frame = session.evaluate(project, .5f);
    if (frame.actors.empty() || !session.healthy())
        return 1;
    std::cout << project.title << " actors " << frame.actors.size() << '\n';
}
