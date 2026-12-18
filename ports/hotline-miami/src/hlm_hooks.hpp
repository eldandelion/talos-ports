#ifndef HLM_HOOKS_HPP
#define HLM_HOOKS_HPP

#include "loader/m2_runtime.h"
#include "loader/talos_app.h"
#include <mutex>
#include <string>
#include <unordered_map>

struct HlmHooksState {
    std::string model_name = "ShieldPortable";
    std::string lang = "en";
    std::mutex  ouya_mtx;
    std::unordered_map<std::string, std::string> ouya_data;
};

void hlm_register_jni(void *jnivm_env, void *user_data);
void hlm_filter_input(m2_input_event_t *ev, void *user_data);
int  hlm_parse_arg(int argc, char **argv, int index, void *user_data);
void hlm_print_usage(FILE *out, const char *prog, void *user_data);

void hlm_init_profile(talos_game_profile_t *out_profile, HlmHooksState *state);
void hlm_configure_m2(m2_config_t *out_cfg, HlmHooksState *state);

#endif /* HLM_HOOKS_HPP */
