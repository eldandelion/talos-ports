#include "loader/talos_app.h"

int main(int argc, char **argv) {
    static const char *const k_libs[] = {"libmain.so", "libunity.so", "libil2cpp.so"};
    talos_game_profile_t profile{};
    profile.app_name = "My Game";
    profile.package_name = "com.vendor.mygame";
    profile.activity_class = "com/vendor/mygame/MainActivity";
    profile.version_code = 1;
    profile.version_name = "1.0.0";
    profile.default_width = 480;
    profile.default_height = 320;
    profile.default_dpi = 160;
    profile.default_libs = k_libs;
    profile.default_lib_count = 3;
    return talos_run_cli(argc, argv, &profile);
}
