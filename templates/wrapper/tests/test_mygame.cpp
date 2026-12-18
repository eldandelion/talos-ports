#include "loader/talos_app.h"

#include <cstdio>

static int g_failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::fprintf(stderr, "FAIL: %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_failures++;                                                        \
        }                                                                        \
    } while (0)

int main() {
    char a0[] = "mygame-loader";
    char a1[] = "--help";
    char *argv[] = {a0, a1, nullptr};
    CHECK(talos_run_cli(2, argv, nullptr) == 0);
    if (g_failures) return 1;
    std::printf("mygame_tests: PASS\n");
    return 0;
}
