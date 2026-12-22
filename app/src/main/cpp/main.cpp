#include "game.h"
#include "renderer.h"

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <android_native_app_glue.h>
#include <chrono>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "GateRunner3D", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "GateRunner3D", __VA_ARGS__)

struct Engine {
    android_app* app = nullptr;
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
    int width = 1;
    int height = 1;
    bool animating = false;

    bool dragging = false;
    float lastTouchX = 0.0f;

    Game game;
    Renderer renderer;
};

static bool initDisplay(Engine* e) {
    const EGLint attribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_BLUE_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_RED_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_NONE
    };

    e->display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (e->display == EGL_NO_DISPLAY) return false;
    if (!eglInitialize(e->display, nullptr, nullptr)) return false;

    EGLConfig config;
    EGLint numConfigs = 0;
    if (!eglChooseConfig(e->display, attribs, &config, 1, &numConfigs) || numConfigs == 0) {
        LOGE("Failed to choose EGL config");
        return false;
    }

    EGLint format = 0;
    eglGetConfigAttrib(e->display, config, EGL_NATIVE_VISUAL_ID, &format);
    ANativeWindow_setBuffersGeometry(e->app->window, 0, 0, format);

    e->surface = eglCreateWindowSurface(e->display, config, e->app->window, nullptr);
    const EGLint ctxAttribs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    e->context = eglCreateContext(e->display, config, EGL_NO_CONTEXT, ctxAttribs);

    if (eglMakeCurrent(e->display, e->surface, e->surface, e->context) == EGL_FALSE) {
        LOGE("eglMakeCurrent failed");
        return false;
    }

    eglQuerySurface(e->display, e->surface, EGL_WIDTH, &e->width);
    eglQuerySurface(e->display, e->surface, EGL_HEIGHT, &e->height);

    if (!e->renderer.init(e->app->activity->assetManager)) {
        LOGE("Renderer init failed");
        return false;
    }
    e->renderer.resize(e->width, e->height);
    e->animating = true;
    LOGI("Initialized GLES3 surface %dx%d", e->width, e->height);
    return true;
}

static void termDisplay(Engine* e) {
    e->animating = false;
    if (e->display != EGL_NO_DISPLAY) {
        e->renderer.shutdown();
        eglMakeCurrent(e->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (e->context != EGL_NO_CONTEXT) eglDestroyContext(e->display, e->context);
        if (e->surface != EGL_NO_SURFACE) eglDestroySurface(e->display, e->surface);
        eglTerminate(e->display);
    }
    e->display = EGL_NO_DISPLAY;
    e->context = EGL_NO_CONTEXT;
    e->surface = EGL_NO_SURFACE;
}

static int32_t handleInput(android_app* app, AInputEvent* event) {
    auto* e = static_cast<Engine*>(app->userData);
    if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION) return 0;

    int32_t action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    float x = AMotionEvent_getX(event, 0);

    switch (action) {
        case AMOTION_EVENT_ACTION_DOWN:
            e->dragging = true;
            e->lastTouchX = x;
            e->game.onTap();
            return 1;
        case AMOTION_EVENT_ACTION_MOVE:
            if (e->dragging && e->width > 0) {
                float dx = (x - e->lastTouchX) / static_cast<float>(e->width);
                e->game.onDragDelta(dx);
                e->lastTouchX = x;
            }
            return 1;
        case AMOTION_EVENT_ACTION_UP:
        case AMOTION_EVENT_ACTION_CANCEL:
            e->dragging = false;
            return 1;
        default:
            return 0;
    }
}

static void handleCmd(android_app* app, int32_t cmd) {
    auto* e = static_cast<Engine*>(app->userData);
    switch (cmd) {
        case APP_CMD_INIT_WINDOW:
            if (e->app->window != nullptr) {
                initDisplay(e);
            }
            break;
        case APP_CMD_TERM_WINDOW:
            termDisplay(e);
            break;
        case APP_CMD_GAINED_FOCUS:
            if (e->display != EGL_NO_DISPLAY) e->animating = true;
            break;
        case APP_CMD_LOST_FOCUS:
            e->animating = false;
            break;
        default:
            break;
    }
}

void android_main(android_app* state) {
    Engine engine;
    engine.app = state;
    state->userData = &engine;
    state->onAppCmd = handleCmd;
    state->onInputEvent = handleInput;

    auto lastTime = std::chrono::steady_clock::now();

    while (true) {
        int events = 0;
        android_poll_source* source = nullptr;
        int timeoutMs = engine.animating ? 0 : -1;

        while (ALooper_pollOnce(timeoutMs, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
            if (source != nullptr) {
                source->process(state, source);
            }
            if (state->destroyRequested != 0) {
                termDisplay(&engine);
                return;
            }
            timeoutMs = engine.animating ? 0 : -1;
        }

        if (engine.animating && engine.display != EGL_NO_DISPLAY) {
            auto now = std::chrono::steady_clock::now();
            float dt = std::chrono::duration<float>(now - lastTime).count();
            lastTime = now;

            engine.game.update(dt);
            engine.renderer.render(engine.game);
            eglSwapBuffers(engine.display, engine.surface);
        }
    }
}
