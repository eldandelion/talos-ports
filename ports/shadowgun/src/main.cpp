#include "shadowgun_hooks.hpp"

int main(int argc, char **argv) {
    ShadowgunHooksState state;
    talos_game_profile_t profile;
    shadowgun_init_profile(&profile, &state);
    return talos_run_cli(argc, argv, &profile);
}
