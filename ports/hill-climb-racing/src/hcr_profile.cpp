#include "hcr_profile.hpp"
#include "hcr_hooks.hpp"

#include <cstring>

namespace {

const char *const k_hcr_libs[] = {"libgame.so", "libjs.so", "libadcolony.so"};
constexpr size_t k_hcr_lib_count = sizeof(k_hcr_libs) / sizeof(k_hcr_libs[0]);

} // namespace

const char *const *hcr_default_libs(size_t *count) {
    if (count) *count = k_hcr_lib_count;
    return k_hcr_libs;
}

void hcr_fill_profile(talos_game_profile_t *profile) {
    if (!profile) return;
    std::memset(profile, 0, sizeof(*profile));

    /* Hill Climb Racing 1.37.2 (com.fingersoft.hillclimb), Cocos2d-x release build. */
    profile->app_name = "Hill Climb Racing";
    profile->package_name = "com.fingersoft.hillclimb";
    profile->activity_class = "com.fingersoft.game.MainActivity";
    profile->version_code = 197;
    profile->version_name = "1.37.2";

    /* 480x320 (3:2) matches the RG351P panel and the game's native landscape layout. */
    profile->default_width = 480;
    profile->default_height = 320;
    profile->default_dpi = 160;

    profile->default_libs = k_hcr_libs;
    profile->default_lib_count = k_hcr_lib_count;

    profile->runtime_mode = M2_RUNTIME_COCOS2DX;
    profile->on_register_jni = &hcr_register_jni_hooks;
}
