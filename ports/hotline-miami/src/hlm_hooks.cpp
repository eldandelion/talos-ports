#include "hlm_hooks.hpp"
#include "loader/talos_jni_ext.hpp"

#include <cstdio>
#include <cstring>

namespace {

const char *const k_hlm_libs[] = {
    "libfmodex.so",
    "libAmazonGamesJni.so",
    "libTestSuite.so",
};

const char *const k_hlm_denied_prefixes[] = {
    "com/google/android/gms/",
    "com/amazon/ags/",
    "tv/ouya/",
};

const m2_device_profile_t k_hlm_device_profile = {
    "SHIELD",
    "NVIDIA",
    "rk3326",
    "rk3326",
    "armeabi-v7a",
    "MRA58K",
    "6.0",
    "1.0",
    21,
};

HlmHooksState *g_hlm_state = nullptr;

} /* namespace */

void hlm_register_jni(void *raw_env, void *user_data) {
    HlmHooksState *state = static_cast<HlmHooksState *>(user_data);
    g_hlm_state = state;

    jnivm::ENV *env = talos_jni_env(raw_env);
    if (!env) return;

    auto tv_cl = env->GetClass("com/devolver/hlm1/TVActivity");

    tv_cl->Hook(env, "checkIfReady", +[](jnivm::ENV *e) -> std::shared_ptr<jnivm::String> {
        return talos_jni_make_string(e, "OK");
    });

    tv_cl->Hook(env, "getModel", +[](jnivm::ENV *e) -> std::shared_ptr<jnivm::String> {
        const std::string model = g_hlm_state ? g_hlm_state->model_name : std::string("ShieldPortable");
        return talos_jni_make_string(e, model);
    });

    tv_cl->Hook(env, "getGameControllersNumber", +[](jnivm::ENV *e) -> std::shared_ptr<jnivm::String> {
        return talos_jni_make_string(e, "1");
    });

    tv_cl->Hook(env, "getLang", +[](jnivm::ENV *e) -> std::shared_ptr<jnivm::String> {
        const std::string lang = g_hlm_state ? g_hlm_state->lang : std::string("en");
        return talos_jni_make_string(e, lang);
    });

    tv_cl->Hook(env, "getOuyaData", +[](jnivm::ENV *e, std::shared_ptr<jnivm::String> key) -> std::shared_ptr<jnivm::String> {
        if (!key || !g_hlm_state) return nullptr;
        std::lock_guard<std::mutex> lock(g_hlm_state->ouya_mtx);
        auto it = g_hlm_state->ouya_data.find(*key);
        if (it == g_hlm_state->ouya_data.end()) return nullptr;
        return talos_jni_make_string(e, it->second);
    });

    tv_cl->Hook(env, "storeOuyaData", +[](std::shared_ptr<jnivm::String> key, std::shared_ptr<jnivm::String> val) {
        if (!key || !g_hlm_state) return;
        std::lock_guard<std::mutex> lock(g_hlm_state->ouya_mtx);
        g_hlm_state->ouya_data[*key] = talos_jni_str_or(val);
    });

    tv_cl->Hook(env, "hideToasts", +[](jnivm::ENV *e) -> std::shared_ptr<jnivm::String> {
        return talos_jni_make_string(e, "OK");
    });

    tv_cl->Hook(env, "terminateApp", +[](jnivm::ENV *e) -> std::shared_ptr<jnivm::String> {
        jni_m2_request_quit();
        return talos_jni_make_string(e, "OK!");
    });
}

void hlm_filter_input(m2_input_event_t *ev, void *user_data) {
    (void)user_data;
    if (!ev || ev->type != M2_INPUT_KEY) return;
    /* Remap standard GameController START/SELECT to Android MENU/BACK expected by libTestSuite.so. */
    if (ev->keycode == M5_KEYCODE_BUTTON_START) {
        ev->keycode = 82; /* AKEYCODE_MENU */
    } else if (ev->keycode == M5_KEYCODE_BUTTON_SELECT) {
        ev->keycode = 4;  /* AKEYCODE_BACK */
    }
}

int hlm_parse_arg(int argc, char **argv, int index, void *user_data) {
    HlmHooksState *state = static_cast<HlmHooksState *>(user_data);
    if (!state || index >= argc) return 0;
    if (std::strcmp(argv[index], "--model") == 0) {
        if (index + 1 >= argc) {
            std::fprintf(stderr, "Missing value for --model\n");
            return -1;
        }
        state->model_name = argv[index + 1];
        return 2;
    }
    if (std::strcmp(argv[index], "--lang") == 0) {
        if (index + 1 >= argc) {
            std::fprintf(stderr, "Missing value for --lang\n");
            return -1;
        }
        state->lang = argv[index + 1];
        return 2;
    }
    return 0;
}

void hlm_print_usage(FILE *out, const char *prog, void *user_data) {
    (void)prog;
    (void)user_data;
    std::fprintf(out,
                 "\nHotline Miami Options:\n"
                 "  --model <name>        Reported TVActivity.getModel() (default ShieldPortable)\n"
                 "  --lang <code>         Reported TVActivity.getLang() (default en)\n");
}

void hlm_init_profile(talos_game_profile_t *out_profile, HlmHooksState *state) {
    if (!out_profile) return;
    std::memset(out_profile, 0, sizeof(*out_profile));
    out_profile->app_name = "Hotline Miami";
    out_profile->package_name = "com.devolver.hlm1";
    out_profile->activity_class = "com/devolver/hlm1/TVActivity";
    out_profile->version_code = 9;
    out_profile->version_name = "1.61";
    out_profile->default_width = 480;
    out_profile->default_height = 320;
    out_profile->default_dpi = 160;
    out_profile->default_gles_major = 2;
    out_profile->runtime_mode = M2_RUNTIME_NATIVE_ACTIVITY;
    out_profile->default_libs = k_hlm_libs;
    out_profile->default_lib_count = sizeof(k_hlm_libs) / sizeof(k_hlm_libs[0]);
    out_profile->default_lib_dir = "./runtime/lib";
    out_profile->default_assets_dir = "./runtime/assets";
    out_profile->default_obb_path = "./runtime/obb/main.1.com.devolver.hlm1.obb";
    out_profile->gamepad_name = "NVIDIA Controller";
    out_profile->right_stick_mode = M5_RSTICK_Z_RZ;
    out_profile->device_profile = &k_hlm_device_profile;
    out_profile->denied_class_prefixes = k_hlm_denied_prefixes;
    out_profile->denied_class_prefix_count =
        sizeof(k_hlm_denied_prefixes) / sizeof(k_hlm_denied_prefixes[0]);
    out_profile->on_register_jni = hlm_register_jni;
    out_profile->on_filter_input = hlm_filter_input;
    out_profile->on_parse_arg = hlm_parse_arg;
    out_profile->print_extra_usage = hlm_print_usage;
    out_profile->user_data = state;
}

void hlm_configure_m2(m2_config_t *out_cfg, HlmHooksState *state) {
    if (!out_cfg) return;
    std::memset(out_cfg, 0, sizeof(*out_cfg));
    out_cfg->runtime_mode = M2_RUNTIME_NATIVE_ACTIVITY;
    out_cfg->package_name = "com.devolver.hlm1";
    out_cfg->activity_class = "com/devolver/hlm1/TVActivity";
    out_cfg->version_code = 9;
    out_cfg->version_name = "1.61";
    out_cfg->display_width = 480;
    out_cfg->display_height = 320;
    out_cfg->display_dpi = 160;
    out_cfg->device_profile = &k_hlm_device_profile;
    out_cfg->denied_class_prefixes = k_hlm_denied_prefixes;
    out_cfg->denied_class_prefix_count =
        sizeof(k_hlm_denied_prefixes) / sizeof(k_hlm_denied_prefixes[0]);
    out_cfg->on_register_jni = hlm_register_jni;
    out_cfg->on_filter_input = hlm_filter_input;
    out_cfg->hook_user_data = state;
}
