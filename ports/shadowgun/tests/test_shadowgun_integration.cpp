#include "shadowgun_hooks.hpp"
#include "loader/abi_bionic.h"
#include "loader/m2_runtime.h"
#include "loader/m3_graphics.h"
#include "loader/m4_audio.h"
#include "loader/m5_input.h"
#include "loader/so_util.h"

#include <SDL.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ftw.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#define TEST_CHECK(cond)                                                          \
    do {                                                                          \
        if (!(cond)) {                                                            \
            std::fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            std::abort();                                                         \
        }                                                                         \
    } while (0)

namespace {

int rm_nftw_cb(const char *fpath, const struct stat *, int, struct FTW *) {
    return ::remove(fpath);
}

void rm_rf_dir(const char *path) {
    if (!path || !*path) return;
    ::nftw(path, rm_nftw_cb, 32, FTW_DEPTH | FTW_PHYS);
}

std::string make_temp_dir(const char *prefix) {
    char tpl[256];
    std::snprintf(tpl, sizeof(tpl), "/tmp/%s_XXXXXX", prefix);
    char *dir = ::mkdtemp(tpl);
    TEST_CHECK(dir != nullptr);
    return std::string(dir);
}

int g_boot_poll_count = 0;
int g_before_read_ok = 0;
int g_camera_axes_ok = 0;
int g_camera_occ_on_ok = 0;
std::vector<uint8_t> g_before_rgba;
so_module *g_live_il2cpp = nullptr;

void check_unity_camera_axes(void) {
    if (!g_live_il2cpp) return;
    typedef void *(*resolve_icall_t)(const char *);
    typedef void *(*str_new_t)(const char *);
    typedef uint32_t (ABI_SOFTFP *get_axis_t)(void *);
    typedef uint32_t (ABI_SOFTFP *get_gpad_axis_t)(void *, int32_t);
    auto resolve = (resolve_icall_t)so_symbol(g_live_il2cpp, "il2cpp_resolve_icall");
    auto snew = (str_new_t)so_symbol(g_live_il2cpp, "il2cpp_string_new");
    if (!resolve || !snew) return;
    auto fn_axis = (get_axis_t)resolve("UnityEngine.Input::GetAxisRaw(System.String)");
    auto fn_gpad = (get_gpad_axis_t)(g_live_il2cpp->load_base + 0x2569a8u);
    auto u2f = [](uint32_t b) { float f = 0.0f; std::memcpy(&f, &b, 4); return f; };
    if (!fn_axis) return;
    float hv = u2f(fn_axis(snew("HorizontalView")));
    float vv = u2f(fn_axis(snew("VerticalView")));
    float g10 = u2f(fn_gpad(nullptr, 10));
    float g11 = u2f(fn_gpad(nullptr, 11));
    if (hv > 0.5f && vv < -0.5f && g10 > 0.5f && std::fabs(g11) > 0.5f) {
        g_camera_axes_ok = 1;
    }
    auto cam_main = (void *(ABI_SOFTFP *)(void))resolve("UnityEngine.Camera::get_main()");
    auto cam_occ = (int (ABI_SOFTFP *)(void *))resolve("UnityEngine.Camera::get_useOcclusionCulling()");
    if (cam_main && cam_occ) {
        void *cm = cam_main();
        if (cm && cam_occ(cm) == 1) {
            g_camera_occ_on_ok = 1;
        }
    }
}

void shadowgun_test_frame_poll(int *out_quit) {
    m5_input_poll_sdl_events(out_quit);
    g_boot_poll_count++;

    if (g_boot_poll_count == 14) {
        g_before_rgba.resize(480u * 320u * 4u, 0);
        int w = 0, h = 0;
        g_before_read_ok =
            (m3_graphics_read_last_frame_rgba(g_before_rgba.data(), g_before_rgba.size(), &w, &h) == 0 &&
             w == 480 && h == 320) ? 1 : 0;
        SDL_Event ev{};
        ev.type = SDL_CONTROLLERAXISMOTION;
        ev.caxis.axis = SDL_CONTROLLER_AXIS_LEFTX;
        ev.caxis.value = 16384;
        SDL_PushEvent(&ev);
        ev.caxis.axis = SDL_CONTROLLER_AXIS_RIGHTX;
        ev.caxis.value = 24000;
        SDL_PushEvent(&ev);
        ev.caxis.axis = SDL_CONTROLLER_AXIS_RIGHTY;
        ev.caxis.value = -24000;
        SDL_PushEvent(&ev);
    } else if (g_boot_poll_count == 16) {
        check_unity_camera_axes();
    } else if (g_boot_poll_count == 18) {
        m5_input_push_key(1, M5_SOURCE_GAMEPAD | M5_SOURCE_DPAD, M5_ACTION_DOWN, M5_KEYCODE_DPAD_RIGHT, 0);
    } else if (g_boot_poll_count == 20) {
        m5_input_push_key(1, M5_SOURCE_GAMEPAD | M5_SOURCE_DPAD, M5_ACTION_UP, M5_KEYCODE_DPAD_RIGHT, 0);
        m5_input_push_touch(M5_ACTION_DOWN, 0, 208.0f, 252.0f);
    } else if (g_boot_poll_count == 22) {
        m5_input_push_touch(M5_ACTION_UP, 0, 208.0f, 252.0f);
        m5_input_push_joy_axis(1, M5_AXIS_X, 0.0f);
        m5_input_push_joy_axis(1, M5_AXIS_RX, 0.0f);
        m5_input_push_joy_axis(1, M5_AXIS_RY, 0.0f);
    } else if (g_boot_poll_count == 26) {
        m5_input_push_key(1, M5_SOURCE_GAMEPAD, M5_ACTION_DOWN, M5_KEYCODE_BUTTON_B, 0);
    } else if (g_boot_poll_count == 28) {
        m5_input_push_key(1, M5_SOURCE_GAMEPAD, M5_ACTION_UP, M5_KEYCODE_BUTTON_B, 0);
    }
}

void test_shadowgun_live_boot_and_injection(void) {
    const char *base_env = std::getenv("SHADOWGUN_ASSETS_DIR");
    std::string base = (base_env && *base_env) ? base_env : ".";

    std::string lib_dir = base + "/inspection_output/extracted/lib/armeabi-v7a";
    if (::access((lib_dir + "/libunity.so").c_str(), R_OK) != 0) {
        lib_dir = base + "/lib";
    }
    std::string apk_path = base + "/SHADOWGUN-v1+7+0+Mali.apk";
    std::string obb_path = base + "/runtime/obb/main.170000014.com.madfingergames.shadowgun.obb";
    if (::access(obb_path.c_str(), R_OK) != 0) {
        obb_path = base + "/main.170000014.com.madfingergames.shadowgun.obb";
    }

    if (::access((lib_dir + "/libunity.so").c_str(), R_OK) != 0 ||
        ::access(apk_path.c_str(), R_OK) != 0 ||
        ::access(obb_path.c_str(), R_OK) != 0) {
        std::printf("[SKIP] test_shadowgun_live_boot_and_injection (APK/OBB/libs absent under '%s')\n",
                    base.c_str());
        return;
    }

    std::string data_dir = make_temp_dir("sg_int_boot");

    m3_graphics_config_t gcfg{};
    gcfg.width = 480;
    gcfg.height = 320;
    gcfg.gles_major = 3;
    gcfg.vsync = 0;
    gcfg.fullscreen = 0;
    gcfg.backend = M3_BACKEND_MESA_SURFACELESS;
    gcfg.capture_last_rgba = 1;
    gcfg.window_title = "Shadowgun";
    TEST_CHECK(m3_graphics_init(&gcfg) == 0);

    size_t n_egl = 0;
    const so_default_dynlib *egl_tbl = m3_graphics_get_dynlib_entries(&n_egl);
    TEST_CHECK(talos_dynlib_register(egl_tbl, n_egl) == 0);

    m4_audio_config_t acfg{};
    acfg.backend = M4_AUDIO_SDL2_DUMMY;
    acfg.sample_rate_hz = 44100;
    acfg.channels = 2;
    acfg.buffer_frames = 512;
    TEST_CHECK(m4_audio_init(&acfg) == 0);

    m5_input_config_t icfg{};
    icfg.width = 480;
    icfg.height = 320;
    icfg.stick_deadzone = 0.08f;
    icfg.enable_sdl = 1;
    icfg.virtual_gamepad = 1;
    icfg.gamepad_name = "Microsoft X-Box 360 pad";
    icfg.right_stick_mode = M5_RSTICK_RX_RY;
    TEST_CHECK(m5_input_init(&icfg) == 0);

    ShadowgunHooksState state;
    m2_config_t cfg{};
    shadowgun_configure_m2(&cfg, &state);
    cfg.lib_dir = lib_dir.c_str();
    cfg.apk_path = apk_path.c_str();
    cfg.obb_path = obb_path.c_str();
    cfg.data_dir = data_dir.c_str();
    cfg.frames = 35;
    cfg.use_external_egl = 1;
    cfg.on_frame_poll = shadowgun_test_frame_poll;
    cfg.get_swap_count = m3_graphics_get_swap_count;
    cfg.get_draw_count = m3_graphics_get_draw_count;
    cfg.pop_input_event = m5_input_pop_event;
    cfg.pop_focus_event = m5_input_pop_focus_event;
    cfg.is_gamepad_present = m5_input_is_gamepad_present;
    cfg.get_gamepad_name = m5_input_get_gamepad_name;
    cfg.on_input_injected = m5_input_notify_injected;

    g_boot_poll_count = 0;
    g_before_read_ok = 0;
    g_camera_axes_ok = 0;
    g_camera_occ_on_ok = 0;
    g_before_rgba.clear();
    abi_reset_storage_stats();
    TEST_CHECK(jni_m2_init(&cfg) == 0);

    size_t n_tbl = 0;
    const so_default_dynlib *tbl = talos_get_dynlib(&n_tbl);
    so_module mods[3]{};
    const char *names[3] = {"libmain.so", "libunity.so", "libil2cpp.so"};
    for (int i = 0; i < 3; i++) {
        char path[512];
        std::snprintf(path, sizeof(path), "%s/%s", cfg.lib_dir, names[i]);
        TEST_CHECK(so_load(&mods[i], path, 0) == 0);
        TEST_CHECK(so_relocate(&mods[i]) == 0);
        TEST_CHECK(so_resolve(&mods[i], tbl, n_tbl, 1) == 0);
        TEST_CHECK(so_finalize_protections(&mods[i]) == 0);
    }
    for (int i = 0; i < 3; i++) {
        so_initialize(&mods[i]);
    }
    g_live_il2cpp = &mods[2];

    TEST_CHECK(jni_m2_boot_and_run(mods, 3, &cfg) == 0);
    TEST_CHECK(jni_m2_get_rendered_frames() == 35);
    TEST_CHECK(m3_graphics_get_swap_count() >= 35);
    TEST_CHECK(m3_graphics_get_draw_count() > 200);
    TEST_CHECK(g_before_read_ok == 1);
    TEST_CHECK(g_camera_axes_ok == 1);
    TEST_CHECK(g_camera_occ_on_ok == 1);
    TEST_CHECK(*(uint32_t *)(mods[1].load_base + 0x12f7b0u) == 0xea000005u);

    std::vector<uint8_t> after_rgba(480u * 320u * 4u, 0);
    int w = 0, h = 0;
    TEST_CHECK(m3_graphics_read_last_frame_rgba(after_rgba.data(), after_rgba.size(), &w, &h) == 0);
    TEST_CHECK(w == 480 && h == 320);
    size_t nonzero_px = 0;
    size_t diff_px = 0;
    for (size_t i = 0; i + 3 < after_rgba.size(); i += 4) {
        if (after_rgba[i] || after_rgba[i + 1] || after_rgba[i + 2]) nonzero_px++;
        if (after_rgba[i] != g_before_rgba[i] ||
            after_rgba[i + 1] != g_before_rgba[i + 1] ||
            after_rgba[i + 2] != g_before_rgba[i + 2]) {
            diff_px++;
        }
    }
    TEST_CHECK(nonzero_px > 50000);
    TEST_CHECK(diff_px > 0);

    m5_input_stats_t ist{};
    m5_input_get_stats(&ist);
    TEST_CHECK(ist.events_injected == 8);

    m4_audio_stats_t ast{};
    m4_audio_get_stats(&ast);
    TEST_CHECK(ast.enqueue_count > 100 && ast.peak_abs_sample > 100);

    uint64_t obb_ops = 0, data_ops = 0, xlat = 0;
    abi_get_storage_stats(&obb_ops, &data_ops, &xlat);
    TEST_CHECK(obb_ops > 0 && data_ops > 0 && xlat > 0);

    uint64_t rss_kb = 0, hwm_kb = 0;
    m4_read_process_memory_kb(&rss_kb, &hwm_kb);
    TEST_CHECK(rss_kb > 0 && rss_kb < 800u * 1024u);

    std::printf("[PASS] test_shadowgun_live_boot_and_injection: injected=%u nonzero=%zu diff_px=%zu swaps=%u draws=%u peak=%d obb_ops=%llu rss=%.1fMB\n",
                ist.events_injected, nonzero_px, diff_px,
                m3_graphics_get_swap_count(), m3_graphics_get_draw_count(),
                ast.peak_abs_sample, (unsigned long long)obb_ops, (double)rss_kb / 1024.0);

    jni_m2_shutdown();
    for (int i = 2; i >= 0; i--) so_unload(&mods[i]);
    m5_input_shutdown();
    m4_audio_shutdown();
    m3_graphics_shutdown();
    rm_rf_dir(data_dir.c_str());
}

} /* namespace */

int main(void) {
    test_shadowgun_live_boot_and_injection();
    std::printf("ALL SHADOWGUN INTEGRATION TESTS FINISHED\n");
    return 0;
}
