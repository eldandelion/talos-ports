#include "hcr_profile.hpp"
#include "loader/talos_app.h"

int main(int argc, char **argv) {
    talos_game_profile_t profile;
    hcr_fill_profile(&profile);
    return talos_run_cli(argc, argv, &profile);
}
