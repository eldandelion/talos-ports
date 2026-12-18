#ifndef TALOS_SHADOWGUN_HOOKS_HPP
#define TALOS_SHADOWGUN_HOOKS_HPP

#include "loader/m2_runtime.h"
#include "loader/talos_app.h"
#include <string>

struct ShadowgunHooksState {
    bool        keep_occlusion_culling = false;
    std::string perm_game_object;
    std::string gpg_cb_object;
};

/* Populate a Talos CLI game profile configured for Shadowgun 1.7.0 (ARMv7). */
void shadowgun_init_profile(talos_game_profile_t *profile, ShadowgunHooksState *state);

/* Populate Shadowgun-specific fields of an m2_config_t directly (used by tests). */
void shadowgun_configure_m2(m2_config_t *cfg, ShadowgunHooksState *state);

/* Apply dynamic Umbra 64x64 Z-test bypass on libunity.so unless keep_occlusion_culling is set. */
int shadowgun_on_modules_loaded(so_module *mods, size_t mod_count, void *user_data);

/* Register Madfinger Android/Google Play JNI plugin bridges with libjnivm. */
void shadowgun_on_register_jni(void *jnivm_env, void *user_data);

#endif /* TALOS_SHADOWGUN_HOOKS_HPP */
