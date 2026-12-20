#include "platform_android.h"
#include "port_window.h"
#include "../input/port_input.h"
#include "../input/rumble_filter.h"

#include <android/keycodes.h>
#include <android/log.h>
#include <pthread.h>
#include <time.h>

// Rumble: the game sets both motor speeds of every controller each frame (XamInputSetState). A worker thread
// coalesces them through rumble_filter.h and hands them to ControllerRumble.vibrate (Java), which drives the
// controller's vibrators (InputDevice), so the game thread never waits on the vibrator service. Each vibration lasts
// PORT_ANDROID_RUMBLE_HOLD_MS and steady rumble is re-sent before that; when the game stops updating a controller
// (paused, stalled or closing) the worker stops its motors.
#define PORT_ANDROID_RUMBLE_HOLD_MS    2000
#define PORT_ANDROID_RUMBLE_RESTART_MS 1500
#define PORT_ANDROID_RUMBLE_STALE_MS   250

static pthread_mutex_t g_pad_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_rumble_wake;
static int g_rumble_started;
static JavaVM *g_vm;
static jclass g_rumble_class;
static jmethodID g_rumble_vibrate;

typedef struct {
    int connected;
    int32_t device;
    unsigned short keys, hat, taps;
    int left_trigger_key, right_trigger_key;
    unsigned char left_trigger, right_trigger;
    unsigned long long last_poll;
    port_input_gamepad state;
    port_rumble_slot rumble;
    long long rumble_seen; // when the game last set this controller's motors
} port_android_pad;

static port_android_pad g_pads[PORT_INPUT_USER_COUNT];

static long long now_ms(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static port_android_pad *lookup_pad(int32_t device)
{
    port_android_pad *free_pad = 0;
    for (unsigned i = 0; i < PORT_INPUT_USER_COUNT; i++) {
        port_android_pad *pad = &g_pads[i];
        if (pad->connected && pad->device == device)
            return pad;
        if (!pad->connected && !free_pad)
            free_pad = pad;
    }
    if (free_pad) {
        free_pad->connected = 1;
        free_pad->device = device;
    }
    return free_pad;
}

static unsigned short button_bit(int32_t key)
{
    switch (key) {
    case AKEYCODE_BUTTON_A: return PORT_XINPUT_A;
    case AKEYCODE_BUTTON_B: return PORT_XINPUT_B;
    case AKEYCODE_BUTTON_X: return PORT_XINPUT_X;
    case AKEYCODE_BUTTON_Y: return PORT_XINPUT_Y;
    case AKEYCODE_BUTTON_L1: return PORT_XINPUT_LEFT_SHOULDER;
    case AKEYCODE_BUTTON_R1: return PORT_XINPUT_RIGHT_SHOULDER;
    case AKEYCODE_BUTTON_THUMBL: return PORT_XINPUT_LEFT_THUMB;
    case AKEYCODE_BUTTON_THUMBR: return PORT_XINPUT_RIGHT_THUMB;
    case AKEYCODE_BUTTON_START: return PORT_XINPUT_START;
    case AKEYCODE_BUTTON_SELECT: return PORT_XINPUT_BACK;
    case AKEYCODE_BUTTON_MODE: return PORT_XINPUT_GUIDE;
    case AKEYCODE_DPAD_UP: return PORT_XINPUT_DPAD_UP;
    case AKEYCODE_DPAD_DOWN: return PORT_XINPUT_DPAD_DOWN;
    case AKEYCODE_DPAD_LEFT: return PORT_XINPUT_DPAD_LEFT;
    case AKEYCODE_DPAD_RIGHT: return PORT_XINPUT_DPAD_RIGHT;
    default: return 0;
    }
}

static short stick(float v)
{
    if (v != v) return 0;
    if (v >= 1.0f) return 32767;
    if (v <= -1.0f) return -32768;
    return (short)(v * 32767.0f);
}

static unsigned char trigger(float v)
{
    if (v >= 1.0f) return 255;
    if (!(v > 0.0f)) return 0;
    return (unsigned char)(v * 255.0f);
}

// The larger of a trigger's standard axis and its alternative: some controllers (the AYN Thor/Odin, many racing
// pads) report L2/R2 only as AXIS_BRAKE/AXIS_GAS. NaN reads as the other axis.
static float trigger_axis(const AInputEvent *event, int32_t axis, int32_t alternative)
{
    const float a = AMotionEvent_getAxisValue(event, axis, 0);
    const float b = AMotionEvent_getAxisValue(event, alternative, 0);
    return a > b || b != b ? a : b;
}

static int gamepad_event(AInputEvent *event, int type)
{
    int32_t key = type == AINPUT_EVENT_TYPE_KEY ? AKeyEvent_getKeyCode(event) : AKEYCODE_UNKNOWN;
    unsigned short bit = button_bit(key);
    if (type == AINPUT_EVENT_TYPE_KEY && !bit && key != AKEYCODE_BUTTON_L2 && key != AKEYCODE_BUTTON_R2)
        return 0;
    pthread_mutex_lock(&g_pad_lock);
    port_android_pad *pad = lookup_pad(AInputEvent_getDeviceId(event));
    if (pad) {
        const unsigned short before = pad->state.buttons;
        if (type == AINPUT_EVENT_TYPE_KEY) {
            const int down = AKeyEvent_getAction(event) == AKEY_EVENT_ACTION_DOWN;
            pad->keys = down ? pad->keys | bit : pad->keys & ~bit;
            if (key == AKEYCODE_BUTTON_L2) pad->left_trigger_key = down;
            if (key == AKEYCODE_BUTTON_R2) pad->right_trigger_key = down;
        } else {
            float x = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_HAT_X, 0);
            float y = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_HAT_Y, 0);
            pad->hat = (x < -0.5f ? PORT_XINPUT_DPAD_LEFT : x > 0.5f ? PORT_XINPUT_DPAD_RIGHT : 0) |
                       (y < -0.5f ? PORT_XINPUT_DPAD_UP : y > 0.5f ? PORT_XINPUT_DPAD_DOWN : 0);
            pad->state.thumb_lx = stick(AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_X, 0));
            pad->state.thumb_ly = stick(-AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_Y, 0));
            pad->state.thumb_rx = stick(AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_Z, 0));
            pad->state.thumb_ry = stick(-AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_RZ, 0));
            pad->left_trigger = trigger(trigger_axis(event, AMOTION_EVENT_AXIS_LTRIGGER, AMOTION_EVENT_AXIS_BRAKE));
            pad->right_trigger = trigger(trigger_axis(event, AMOTION_EVENT_AXIS_RTRIGGER, AMOTION_EVENT_AXIS_GAS));
        }
        pad->state.buttons = pad->keys | pad->hat;
        pad->state.left_trigger = pad->left_trigger_key ? 255 : pad->left_trigger;
        pad->state.right_trigger = pad->right_trigger_key ? 255 : pad->right_trigger;
        pad->taps |= pad->state.buttons & ~before;
    }
    pthread_mutex_unlock(&g_pad_lock);
    return pad != 0;
}

int32_t port_android_input(AInputEvent *event)
{
    const int type = AInputEvent_getType(event);
    const int32_t source = AInputEvent_getSource(event);
    if ((type == AINPUT_EVENT_TYPE_KEY && ((source & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD ||
                                         (source & AINPUT_SOURCE_DPAD) == AINPUT_SOURCE_DPAD)) ||
        (type == AINPUT_EVENT_TYPE_MOTION && (source & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK))
        return gamepad_event(event, type);
    if (type != AINPUT_EVENT_TYPE_MOTION || (source & AINPUT_SOURCE_TOUCHSCREEN) != AINPUT_SOURCE_TOUCHSCREEN)
        return 0;
    const int action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    if (action == AMOTION_EVENT_ACTION_CANCEL || action == AMOTION_EVENT_ACTION_UP) {
        port_window_input_lock();
        port_input_mouse_button(k_port_mouse_left, 0);
        port_window_input_unlock();
        return 1;
    }
    if (port_input_mouse_capture() || (action != AMOTION_EVENT_ACTION_MOVE && action != AMOTION_EVENT_ACTION_DOWN))
        return 0;
    unsigned int width, height;
    port_window_extent(&width, &height, 0);
    if (!width || !height)
        return 0;
    port_window_input_lock();
    port_input_mouse_position((int)AMotionEvent_getX(event, 0), (int)AMotionEvent_getY(event, 0), (int)width, (int)height);
    if (action == AMOTION_EVENT_ACTION_DOWN)
        port_input_mouse_button(k_port_mouse_left, 1);
    port_window_input_unlock();
    return 1;
}

int port_input_hardware_state(unsigned long user, port_input_gamepad *out, int poll)
{
    if (user >= PORT_INPUT_USER_COUNT)
        return 0;
    pthread_mutex_lock(&g_pad_lock);
    port_android_pad *pad = &g_pads[user];
    *out = pad->state;
    if (poll && pad->connected) {
        unsigned long long ms = (unsigned long long)now_ms();
        if (ms - pad->last_poll <= PORT_INPUT_TAP_WINDOW_MS)
            out->buttons |= pad->taps;
        pad->last_poll = ms;
        pad->taps = 0;
    }
    int connected = pad->connected;
    pthread_mutex_unlock(&g_pad_lock);
    return connected;
}

// The next controller whose motors need a call, or -1 with *wait_ms the milliseconds until one may (-1: none).
static int next_rumble(long long now, long long *wait_ms)
{
    *wait_ms = -1;
    for (int user = 0; user < (int)PORT_INPUT_USER_COUNT; user++) {
        port_android_pad *pad = &g_pads[user];
        if (!pad->connected)
            continue;
        port_rumble_slot *slot = &pad->rumble;
        long long wait = -1;
        if (slot->target_left || slot->target_right) {
            const long long stale = pad->rumble_seen + PORT_ANDROID_RUMBLE_STALE_MS - now;
            if (stale <= 0)
                port_rumble_set_target(slot, 0, 0);
            else
                wait = stale;
        }
        long long filter_wait;
        if (port_rumble_next_action(slot, now, PORT_ANDROID_RUMBLE_RESTART_MS, &filter_wait))
            return user;
        if (filter_wait >= 0 && (wait < 0 || filter_wait < wait))
            wait = filter_wait;
        if (wait >= 0 && (*wait_ms < 0 || wait < *wait_ms))
            *wait_ms = wait;
    }
    return -1;
}

static void *rumble_worker(void *unused)
{
    (void)unused;
    JNIEnv *env = NULL;
    JavaVMAttachArgs args = { JNI_VERSION_1_6, "halo3-rumble", NULL };
    if ((*g_vm)->AttachCurrentThread(g_vm, &env, &args) != JNI_OK) {
        __android_log_write(ANDROID_LOG_ERROR, "Halo3", "rumble: could not attach the worker thread");
        return NULL;
    }
    pthread_mutex_lock(&g_pad_lock);
    for (;;) {
        long long wait_ms;
        const int user = next_rumble(now_ms(), &wait_ms);
        if (user < 0) {
            if (wait_ms < 0) {
                pthread_cond_wait(&g_rumble_wake, &g_pad_lock);
            } else {
                struct timespec until;
                clock_gettime(CLOCK_MONOTONIC, &until);
                until.tv_sec += wait_ms / 1000;
                until.tv_nsec += (wait_ms % 1000) * 1000000;
                if (until.tv_nsec >= 1000000000) {
                    until.tv_sec++;
                    until.tv_nsec -= 1000000000;
                }
                pthread_cond_timedwait(&g_rumble_wake, &g_pad_lock, &until);
            }
            continue;
        }
        port_android_pad *pad = &g_pads[user];
        const int32_t device = pad->device;
        const unsigned short left = pad->rumble.target_left, right = pad->rumble.target_right;
        pthread_mutex_unlock(&g_pad_lock);
        jboolean sent = (*env)->CallStaticBooleanMethod(env, g_rumble_class, g_rumble_vibrate, (jint)device,
            (jint)left, (jint)right, (jint)PORT_ANDROID_RUMBLE_HOLD_MS);
        if ((*env)->ExceptionCheck(env)) {
            (*env)->ExceptionClear(env);
            sent = JNI_FALSE;
        }
        pthread_mutex_lock(&g_pad_lock);
        if (pad->connected && pad->device == device) {
            if (sent)
                port_rumble_mark_sent(&pad->rumble, left, right, now_ms());
            else
                port_rumble_mark_failed(&pad->rumble, now_ms());
        }
    }
    return NULL;
}

int port_input_hardware_vibration(unsigned long user, unsigned short left, unsigned short right)
{
    if (user >= PORT_INPUT_USER_COUNT)
        return 0;
    pthread_mutex_lock(&g_pad_lock);
    port_android_pad *pad = &g_pads[user];
    const int connected = pad->connected;
    if (connected && g_rumble_class) {
        pad->rumble_seen = now_ms();
        int wake = port_rumble_set_target(&pad->rumble, left, right);
        if (!g_rumble_started && (left || right)) {
            pthread_t thread;
            if (pthread_create(&thread, NULL, rumble_worker, NULL) == 0) {
                pthread_detach(thread);
                g_rumble_started = 1;
            }
        }
        if (wake && g_rumble_started)
            pthread_cond_signal(&g_rumble_wake);
    }
    pthread_mutex_unlock(&g_pad_lock);
    return connected;
}

void port_android_input_init(ANativeActivity *activity)
{
    if (g_rumble_class)
        return;
    pthread_condattr_t attr;
    pthread_condattr_init(&attr);
    pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    pthread_cond_init(&g_rumble_wake, &attr);
    pthread_condattr_destroy(&attr);
    JNIEnv *env = NULL;
    if ((*activity->vm)->GetEnv(activity->vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK)
        return;
    // android_main runs on native_app_glue's pthread, where FindClass sees only the boot class loader.
    jclass activity_class = (*env)->GetObjectClass(env, activity->clazz);
    jmethodID get_loader = (*env)->GetMethodID(env, activity_class, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jobject loader = get_loader ? (*env)->CallObjectMethod(env, activity->clazz, get_loader) : NULL;
    jclass loader_class = loader ? (*env)->GetObjectClass(env, loader) : NULL;
    jmethodID load = loader_class ? (*env)->GetMethodID(env, loader_class, "loadClass",
        "(Ljava/lang/String;)Ljava/lang/Class;") : NULL;
    jstring name = load ? (*env)->NewStringUTF(env, "io.github.summers_aaron.halo3.ControllerRumble") : NULL;
    jclass cls = name ? (*env)->CallObjectMethod(env, loader, load, name) : NULL;
    jmethodID vibrate = cls ? (*env)->GetStaticMethodID(env, cls, "vibrate", "(IIII)Z") : NULL;
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionClear(env);
    if (vibrate) {
        g_vm = activity->vm;
        g_rumble_vibrate = vibrate;
        g_rumble_class = (*env)->NewGlobalRef(env, cls);
    } else {
        __android_log_write(ANDROID_LOG_ERROR, "Halo3", "rumble: ControllerRumble.vibrate not found");
    }
    if (cls) (*env)->DeleteLocalRef(env, cls);
    if (name) (*env)->DeleteLocalRef(env, name);
    if (loader_class) (*env)->DeleteLocalRef(env, loader_class);
    if (loader) (*env)->DeleteLocalRef(env, loader);
    (*env)->DeleteLocalRef(env, activity_class);
}

void port_input_hardware_shutdown(void)
{
    pthread_mutex_lock(&g_pad_lock);
    for (unsigned i = 0; i < PORT_INPUT_USER_COUNT; i++)
        g_pads[i] = (port_android_pad){0};
    pthread_mutex_unlock(&g_pad_lock);
}
