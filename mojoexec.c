#include <mojoexec.h>
#include <jni.h>
#include <string.h>
#include <stdlib.h>
#include <driver_helper/nsbypass.h>
#include <dlfcn.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <android/native_activity.h>
#include <android/asset_manager_jni.h>
#include <android/log.h>

#define LOG_TAG "MojoExec_Horizon"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

mojoexec_renderspec_t mojoexec_renderspec;

const char* mojoexec_native_dir = NULL;
char* native_egl_path = NULL;
bool egl_use_bypass = false;

static void save_jvm_string(JNIEnv* env, char** target, jstring str) {
    if(*target != NULL) free(*target);
    if(str == NULL) {
        *target = NULL;
        return;
    }

    const char* path = (*env)->GetStringUTFChars(env, str, NULL);
    *target = strdup(path);
    (*env)->ReleaseStringUTFChars(env, str, path);
}

JNIEXPORT jboolean JNICALL
Java_git_artdeell_mojoexec_MojoExec_prepareEgl(JNIEnv *env, jclass clazz, jstring egl_path,
                                               jboolean use_bypass, jboolean use_gles,
                                               jint gles_version) {
    save_jvm_string(env, &native_egl_path, egl_path);
    if(native_egl_path == NULL) return false;

    if(use_bypass) {
        linker_ns_dlopen("libEGL.so", RTLD_GLOBAL | RTLD_NOW);
    } else {
        dlopen("libEGL.so", RTLD_GLOBAL | RTLD_NOW);
    }

    if(use_bypass && !linker_ns_load(mojoexec_native_dir)) return false;
    egl_use_bypass = use_bypass;
    void* preload_handle = mojoexec_acq_egl_handle();
    if(!preload_handle) {
        printf("MojoExec: Failed to load EGL: %s\n", dlerror());
        return false;
    }
    printf("MojoExec: Loaded EGL %s (in namespace: %i)\n", native_egl_path, egl_use_bypass);
    mojoexec_renderspec.force_gles_context = use_gles;
    mojoexec_renderspec.override_major_version = gles_version;
    return true;
}

JNIEXPORT void JNICALL
Java_git_artdeell_mojoexec_MojoExec_setNativeLibraryDir(JNIEnv *env, jclass clazz, jstring dir) {
    save_jvm_string(env, (char **) &mojoexec_native_dir, dir);
    return;
}

JNIEXPORT void JNICALL
Java_git_artdeell_mojoexec_MojoExec_setDisplayParams(JNIEnv *env, jclass clazz, jint width,
                                                     jint height, jfloat hz) {
    // TODO: implement setDisplayParams()
    mojoexec_renderspec.disp_width = width;
    mojoexec_renderspec.disp_height = height;
    mojoexec_renderspec.disp_hz = hz;
}

void* mojoexec_acq_egl_handle(void) {
    mojoexec_make_bigcore_affine();
    int flags = RTLD_LOCAL | RTLD_NOW;
    if(egl_use_bypass) return linker_ns_dlopen(native_egl_path, flags);
    else return dlopen(native_egl_path, flags);
}

void* mojoexec_acq_gl_handle(void) {
    mojoexec_make_bigcore_affine();
    int flags = RTLD_LOCAL | RTLD_NOW;
    if(native_egl_path != NULL) {
        if(egl_use_bypass) return linker_ns_dlopen(native_egl_path, flags);
        else return dlopen(native_egl_path, flags);
    }
    if(egl_use_bypass) return linker_ns_dlopen("libGL.so", flags);
    else return dlopen("libGL.so", flags);
}

void* mojoexec_acq_gles_handle(void) {
    mojoexec_make_bigcore_affine();
    int flags = RTLD_LOCAL | RTLD_NOW;
    if(native_egl_path != NULL) {
        if(egl_use_bypass) return linker_ns_dlopen(native_egl_path, flags);
        else return dlopen(native_egl_path, flags);
    }
    if(egl_use_bypass) return linker_ns_dlopen("libGLESv2.so", flags);
    else return dlopen("libGLESv2.so", flags);
}

static ANativeActivity* g_horizon_activity = NULL;
static ANativeWindow* g_horizon_window = NULL;

JNIEXPORT jboolean JNICALL
Java_git_artdeell_mojoexec_MojoExec_startHorizonEngine(JNIEnv *env, jclass clazz, jobject activity_obj, jobject surface, jstring config_path) {
    if (activity_obj == NULL || surface == NULL) {
        LOGE("startHorizonEngine: NULL activity_obj or surface");
        return false;
    }

    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    if (window == NULL) {
        LOGE("startHorizonEngine: ANativeWindow_fromSurface returned NULL");
        return false;
    }

    mojoexec_make_bigcore_affine();

    int flags = RTLD_GLOBAL | RTLD_NOW;
    void* handle = NULL;
    if (mojoexec_native_dir != NULL) {
        handle = linker_ns_dlopen("libhorizon_android.so", flags);
    }
    if (!handle) {
        handle = dlopen("libhorizon_android.so", flags);
    }
    if (!handle) {
        LOGE("Failed to load libhorizon_android.so: %s", dlerror());
        ANativeWindow_release(window);
        return false;
    }

    LOGI("Loaded libhorizon_android.so at %p", handle);

    typedef void (*ANativeActivity_createFunc)(ANativeActivity*, void*, size_t);
    ANativeActivity_createFunc create_func = (ANativeActivity_createFunc) dlsym(handle, "ANativeActivity_onCreate");
    if (!create_func) {
        LOGE("Could not find symbol ANativeActivity_onCreate in libhorizon_android.so");
        ANativeWindow_release(window);
        return false;
    }

    ANativeActivity* activity = (ANativeActivity*) calloc(1, sizeof(ANativeActivity));
    ANativeActivityCallbacks* callbacks = (ANativeActivityCallbacks*) calloc(1, sizeof(ANativeActivityCallbacks));
    activity->callbacks = callbacks;

    (*env)->GetJavaVM(env, &activity->vm);
    activity->env = env;
    activity->clazz = (*env)->NewGlobalRef(env, activity_obj);

    jclass act_class = (*env)->GetObjectClass(env, activity_obj);
    jmethodID getFilesDir = (*env)->GetMethodID(env, act_class, "getFilesDir", "()Ljava/io/File;");
    if (getFilesDir) {
        jobject filesDirObj = (*env)->CallObjectMethod(env, activity_obj, getFilesDir);
        if (filesDirObj) {
            jclass fileClass = (*env)->GetObjectClass(env, filesDirObj);
            jmethodID getAbsolutePath = (*env)->GetMethodID(env, fileClass, "getAbsolutePath", "()Ljava/lang/String;");
            if (getAbsolutePath) {
                jstring pathStr = (jstring) (*env)->CallObjectMethod(env, filesDirObj, getAbsolutePath);
                if (pathStr) {
                    const char* pathUtf = (*env)->GetStringUTFChars(env, pathStr, NULL);
                    activity->internalDataPath = strdup(pathUtf);
                    (*env)->ReleaseStringUTFChars(env, pathStr, pathUtf);
                }
            }
        }
    }

    jmethodID getAssets = (*env)->GetMethodID(env, act_class, "getAssets", "()Landroid/content/res/AssetManager;");
    if (getAssets) {
        jobject assetMgrObj = (*env)->CallObjectMethod(env, activity_obj, getAssets);
        if (assetMgrObj) {
            activity->assetManager = AAssetManager_fromJava(env, assetMgrObj);
        }
    }

    activity->sdkVersion = 30;

    void* saved_state = NULL;
    size_t saved_state_size = 0;
    if (config_path != NULL) {
        const char* path_utf = (*env)->GetStringUTFChars(env, config_path, NULL);
        if (path_utf != NULL) {
            saved_state = (void*)strdup(path_utf);
            saved_state_size = strlen(path_utf) + 1;
            setenv("HORIZON_CONFIG", path_utf, 1);
            (*env)->ReleaseStringUTFChars(env, config_path, path_utf);
        }
    }

    LOGI("Calling ANativeActivity_onCreate on libhorizon_android.so...");
    create_func(activity, saved_state, saved_state_size);

    g_horizon_activity = activity;
    g_horizon_window = window;

    if (activity->callbacks && activity->callbacks->onNativeWindowCreated) {
        LOGI("Calling onNativeWindowCreated with window %p...", window);
        activity->callbacks->onNativeWindowCreated(activity, window);
    } else {
        LOGE("onNativeWindowCreated callback was not set by libhorizon_android.so!");
    }

    return true;
}

JNIEXPORT void JNICALL
Java_git_artdeell_mojoexec_MojoExec_updateHorizonWindow(JNIEnv *env, jclass clazz, jobject surface) {
    if (g_horizon_activity == NULL || g_horizon_activity->callbacks == NULL) return;
    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    if (window == NULL) return;
    if (g_horizon_window && g_horizon_window != window) {
        ANativeWindow_release(g_horizon_window);
    }
    g_horizon_window = window;
    if (g_horizon_activity->callbacks->onNativeWindowResized) {
        g_horizon_activity->callbacks->onNativeWindowResized(g_horizon_activity, window);
    }
}

JNIEXPORT void JNICALL
Java_git_artdeell_mojoexec_MojoExec_destroyHorizonWindow(JNIEnv *env, jclass clazz) {
    if (g_horizon_activity == NULL || g_horizon_activity->callbacks == NULL) return;
    if (g_horizon_window) {
        if (g_horizon_activity->callbacks->onNativeWindowDestroyed) {
            g_horizon_activity->callbacks->onNativeWindowDestroyed(g_horizon_activity, g_horizon_window);
        }
        ANativeWindow_release(g_horizon_window);
        g_horizon_window = NULL;
    }
}

