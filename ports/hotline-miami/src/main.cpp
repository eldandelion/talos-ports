#include "hlm_hooks.hpp"

int main(int argc, char **argv) {
    HlmHooksState state;
    talos_game_profile_t profile;
    hlm_init_profile(&profile, &state);
    return talos_run_cli(argc, argv, &profile);
}
