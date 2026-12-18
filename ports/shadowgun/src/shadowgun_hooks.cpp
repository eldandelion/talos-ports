#include "shadowgun_hooks.hpp"
#include "loader/talos_jni_ext.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sys/mman.h>
#include <unistd.h>

namespace {

const char *const k_shadowgun_libs[] = {
    "libmain.so",
    "libunity.so",
    "libil2cpp.so",
};

const m2_device_profile_t k_shadowgun_device_profile = {
    "RG351P",
    "Anbernic",
    "rk3326",
    "rk3326",
    "armeabi-v7a",
    "MRA58K",
    "6.0",
    "1.0",
    23,
};

const m2_unity_setting_t k_shadowgun_unity_settings[] = {
    {"1a322dc26c4c0d0ff018c6bbde9cf173", M2_SETTING_BOOL, 1, 0, nullptr},
};

so_module *find_module_basename(so_module *mods, size_t mod_count, const char *basename) {
    if (!mods || !basename) return nullptr;
    for (size_t i = 0; i < mod_count; i++) {
        const char *slash = std::strrchr(mods[i].name, '/');
        const char *name = slash ? slash + 1 : mods[i].name;
        if (std::strcmp(name, basename) == 0) {
            return &mods[i];
        }
    }
    return nullptr;
}

/* Bypass broken Umbra 64x64 Z-test for dynamic renderers/LODGroups on ARMv7,
 * leaving static Tome PVS occlusion culling (List 0) active. */
void patch_unity_dynamic_umbra_cull(so_module *unity) {
    if (!unity || !unity->load_base || unity->map_size <= 0x162820u) return;
    struct PatchSite {
        uint32_t off;
        uint32_t orig;
        uint32_t patched;
    };
    static const PatchSite k_sites[] = {
        { 0x12f7b0u, 0x0a000005u, 0xea000005u }, /* Dynamic lists 1..4 -> FrustumPlanes::CullAABBs */
        { 0x1627c8u, 0x0a000024u, 0xea000024u }, /* LODGroup Case 1 -> NEON frustum fallback */
        { 0x16281cu, 0x0a00002cu, 0xea00002cu }, /* LODGroup Case 3 -> frustum fallback */
    };
    for (const auto &site : k_sites) {
        uint32_t cur = *(volatile uint32_t *)(unity->load_base + site.off);
        if (cur != site.orig) {
            std::fprintf(stderr, "[Shadowgun] WARN: unexpected libunity.so opcode at 0x%x: 0x%08x (expected 0x%08x)\n",
                         site.off, cur, site.orig);
            return;
        }
    }
    long psize_raw = ::sysconf(_SC_PAGESIZE);
    uintptr_t pmask = (uintptr_t)((psize_raw > 0 ? psize_raw : 4096) - 1);
    size_t psize = (size_t)(pmask + 1u);
    for (const auto &site : k_sites) {
        uintptr_t addr = unity->load_base + site.off;
        uintptr_t page = addr & ~pmask;
        if (::mprotect((void *)page, psize, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
            std::perror("[Shadowgun] mprotect RWX failed for Umbra patch");
            return;
        }
        *(volatile uint32_t *)addr = site.patched;
        __builtin___clear_cache((char *)addr, (char *)addr + sizeof(uint32_t));
        ::mprotect((void *)page, psize, PROT_READ | PROT_EXEC);
    }
    std::printf("[Shadowgun] Patched dynamic Umbra culling -> frustum fallback (static PVS preserved)\n");
}

int parse_shadowgun_arg(int argc, char **argv, int index, void *user_data) {
    (void)argc;
    auto *state = static_cast<ShadowgunHooksState *>(user_data);
    if (std::strcmp(argv[index], "--occlusion-culling") == 0) {
        if (state) state->keep_occlusion_culling = true;
        return 1;
    }
    return 0;
}

void print_shadowgun_extra_usage(FILE *out, const char *prog, void *user_data) {
    (void)prog;
    (void)user_data;
    std::fprintf(out,
                 "\nShadowgun Options:\n"
                 "  --occlusion-culling   Keep stock dynamic Umbra 64x64 Z-test instead of frustum fallback\n");
}

} /* namespace */

int shadowgun_on_modules_loaded(so_module *mods, size_t mod_count, void *user_data) {
    auto *state = static_cast<ShadowgunHooksState *>(user_data);
    if (!state || !state->keep_occlusion_culling) {
        so_module *unity = find_module_basename(mods, mod_count, "libunity.so");
        if (unity) {
            patch_unity_dynamic_umbra_cull(unity);
        }
    }
    return 0;
}

void shadowgun_on_register_jni(void *jnivm_env, void *user_data) {
    jnivm::ENV *env = talos_jni_env(jnivm_env);
    auto *state = static_cast<ShadowgunHooksState *>(user_data);
    if (!env) return;

    if (state) {
        state->perm_game_object.clear();
        state->gpg_cb_object.clear();
    }

    auto perm_cl = env->GetClass("com/madfingergames/androidpermissions/PermissionsActivity");
    perm_cl->Hook(env, "init", [state](std::shared_ptr<jnivm::String> go) {
        if (state) state->perm_game_object = talos_jni_str_or(go);
    });
    perm_cl->Hook(env, "checkPermissions",
                  +[](jnivm::ENV *e, jint,
                      std::shared_ptr<jnivm::Array<jnivm::String>> perms) -> std::shared_ptr<jnivm::Array<jint>> {
                      jsize n = perms ? perms->getSize() : 0;
                      auto arr = std::make_shared<jnivm::Array<jint>>(n);
                      if (n > 0 && arr->getArray()) std::memset(arr->getArray(), 0, (size_t)n * sizeof(jint));
                      arr->clazz = e->GetClass("[I");
                      return arr;
                  });
    perm_cl->Hook(env, "requestPermissions",
                  [state](jnivm::ENV *e, jint req_id, std::shared_ptr<jnivm::Array<jnivm::String>>) {
                      if (state && !state->perm_game_object.empty()) {
                          char buf[32];
                          std::snprintf(buf, sizeof(buf), "%d", (int)req_id);
                          talos_jni_send_unity_message(e, state->perm_game_object.c_str(),
                                                       "OnPermissionsResult", buf);
                      }
                  });
    perm_cl->Hook(env, "isRequestReady", +[](jint) -> jboolean { return JNI_TRUE; });
    perm_cl->Hook(env, "getGrantedResults", +[](jnivm::ENV *e, jint) -> std::shared_ptr<jnivm::Array<jint>> {
        auto arr = std::make_shared<jnivm::Array<jint>>(4);
        if (arr->getArray()) std::memset(arr->getArray(), 0, 4 * sizeof(jint));
        arr->clazz = e->GetClass("[I");
        return arr;
    });

    auto cr_cl = env->GetClass("com/madfingergames/crashreporter/CrashReporter");
    cr_cl->Hook(env, "Init", +[](std::shared_ptr<jnivm::String>) {});

    auto cb_cl = env->GetClass("com/madfingergames/googleplaygames/UnityCallbacks");
    cb_cl->Hook(env, "init", [state](std::shared_ptr<jnivm::String> go) {
        if (state) state->gpg_cb_object = talos_jni_str_or(go);
    });

    auto gpg_cl = env->GetClass("com/madfingergames/googleplaygames/API");
    gpg_cl->Hook(env, "isPlayServicesAvailable", +[]() -> jboolean { return JNI_FALSE; });
    gpg_cl->Hook(env, "isConnecting", +[]() -> jboolean { return JNI_FALSE; });
    gpg_cl->Hook(env, "isConnected", +[]() -> jboolean { return JNI_FALSE; });
    gpg_cl->Hook(env, "connect", [state](jnivm::ENV *e) {
        if (state && !state->gpg_cb_object.empty()) {
            talos_jni_send_unity_message(e, state->gpg_cb_object.c_str(), "_OnConnect", "false");
        }
    });
    gpg_cl->Hook(env, "disconnect", +[]() {});
    gpg_cl->Hook(env, "resolvePlayServicesAvailabilityError", [state](jnivm::ENV *e) {
        if (state && !state->gpg_cb_object.empty()) {
            talos_jni_send_unity_message(e, state->gpg_cb_object.c_str(),
                                         "_OnResolvePlayServicesAvailability", "false");
        }
    });

    auto gp_cl = env->GetClass("com/madfingergames/googleplaygames/Player");
    gp_cl->Hook(env, "getPlayerId", +[](jnivm::ENV *e) { return talos_jni_make_string(e, ""); });
    gp_cl->Hook(env, "getName", +[](jnivm::ENV *e) { return talos_jni_make_string(e, ""); });
    gp_cl->Hook(env, "getTitle", +[](jnivm::ENV *e) { return talos_jni_make_string(e, ""); });
    gp_cl->Hook(env, "getDisplayName", +[](jnivm::ENV *e) { return talos_jni_make_string(e, ""); });
    gp_cl->Hook(env, "getHiResImgUri", +[](jnivm::ENV *e) { return talos_jni_make_string(e, ""); });
    gp_cl->Hook(env, "getIconUri", +[](jnivm::ENV *e) { return talos_jni_make_string(e, ""); });

    auto gg_cl = env->GetClass("com/madfingergames/googleplaygames/Google");
    gg_cl->Hook(env, "getAccountId", +[](jnivm::ENV *e) { return talos_jni_make_string(e, ""); });
    gg_cl->Hook(env, "getAccessToken", +[](jnivm::ENV *e) { return talos_jni_make_string(e, ""); });
    gg_cl->Hook(env, "getServerAuthCode", +[](jnivm::ENV *e) { return talos_jni_make_string(e, ""); });

    auto ga_cl = env->GetClass("com/madfingergames/googleplaygames/Achievements");
    ga_cl->Hook(env, "load", +[]() {});
    ga_cl->Hook(env, "unlock", +[](std::shared_ptr<jnivm::String>) {});
    ga_cl->Hook(env, "reveal", +[](std::shared_ptr<jnivm::String>) {});
    ga_cl->Hook(env, "set", +[](std::shared_ptr<jnivm::String>, jint) {});
    ga_cl->Hook(env, "increment", +[](std::shared_ptr<jnivm::String>, jint) {});
    ga_cl->Hook(env, "showUI", +[]() {});

    (void)env->GetClass("com/madfingergames/googleplaygames/UnityPlayerActivityProxy");
}

void shadowgun_configure_m2(m2_config_t *cfg, ShadowgunHooksState *state) {
    if (!cfg) return;
    cfg->package_name = "com.madfingergames.shadowgun";
    cfg->activity_class = "com/madfingergames/unityplayer/MFUnityPlayerActivity";
    cfg->version_code = 170000014;
    cfg->version_name = "1.7.0";
    cfg->display_width = 480;
    cfg->display_height = 320;
    cfg->display_dpi = 160;
    cfg->il2cpp_lib_name = "libil2cpp.so";
    cfg->device_profile = &k_shadowgun_device_profile;
    cfg->extra_settings = k_shadowgun_unity_settings;
    cfg->extra_setting_count = sizeof(k_shadowgun_unity_settings) / sizeof(k_shadowgun_unity_settings[0]);
    cfg->on_modules_loaded = shadowgun_on_modules_loaded;
    cfg->on_register_jni = shadowgun_on_register_jni;
    cfg->hook_user_data = state;
}

void shadowgun_init_profile(talos_game_profile_t *profile, ShadowgunHooksState *state) {
    if (!profile) return;
    std::memset(profile, 0, sizeof(*profile));
    profile->app_name = "Shadowgun";
    profile->package_name = "com.madfingergames.shadowgun";
    profile->activity_class = "com/madfingergames/unityplayer/MFUnityPlayerActivity";
    profile->version_code = 170000014;
    profile->version_name = "1.7.0";
    profile->default_width = 480;
    profile->default_height = 320;
    profile->default_dpi = 160;
    profile->default_libs = k_shadowgun_libs;
    profile->default_lib_count = sizeof(k_shadowgun_libs) / sizeof(k_shadowgun_libs[0]);
    profile->default_lib_dir = "./inspection_output/extracted/lib/armeabi-v7a";
    profile->default_apk_path = "./SHADOWGUN-v1+7+0+Mali.apk";
    profile->default_obb_path = "./runtime/obb/main.170000014.com.madfingergames.shadowgun.obb";
    profile->il2cpp_lib_name = "libil2cpp.so";
    profile->gamepad_name = "Microsoft X-Box 360 pad";
    profile->right_stick_mode = M5_RSTICK_RX_RY;
    profile->device_profile = &k_shadowgun_device_profile;
    profile->extra_settings = k_shadowgun_unity_settings;
    profile->extra_setting_count = sizeof(k_shadowgun_unity_settings) / sizeof(k_shadowgun_unity_settings[0]);
    profile->on_modules_loaded = shadowgun_on_modules_loaded;
    profile->on_register_jni = shadowgun_on_register_jni;
    profile->on_parse_arg = parse_shadowgun_arg;
    profile->print_extra_usage = print_shadowgun_extra_usage;
    profile->user_data = state;
}
