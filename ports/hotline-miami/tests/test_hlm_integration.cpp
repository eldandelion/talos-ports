#include "hlm_hooks.hpp"
#include "loader/abi_bionic.h"
#include "loader/m2_runtime.h"
#include "loader/m3_graphics.h"
#include "loader/m4_audio.h"
#include "loader/m5_input.h"
#include "loader/so_util.h"

#include <SDL.h>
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

int g_poll_count = 0;

void hlm_test_frame_poll(int *out_quit) {
    m5_input_poll_sdl_events(out_quit);
    g_poll_count++;

    if (g_poll_count == 12) {
        m5_input_push_key(1, M5_SOURCE_GAMEPAD, M5_ACTION_DOWN, M5_KEYCODE_BUTTON_START, 0);
        m5_input_push_key(1, M5_SOURCE_GAMEPAD, M5_ACTION_UP, M5_KEYCODE_BUTTON_START, 0);
    } else if (g_poll_count == 35) {
        m5_input_push_key(1, M5_SOURCE_GAMEPAD, M5_ACTION_DOWN, M5_KEYCODE_BUTTON_START, 0);
        m5_input_push_key(1, M5_SOURCE_GAMEPAD, M5_ACTION_UP, M5_KEYCODE_BUTTON_START, 0);
    } else if (g_poll_count == 42) {
        m5_input_push_key(1, M5_SOURCE_GAMEPAD, M5_ACTION_DOWN, M5_KEYCODE_BUTTON_A, 0);
        m5_input_push_key(1, M5_SOURCE_GAMEPAD, M5_ACTION_UP, M5_KEYCODE_BUTTON_A, 0);
        m5_input_push_joy_axis(1, M5_AXIS_Z, 0.75f);
        m5_input_push_joy_axis(1, M5_AXIS_RZ, -0.50f);
    } else if (g_poll_count == 48) {
        m5_input_push_joy_axis(1, M5_AXIS_Z, 0.0f);
        m5_input_push_joy_axis(1, M5_AXIS_RZ, 0.0f);
    }
}

void test_hlm_input_filter(void) {
    m2_input_event_t ev{};
    ev.type = M2_INPUT_KEY;
    ev.keycode = M5_KEYCODE_BUTTON_START;
    hlm_filter_input(&ev, nullptr);
    TEST_CHECK(ev.keycode == 82);

    ev.keycode = M5_KEYCODE_BUTTON_SELECT;
    hlm_filter_input(&ev, nullptr);
    TEST_CHECK(ev.keycode == 4);
}

void test_hlm_live_boot_and_render(void) {
    const char *rt_env = std::getenv("HLM_RUNTIME_DIR");
    std::string rt_dir = (rt_env && *rt_env) ? rt_env : "./runtime";

    std::string lib_dir = rt_dir + "/lib";
    std::string assets_dir = rt_dir + "/assets";
    std::string obb_path = rt_dir + "/obb/main.1.com.devolver.hlm1.obb";

    if (::access((lib_dir + "/libTestSuite.so").c_str(), R_OK) != 0 ||
        ::access((lib_dir + "/libfmodex.so").c_str(), R_OK) != 0 ||
        ::access(obb_path.c_str(), R_OK) != 0) {
        std::printf("[SKIP] test_hlm_live_boot_and_render (runtime assets absent under '%s')\n",
                    rt_dir.c_str());
        return;
    }

    std::string data_dir = make_temp_dir("hlm_int_boot");

    m3_graphics_config_t gcfg{};
    gcfg.width = 480;
    gcfg.height = 320;
    gcfg.gles_major = 2;
    gcfg.vsync = 0;
    gcfg.fullscreen = 0;
    gcfg.backend = M3_BACKEND_MESA_SURFACELESS;
    gcfg.capture_last_rgba = 1;
    gcfg.window_title = "Hotline Miami";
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
    icfg.gamepad_name = "NVIDIA Controller";
    icfg.right_stick_mode = M5_RSTICK_Z_RZ;
    TEST_CHECK(m5_input_init(&icfg) == 0);

    HlmHooksState state;
    m2_config_t cfg{};
    hlm_configure_m2(&cfg, &state);
    cfg.lib_dir = lib_dir.c_str();
    cfg.assets_dir = assets_dir.c_str();
    cfg.obb_path = obb_path.c_str();
    cfg.data_dir = data_dir.c_str();
    cfg.frames = 60;
    cfg.use_external_egl = 1;
    cfg.on_frame_poll = hlm_test_frame_poll;
    cfg.get_swap_count = m3_graphics_get_swap_count;
    cfg.get_draw_count = m3_graphics_get_draw_count;
    cfg.pop_input_event = m5_input_pop_event;
    cfg.pop_focus_event = m5_input_pop_focus_event;
    cfg.is_gamepad_present = m5_input_is_gamepad_present;
    cfg.get_gamepad_name = m5_input_get_gamepad_name;
    cfg.on_input_injected = m5_input_notify_injected;

    g_poll_count = 0;
    abi_reset_storage_stats();
    TEST_CHECK(jni_m2_init(&cfg) == 0);

    size_t n_tbl = 0;
    const so_default_dynlib *tbl = talos_get_dynlib(&n_tbl);
    so_module mods[3]{};
    const char *names[3] = {"libfmodex.so", "libAmazonGamesJni.so", "libTestSuite.so"};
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

    TEST_CHECK(jni_m2_boot_and_run(mods, 3, &cfg) == 0);
    TEST_CHECK(m3_graphics_get_swap_count() >= 60);
    TEST_CHECK(m3_graphics_get_draw_count() > 0);

    std::vector<uint8_t> rgba(480u * 320u * 4u, 0);
    int w = 0, h = 0;
    TEST_CHECK(m3_graphics_read_last_frame_rgba(rgba.data(), rgba.size(), &w, &h) == 0);
    TEST_CHECK(w == 480 && h == 320);
    size_t nonzero_px = 0;
    for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
        if (rgba[i] || rgba[i + 1] || rgba[i + 2]) nonzero_px++;
    }
    TEST_CHECK(nonzero_px > 1000);

    m5_input_stats_t ist{};
    m5_input_get_stats(&ist);
    TEST_CHECK(ist.events_injected >= 6);

    m4_audio_stats_t ast{};
    m4_audio_get_stats(&ast);
    TEST_CHECK(ast.enqueue_count > 0);

    uint64_t obb_ops = 0, data_ops = 0, xlat = 0;
    abi_get_storage_stats(&obb_ops, &data_ops, &xlat);
    TEST_CHECK(obb_ops > 0);

    uint64_t rss_kb = 0, hwm_kb = 0;
    m4_read_process_memory_kb(&rss_kb, &hwm_kb);

    std::printf("[PASS] test_hlm_live_boot_and_render: swaps=%u draws=%u nonzero=%zu injected=%u enqueues=%u peak=%d obb_ops=%llu rss=%.1fMB\n",
                m3_graphics_get_swap_count(), m3_graphics_get_draw_count(),
                nonzero_px, ist.events_injected, ast.enqueue_count, ast.peak_abs_sample,
                (unsigned long long)obb_ops, (double)rss_kb / 1024.0);

    if (talos_native_activity_did_exit()) {
        jni_m2_shutdown();
        for (int i = 2; i >= 0; i--) so_unload(&mods[i]);
    }
    m5_input_shutdown();
    m4_audio_shutdown();
    m3_graphics_shutdown();
    rm_rf_dir(data_dir.c_str());
}

} /* namespace */

int main(void) {
    test_hlm_input_filter();
    test_hlm_live_boot_and_render();
    std::printf("ALL HOTLINE MIAMI INTEGRATION TESTS FINISHED\n");
    std::fflush(stdout);
    std::fflush(stderr);
    if (!talos_native_activity_did_exit()) {
        _exit(0);
    }
    return 0;
}
