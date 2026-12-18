#include "hcr_hooks.hpp"
#include "loader/talos_jni_ext.hpp"

#include <jnivm/class.h>
#include <memory>
#include <string>

namespace {
constexpr const char *k_main_activity = "com/fingersoft/game/MainActivity";
} // namespace

void hcr_register_jni_hooks(void *jnivm_env, void *user_data) {
    (void)user_data;
    jnivm::ENV *env = talos_jni_env(jnivm_env);
    if (!env) return;

    auto act = env->GetClass(k_main_activity);
    if (!act) return;

    /* Storefront / platform probes: plain Android build, English UI. */
    act->Hook(env, "getMarketVariation", +[]() -> jint { return 0; });
    act->Hook(env, "isTv", +[]() -> jboolean { return JNI_FALSE; });
    act->Hook(env, "isScientificRevenueEnabled", +[]() -> jboolean { return JNI_FALSE; });
    act->Hook(env, "getDeviceLanguage",
              +[](jnivm::ENV *e) -> std::shared_ptr<jnivm::String> {
                  return talos_jni_make_string(e, "en");
              });

    /* ApplicationSettings / Firebase helpers resolve to the caller's fallback,
     * mirroring the Java try/catch behaviour when no Android SharedPreferences
     * or Firebase backend exists. */
    act->Hook(env, "getSettingInt",
              +[](jnivm::ENV *, std::shared_ptr<jnivm::String>, jint def) -> jint { return def; });
    act->Hook(env, "getSettingString",
              +[](jnivm::ENV *, std::shared_ptr<jnivm::String>,
                  std::shared_ptr<jnivm::String> def) -> std::shared_ptr<jnivm::String> {
                  return def;
              });
    act->Hook(env, "getFirebaseSettingInt",
              +[](jnivm::ENV *, std::shared_ptr<jnivm::String>, jint def) -> jint { return def; });
    act->Hook(env, "getFirebaseSettingString",
              +[](jnivm::ENV *, std::shared_ptr<jnivm::String>,
                  std::shared_ptr<jnivm::String> def) -> std::shared_ptr<jnivm::String> {
                  return def;
              });

    /* Google Play Games achievement bridge: no-op without Play Services. */
    act->Hook(env, "unlockAchievement",
              +[](jnivm::ENV *, std::shared_ptr<jnivm::String>) {});
}
