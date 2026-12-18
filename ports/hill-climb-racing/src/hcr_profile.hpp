#ifndef HCR_PROFILE_HPP
#define HCR_PROFILE_HPP

#include "loader/talos_app.h"

#include <stddef.h>

/* Fill a Talos game profile for Hill Climb Racing 1.37.2 (Cocos2d-x). */
void hcr_fill_profile(talos_game_profile_t *profile);

/* Ordered native library list inside the APK (lib/armeabi-v7a). */
const char *const *hcr_default_libs(size_t *count);

#endif /* HCR_PROFILE_HPP */
