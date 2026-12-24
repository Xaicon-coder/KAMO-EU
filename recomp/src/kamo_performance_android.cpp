// Android's part of the performance test (kamo_performance.h): a program, packaged among the app's
// libraries because Android runs programs from nowhere else, that plays the game's first seconds
// from the app's own libmain.so.
#include <dlfcn.h>
#include <libgen.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <string>

int main(int argc, char** argv) {
    // libmain.so needs the libraries next to it. The linker reads their folder when a program
    // starts, so this one starts again with it set.
    std::string self = argv[0];
    const std::string folder = dirname(self.data());
    const char* path = std::getenv("LD_LIBRARY_PATH");
    if (!path || folder != path) {
        if (std::getenv("KAMO_PERFORMANCE_STARTED")) return 1;  // never in circles
        setenv("KAMO_PERFORMANCE_STARTED", "1", 1);
        setenv("LD_LIBRARY_PATH", folder.c_str(), 1);
        execv(argv[0], argv);
        return 1;
    }
    void* game = dlopen((folder + "/libmain.so").c_str(), RTLD_NOW);
    using Main = int (*)(int, char**);
    const auto run = game ? reinterpret_cast<Main>(dlsym(game, "kamo_performance_main")) : nullptr;
    if (!run) {
        std::fprintf(stderr, "KAMO: %s\n", dlerror());
        return 1;
    }
    const int code = run(argc, argv);
    // Without the destructors of libraries made for an app with Java.
    std::fflush(nullptr);
    _exit(code);
}
