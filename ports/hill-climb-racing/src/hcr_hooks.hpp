#ifndef HCR_HOOKS_HPP
#define HCR_HOOKS_HPP

/* Register Hill Climb Racing MainActivity Java hooks on a jnivm ENV.
 * Signature matches talos_game_profile_t::on_register_jni. */
void hcr_register_jni_hooks(void *jnivm_env, void *user_data);

#endif /* HCR_HOOKS_HPP */
