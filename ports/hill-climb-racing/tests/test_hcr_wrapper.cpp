#include "hcr_hooks.hpp"
#include "hcr_profile.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <jnivm.h>
#include <memory>
#include <string>

#define TEST_CHECK(cond)                                                          \
    do {                                                                          \
        if (!(cond)) {                                                            \
            std::fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            std::abort();                                                         \
        }                                                                         \
    } while (0)

static void test_profile_defaults() {
    talos_game_profile_t p;
    std::memset(&p, 0xAA, sizeof(p));
    hcr_fill_profile(&p);

    TEST_CHECK(p.app_name != nullptr && std::strcmp(p.app_name, "Hill Climb Racing") == 0);
    TEST_CHECK(p.package_name != nullptr &&
               std::strcmp(p.package_name, "com.fingersoft.hillclimb") == 0);
    TEST_CHECK(p.activity_class != nullptr &&
               std::strcmp(p.activity_class, "com.fingersoft.game.MainActivity") == 0);
    TEST_CHECK(p.version_code == 197);
    TEST_CHECK(p.version_name != nullptr && std::strcmp(p.version_name, "1.37.2") == 0);
    TEST_CHECK(p.runtime_mode == M2_RUNTIME_COCOS2DX);

    TEST_CHECK(p.default_width == 480);
    TEST_CHECK(p.default_height == 320);
    TEST_CHECK(p.default_dpi == 160);

    TEST_CHECK(p.default_libs != nullptr);
    TEST_CHECK(p.default_lib_count == 3);
    TEST_CHECK(std::strcmp(p.default_libs[0], "libgame.so") == 0);
    TEST_CHECK(std::strcmp(p.default_libs[1], "libjs.so") == 0);
    TEST_CHECK(std::strcmp(p.default_libs[2], "libadcolony.so") == 0);

    TEST_CHECK(p.on_register_jni == &hcr_register_jni_hooks);

    /* Unused optional slots are reset to deterministic defaults. */
    TEST_CHECK(p.default_lib_dir == nullptr);
    TEST_CHECK(p.default_apk_path == nullptr);
    TEST_CHECK(p.default_obb_path == nullptr);
    TEST_CHECK(p.default_assets_dir == nullptr);
    TEST_CHECK(p.control_profile == nullptr);
    TEST_CHECK(p.on_boot_and_run == nullptr);
    TEST_CHECK(p.on_modules_loaded == nullptr);
    TEST_CHECK(p.user_data == nullptr);

    size_t lib_count = 0;
    const char *const *libs = hcr_default_libs(&lib_count);
    TEST_CHECK(libs != nullptr && lib_count == 3);
    TEST_CHECK(libs == p.default_libs);
    TEST_CHECK(hcr_default_libs(nullptr) == p.default_libs);

    /* NULL profile is tolerated. */
    hcr_fill_profile(nullptr);
}

static void test_null_env_guard() {
    hcr_register_jni_hooks(nullptr, nullptr);
}

static void test_jni_hooks() {
    auto vm = std::unique_ptr<jnivm::VM>(new jnivm::VM(true /* skipInit */, false /* ReturnNull */));
    vm->initialize();
    auto env = vm->GetEnv();
    TEST_CHECK(env != nullptr);

    hcr_register_jni_hooks(env.get(), nullptr);

    JNIEnv *jenv = env->GetJNIEnv();
    TEST_CHECK(jenv != nullptr);

    jclass cls = jenv->FindClass("com/fingersoft/game/MainActivity");
    TEST_CHECK(cls != nullptr);

    auto jstr_eq = [&](jstring js, const char *expected) {
        if (!js) return false;
        const char *utf = jenv->GetStringUTFChars(js, nullptr);
        bool ok = utf && expected && std::strcmp(utf, expected) == 0;
        if (utf) jenv->ReleaseStringUTFChars(js, utf);
        return ok;
    };

    /* Simple flags and identity. */
    jmethodID m_variation = jenv->GetStaticMethodID(cls, "getMarketVariation", "()I");
    jmethodID m_tv = jenv->GetStaticMethodID(cls, "isTv", "()Z");
    jmethodID m_sci = jenv->GetStaticMethodID(cls, "isScientificRevenueEnabled", "()Z");
    jmethodID m_lang = jenv->GetStaticMethodID(cls, "getDeviceLanguage", "()Ljava/lang/String;");
    TEST_CHECK(m_variation && m_tv && m_sci && m_lang);

    TEST_CHECK(jenv->CallStaticIntMethod(cls, m_variation) == 0);
    TEST_CHECK(jenv->CallStaticBooleanMethod(cls, m_tv) == JNI_FALSE);
    TEST_CHECK(jenv->CallStaticBooleanMethod(cls, m_sci) == JNI_FALSE);
    TEST_CHECK(jstr_eq((jstring)jenv->CallStaticObjectMethod(cls, m_lang), "en"));

    /* Settings helpers fall back to the caller-supplied default. */
    jmethodID m_get_int = jenv->GetStaticMethodID(cls, "getSettingInt", "(Ljava/lang/String;I)I");
    jmethodID m_get_str =
        jenv->GetStaticMethodID(cls, "getSettingString", "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;");
    jmethodID m_fb_int = jenv->GetStaticMethodID(cls, "getFirebaseSettingInt", "(Ljava/lang/String;I)I");
    jmethodID m_fb_str = jenv->GetStaticMethodID(
        cls, "getFirebaseSettingString", "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;");
    TEST_CHECK(m_get_int && m_get_str && m_fb_int && m_fb_str);

    jstring key = jenv->NewStringUTF("cloud.maxDevices");
    TEST_CHECK(key != nullptr);
    TEST_CHECK(jenv->CallStaticIntMethod(cls, m_get_int, key, (jint)5) == 5);
    TEST_CHECK(jenv->CallStaticIntMethod(cls, m_get_int, key, (jint)-42) == -42);
    TEST_CHECK(jenv->CallStaticIntMethod(cls, m_get_int, key, (jint)0) == 0);

    jstring fallback = jenv->NewStringUTF("fallback-value");
    TEST_CHECK(fallback != nullptr);
    TEST_CHECK(jstr_eq((jstring)jenv->CallStaticObjectMethod(cls, m_get_str, key, fallback),
                       "fallback-value"));
    /* NULL fallback mirrors the Java helper: str2 is returned as-is. */
    TEST_CHECK((jstring)jenv->CallStaticObjectMethod(cls, m_get_str, key, (jstring)nullptr) == nullptr);

    TEST_CHECK(jenv->CallStaticIntMethod(cls, m_fb_int, key, (jint)7) == 7);
    TEST_CHECK(jenv->CallStaticIntMethod(cls, m_fb_int, key, (jint)-7) == -7);
    TEST_CHECK(jstr_eq((jstring)jenv->CallStaticObjectMethod(cls, m_fb_str, key, fallback),
                       "fallback-value"));

    /* Achievement stub is a no-op. */
    jmethodID m_unlock = jenv->GetStaticMethodID(cls, "unlockAchievement", "(Ljava/lang/String;)V");
    TEST_CHECK(m_unlock != nullptr);
    jenv->CallStaticVoidMethod(cls, m_unlock, fallback);
    jenv->CallStaticVoidMethod(cls, m_unlock, (jstring)nullptr);

    /* Registering twice (e.g. VM re-init) must not fail or unbind hooks. */
    hcr_register_jni_hooks(env.get(), nullptr);
    jmethodID m_lang_again = jenv->GetStaticMethodID(cls, "getDeviceLanguage", "()Ljava/lang/String;");
    TEST_CHECK(m_lang_again != nullptr);
    TEST_CHECK(jstr_eq((jstring)jenv->CallStaticObjectMethod(cls, m_lang_again), "en"));
}

int main() {
    test_profile_defaults();
    test_null_env_guard();
    test_jni_hooks();
    std::printf("hcr-wrapper-tests: PASS\n");
    return 0;
}
