// Android's part of the performance test (kamo_performance.h): a program, packaged among the app's
// libraries because Android runs programs from nowhere else, that plays the game's first seconds
// from the app's own libmain.so. In C: the C++ library is one of those it cannot find at first.
#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char** argv) {
    char folder[PATH_MAX];
    char library[PATH_MAX];
    const char* slash = strrchr(argv[0], '/');
    if (!slash || snprintf(folder, sizeof(folder), "%.*s", (int)(slash - argv[0]), argv[0]) >= (int)sizeof(folder) ||
        snprintf(library, sizeof(library), "%s/libmain.so", folder) >= (int)sizeof(library))
        return 1;
    // libmain.so needs the libraries next to it. The linker reads their folder when a program
    // starts, so this one starts again with it set.
    const char* path = getenv("LD_LIBRARY_PATH");
    if (!path || strcmp(folder, path) != 0) {
        if (getenv("KAMO_PERFORMANCE_STARTED")) return 1;  // never in circles
        setenv("KAMO_PERFORMANCE_STARTED", "1", 1);
        setenv("LD_LIBRARY_PATH", folder, 1);
        execv(argv[0], argv);
        return 1;
    }
    void* game = dlopen(library, RTLD_NOW);
    int (*run)(int, char**) = game ? (int (*)(int, char**))dlsym(game, "kamo_performance_main") : NULL;
    if (!run) {
        fprintf(stderr, "KAMO: %s\n", dlerror());
        return 1;
    }
    const int code = run(argc, argv);
    // Without the destructors of libraries made for an app with Java.
    fflush(NULL);
    _exit(code);
}
