// port/sdk/xhv (Linux host): the voice runtime's host services (xhv_host.h): the microphone, a thread, the clock.
// macOS builds this file too, with Core Audio capture in place of PulseAudio / ALSA (the __APPLE__ section below).
//
// The microphone is recorded at 16 kHz mono 16-bit through the first backend that opens (each loaded at run time,
// RTLD_LOCAL, so a desktop lacking either library still runs):
//   pulse  libpulse.so.0 (async mainloop + stream, plus source enumeration): PulseAudio, or PipeWire's pulse server;
//   alsa   libasound.so.2: "default" or a specific capture PCM ("alsa:<name>"), 40 ms of buffer.
// Reads wait at most 100 ms on the device before yielding to check stop; a read is one 20 ms frame.
#define _GNU_SOURCE
#include "xhv_host.h"
#include "../runtime/port_config.h"
#include "../runtime/port_runtime.h"

#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#ifdef __APPLE__
#include <AudioUnit/AudioUnit.h>
#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <dispatch/dispatch.h>
#include <math.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#endif

static unsigned str_len(const char *s)
{
    unsigned n = 0;
    while (s != 0 && s[n] != 0)
        n++;
    return n;
}

static void str_copy(char *dst, unsigned cap, const char *src)
{
    if (cap == 0)
        return;
    unsigned i = 0;
    if (src != 0) {
        for (; src[i] != 0 && i + 1 < cap; i++)
            dst[i] = src[i];
    }
    dst[i] = 0;
}

static int str_eq(const char *a, const char *b)
{
    if (a == 0 || b == 0)
        return a == b;
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static int str_starts(const char *s, const char *prefix)
{
    if (s == 0 || prefix == 0)
        return 0;
    while (*prefix) {
        if (*s++ != *prefix++)
            return 0;
    }
    return 1;
}

static int str_ends(const char *s, const char *suffix)
{
    unsigned sl = str_len(s), su = str_len(suffix);
    if (sl < su)
        return 0;
    return str_eq(s + (sl - su), suffix);
}

static int is_default_device(const char *device_id)
{
    return device_id == 0 || device_id[0] == 0 || str_eq(device_id, "default");
}

const char *xhv_host_getenv(const char *name) { return getenv(name); }

void xhv_host_log(const char *text) { port_write_error(text); }

unsigned xhv_host_mic_device(char *out, unsigned capacity)
{
    return (unsigned)port_config_mic_device(out, (unsigned long)capacity);
}

unsigned xhv_host_time_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (unsigned)((unsigned long long)t.tv_sec * 1000ull + (unsigned long long)t.tv_nsec / 1000000ull);
}

void xhv_host_sleep_ms(unsigned milliseconds)
{
    struct timespec t = {(time_t)(milliseconds / 1000u), (long)(milliseconds % 1000u) * 1000000L};
    while (nanosleep(&t, &t) != 0 && errno == EINTR)
        ;
}

// ---- the thread ----

static pthread_t g_thread;
static void (*g_thread_main)(void);

static void *thread_entry(void *parameter)
{
    (void)parameter;
    g_thread_main();
    return 0;
}

int xhv_host_thread_start(void (*main)(void))
{
    g_thread_main = main;
    return pthread_create(&g_thread, 0, thread_entry, 0) == 0;
}

void xhv_host_thread_join(void) { pthread_join(g_thread, 0); }

#ifdef __APPLE__
// ---- macOS: Core Audio (no PulseAudio or ALSA) ----
//
// The microphone is a Core Audio HALOutput (AUHAL) unit with input enabled on element 1 and output disabled. The unit
// delivers mono float at the device's own rate; the real-time input callback low-passes and resamples it to 16 kHz
// mono 16-bit and pushes it into a single-producer/single-consumer lock-free ring. The capture thread
// (xhv_host_capture_read) pops 20 ms frames from the ring, waiting at most 100 ms before yielding to check stop.
//
// Device IDs are Core Audio device UIDs ("default" = the system default input). A default-input change, a device
// list change, a sample-rate change, the device dying or a stalled device restart the unit on the capture thread;
// a selected device that disappears falls back to the default and comes back when it is plugged in again.
//
// Microphone privacy (TCC): the first capture shows the system prompt (Info.plist NSMicrophoneUsageDescription).
// AVCaptureDevice's authorization status (AVFoundation loaded at run time) reports a denial: open refuses, and a
// capture whose prompt is answered "Don't Allow" stops (read returns -1) instead of streaming silence.

static void log_line(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void log_line(const char *format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    xhv_host_log(text);
}

// UTF-8 copy of a CFString, truncated on a character boundary.
static void cfstring_copy(CFStringRef s, char *out, unsigned capacity)
{
    if (capacity == 0)
        return;
    out[0] = 0;
    if (s == 0)
        return;
    if (CFStringGetCString(s, out, (CFIndex)capacity, kCFStringEncodingUTF8))
        return;
    char big[1024];
    if (!CFStringGetCString(s, big, (CFIndex)sizeof(big), kCFStringEncodingUTF8))
        return;
    unsigned n = 0;
    while (big[n] != 0 && n + 1 < capacity)
        n++;
    while (n > 0 && ((unsigned char)big[n] & 0xC0u) == 0x80u)
        n--;
    memcpy(out, big, n);
    out[n] = 0;
}

// ---- Core Audio devices ----

static AudioObjectPropertyAddress prop(AudioObjectPropertySelector selector, AudioObjectPropertyScope scope)
{
    AudioObjectPropertyAddress a = {selector, scope, kAudioObjectPropertyElementMain};
    return a;
}

static AudioObjectID default_input_device(void)
{
    AudioObjectPropertyAddress a = prop(kAudioHardwarePropertyDefaultInputDevice, kAudioObjectPropertyScopeGlobal);
    AudioObjectID device = kAudioObjectUnknown;
    UInt32 size = sizeof(device);
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, 0, &size, &device) != noErr)
        return kAudioObjectUnknown;
    return device;
}

static unsigned input_channels(AudioObjectID device)
{
    AudioObjectPropertyAddress a = prop(kAudioDevicePropertyStreamConfiguration, kAudioObjectPropertyScopeInput);
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize(device, &a, 0, 0, &size) != noErr || size < sizeof(AudioBufferList))
        return 0;
    AudioBufferList *list = (AudioBufferList *)malloc(size);
    if (list == 0)
        return 0;
    unsigned channels = 0;
    if (AudioObjectGetPropertyData(device, &a, 0, 0, &size, list) == noErr) {
        for (UInt32 i = 0; i < list->mNumberBuffers; i++)
            channels += list->mBuffers[i].mNumberChannels;
    }
    free(list);
    return channels;
}

static int device_alive(AudioObjectID device)
{
    AudioObjectPropertyAddress a = prop(kAudioDevicePropertyDeviceIsAlive, kAudioObjectPropertyScopeGlobal);
    UInt32 alive = 0, size = sizeof(alive);
    if (AudioObjectGetPropertyData(device, &a, 0, 0, &size, &alive) != noErr)
        return 0;
    return alive != 0;
}

static void device_string(AudioObjectID device, AudioObjectPropertySelector selector, char *out, unsigned capacity)
{
    if (capacity != 0)
        out[0] = 0;
    AudioObjectPropertyAddress a = prop(selector, kAudioObjectPropertyScopeGlobal);
    CFStringRef s = 0;
    UInt32 size = sizeof(s);
    if (AudioObjectGetPropertyData(device, &a, 0, 0, &size, &s) == noErr && s != 0) {
        cfstring_copy(s, out, capacity);
        CFRelease(s);
    }
}

// All devices (malloc'd), or 0.
static AudioObjectID *all_devices(unsigned *count)
{
    *count = 0;
    AudioObjectPropertyAddress a = prop(kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal);
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &a, 0, 0, &size) != noErr || size == 0)
        return 0;
    AudioObjectID *ids = (AudioObjectID *)malloc(size);
    if (ids == 0)
        return 0;
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, 0, &size, ids) != noErr) {
        free(ids);
        return 0;
    }
    *count = size / (UInt32)sizeof(AudioObjectID);
    return ids;
}

static AudioObjectID find_input_device(const char *uid)
{
    unsigned count = 0;
    AudioObjectID *ids = all_devices(&count);
    AudioObjectID found = kAudioObjectUnknown;
    for (unsigned i = 0; i < count && found == kAudioObjectUnknown; i++) {
        char id[XHV_DEVICE_ID_MAX];
        device_string(ids[i], kAudioDevicePropertyDeviceUID, id, sizeof(id));
        if (id[0] != 0 && strcmp(id, uid) == 0 && input_channels(ids[i]) > 0)
            found = ids[i];
    }
    free(ids);
    return found;
}

unsigned xhv_host_capture_devices(xhv_capture_device *out, unsigned capacity)
{
    if (out == 0 || capacity == 0)
        return 0;
    if (capacity > XHV_MAX_DEVICES)
        capacity = XHV_MAX_DEVICES;
    unsigned total = 0, count = 0;
    AudioObjectID *ids = all_devices(&total);
    for (unsigned i = 0; i < total && count < capacity; i++) {
        if (input_channels(ids[i]) == 0)
            continue;
        xhv_capture_device *dev = &out[count];
        device_string(ids[i], kAudioDevicePropertyDeviceUID, dev->id, sizeof(dev->id));
        if (dev->id[0] == 0 || strcmp(dev->id, "default") == 0 || strcmp(dev->id, "off") == 0)
            continue;
        device_string(ids[i], kAudioObjectPropertyName, dev->name, sizeof(dev->name));
        if (dev->name[0] == 0)
            snprintf(dev->name, sizeof(dev->name), "%s", dev->id);
        int duplicate = 0;
        for (unsigned k = 0; k < count; k++)
            if (strcmp(out[k].id, dev->id) == 0)
                duplicate = 1;
        if (!duplicate)
            count++;
    }
    free(ids);
    return count;
}

// ---- microphone privacy (AVCaptureDevice authorizationStatusForMediaType:, through the Objective-C runtime) ----

enum { k_auth_unknown = -1, k_auth_not_determined = 0, k_auth_restricted = 1, k_auth_denied = 2, k_auth_authorized = 3 };

static struct {
    int tried;
    void *cls;
    void *sel;
    void *media;
    long (*send)(void *, void *, void *);
} g_av;

static int mic_authorization(void)
{
    if (!g_av.tried) {
        g_av.tried = 1;
        void *av = dlopen("/System/Library/Frameworks/AVFoundation.framework/AVFoundation", RTLD_LAZY | RTLD_LOCAL);
        void *(*get_class)(const char *) = (void *(*)(const char *))dlsym(RTLD_DEFAULT, "objc_getClass");
        void *(*register_sel)(const char *) = (void *(*)(const char *))dlsym(RTLD_DEFAULT, "sel_registerName");
        void *send = dlsym(RTLD_DEFAULT, "objc_msgSend");
        void **media = av ? (void **)dlsym(av, "AVMediaTypeAudio") : 0;
        if (get_class && register_sel && send && media && *media) {
            g_av.cls = get_class("AVCaptureDevice");
            g_av.sel = register_sel("authorizationStatusForMediaType:");
            g_av.media = *media;
            g_av.send = (long (*)(void *, void *, void *))send;
        }
    }
    if (g_av.cls == 0 || g_av.send == 0)
        return k_auth_unknown;
    long status = g_av.send(g_av.cls, g_av.sel, g_av.media);
    return status >= k_auth_not_determined && status <= k_auth_authorized ? (int)status : k_auth_unknown;
}

static void log_denied(void)
{
    xhv_host_log("xhv: microphone access denied (System Settings > Privacy & Security > Microphone); "
                 "voice capture off\n");
}

// ---- capture: the AUHAL unit, the resampler, the ring ----

#define RING_SAMPLES 16384u                  // ~1 s at 16 kHz, a power of two
#define RING_MASK (RING_SAMPLES - 1u)
#define RENDER_FRAMES 16384u                 // the largest device slice taken in one callback
#define MAX_LATENCY_SAMPLES 5120u            // 320 ms: a lagging reader skips stale audio
#define KEEP_SAMPLES 640u                    // what remains after a skip: two frames
#define OUT_RATE 16000.0
#define STALL_MS 2000u                       // a running unit without callbacks this long is restarted
#define RETRY_MS 1000u                       // without a device, look for one this often

typedef struct {
    float b0, b1, b2, a1, a2, z1, z2;
} biquad;

static struct {
    // owned by the game thread (open/close) and the capture thread (read); never both at once
    int opened;
    AudioUnit unit;
    AudioObjectID device;
    int system_listeners;
    int explicit_device;
    char requested[XHV_DEVICE_ID_MAX];
    int permission_pending;
    unsigned permission_checked_ms;
    unsigned last_callbacks;
    unsigned last_progress_ms;
    unsigned last_retry_ms;
    // owned by the input callback while the unit runs (set up while it is stopped)
    float render[RENDER_FRAMES];
    double step, pos;
    float last;
    int filter;
    biquad lp[2];
    // shared
    short ring[RING_SAMPLES];
    _Atomic uint32_t write, read;
    _Atomic uint32_t callbacks;
    _Atomic uint32_t dropped;
    _Atomic int reconfigure;
    dispatch_semaphore_t ready;
} g_cap;

static void biquad_lowpass(biquad *f, double rate, double cutoff, double q)
{
    double w0 = 2.0 * M_PI * cutoff / rate, c = cos(w0), alpha = sin(w0) / (2.0 * q), a0 = 1.0 + alpha;
    f->b0 = (float)((1.0 - c) * 0.5 / a0);
    f->b1 = (float)((1.0 - c) / a0);
    f->b2 = f->b0;
    f->a1 = (float)(-2.0 * c / a0);
    f->a2 = (float)((1.0 - alpha) / a0);
    f->z1 = f->z2 = 0.0f;
}

static inline float biquad_run(biquad *f, float x)
{
    float y = f->b0 * x + f->z1;
    f->z1 = f->b1 * x - f->a1 * y + f->z2;
    f->z2 = f->b2 * x - f->a2 * y;
    return y;
}

static void resampler_reset(double device_rate)
{
    g_cap.step = device_rate / OUT_RATE;
    g_cap.pos = 0.0;
    g_cap.last = 0.0f;
    g_cap.filter = device_rate > OUT_RATE + 1.0;
    if (g_cap.filter) {
        // 4th-order Butterworth at 7 kHz, under the 8 kHz Nyquist limit of the output
        biquad_lowpass(&g_cap.lp[0], device_rate, 7000.0, 0.54119610);
        biquad_lowpass(&g_cap.lp[1], device_rate, 7000.0, 1.30656296);
    }
}

static inline short to_pcm16(float v)
{
    v *= 32767.0f;
    if (v > 32767.0f)
        v = 32767.0f;
    if (v < -32768.0f)
        v = -32768.0f;
    return (short)lrintf(v);
}

// Real-time thread: no locks, no allocation, no logging.
static void resample_push(const float *in, UInt32 frames)
{
    uint32_t w = atomic_load_explicit(&g_cap.write, memory_order_relaxed);
    uint32_t r = atomic_load_explicit(&g_cap.read, memory_order_acquire);
    uint32_t dropped = 0;
    double step = g_cap.step, pos = g_cap.pos;
    float last = g_cap.last;
    for (UInt32 i = 0; i < frames; i++) {
        float x = in[i];
        if (x != x)
            x = 0.0f;
        if (g_cap.filter)
            x = biquad_run(&g_cap.lp[1], biquad_run(&g_cap.lp[0], x));
        while (pos < 1.0) {
            float y = last + (x - last) * (float)pos;
            if (w - r < RING_SAMPLES)
                g_cap.ring[w++ & RING_MASK] = to_pcm16(y);
            else
                dropped++;
            pos += step;
        }
        pos -= 1.0;
        last = x;
    }
    g_cap.pos = pos;
    g_cap.last = last;
    atomic_store_explicit(&g_cap.write, w, memory_order_release);
    if (dropped != 0)
        atomic_fetch_add_explicit(&g_cap.dropped, dropped, memory_order_relaxed);
}

static OSStatus input_proc(void *ref, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *time, UInt32 bus,
    UInt32 frames, AudioBufferList *unused)
{
    (void)ref;
    (void)unused;
    atomic_fetch_add_explicit(&g_cap.callbacks, 1u, memory_order_relaxed);
    if (frames > RENDER_FRAMES) {
        atomic_fetch_add_explicit(&g_cap.dropped, frames, memory_order_relaxed);
        return noErr;
    }
    AudioBufferList list;
    list.mNumberBuffers = 1;
    list.mBuffers[0].mNumberChannels = 1;
    list.mBuffers[0].mDataByteSize = frames * (UInt32)sizeof(float);
    list.mBuffers[0].mData = g_cap.render;
    OSStatus status = AudioUnitRender(g_cap.unit, flags, time, bus, frames, &list);
    if (status != noErr)
        return status; // transient (format change in flight); a dead device is caught by its listeners
    resample_push(g_cap.render, frames);
    dispatch_semaphore_signal(g_cap.ready);
    return noErr;
}

// HAL notification thread: only flags the capture thread.
static OSStatus on_property(AudioObjectID object, UInt32 count, const AudioObjectPropertyAddress *addresses,
    void *client)
{
    (void)object;
    (void)count;
    (void)addresses;
    (void)client;
    atomic_store(&g_cap.reconfigure, 1);
    dispatch_semaphore_signal(g_cap.ready);
    return noErr;
}

static const AudioObjectPropertySelector k_system_props[] = {
    kAudioHardwarePropertyDefaultInputDevice, kAudioHardwarePropertyDevices};
static const AudioObjectPropertySelector k_device_props[] = {
    kAudioDevicePropertyDeviceIsAlive, kAudioDevicePropertyNominalSampleRate};

static void watch(AudioObjectID object, const AudioObjectPropertySelector *selectors, unsigned count, int add)
{
    for (unsigned i = 0; i < count; i++) {
        AudioObjectPropertyAddress a = prop(selectors[i], kAudioObjectPropertyScopeGlobal);
        if (add)
            AudioObjectAddPropertyListener(object, &a, on_property, 0);
        else
            AudioObjectRemovePropertyListener(object, &a, on_property, 0);
    }
}

static void stop_unit(void)
{
    if (g_cap.unit != 0) {
        AudioOutputUnitStop(g_cap.unit); // synchronous: no callback runs after it returns
        AudioUnitUninitialize(g_cap.unit);
        AudioComponentInstanceDispose(g_cap.unit);
        g_cap.unit = 0;
    }
    if (g_cap.device != kAudioObjectUnknown) {
        watch(g_cap.device, k_device_props, 2, 0);
        g_cap.device = kAudioObjectUnknown;
    }
}

// Starts capture from `device`; 0 (logged) on failure.
static int start_unit(AudioObjectID device)
{
    AudioComponentDescription desc = {kAudioUnitType_Output, kAudioUnitSubType_HALOutput, kAudioUnitManufacturer_Apple,
        0, 0};
    AudioComponent component = AudioComponentFindNext(0, &desc);
    AudioUnit unit = 0;
    OSStatus status = component ? AudioComponentInstanceNew(component, &unit) : kAudioUnitErr_NoConnection;
    const char *step = "create";
    if (status == noErr) {
        UInt32 on = 1, off = 0;
        step = "enable input";
        status = AudioUnitSetProperty(unit, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Input, 1, &on,
            sizeof(on));
        if (status == noErr)
            status = AudioUnitSetProperty(unit, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Output, 0, &off,
                sizeof(off));
    }
    if (status == noErr) {
        step = "select device";
        status = AudioUnitSetProperty(unit, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 0, &device,
            sizeof(device));
    }
    double rate = 0.0;
    if (status == noErr) {
        step = "read device format";
        AudioStreamBasicDescription hw;
        UInt32 size = sizeof(hw);
        memset(&hw, 0, sizeof(hw));
        status = AudioUnitGetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 1, &hw, &size);
        rate = hw.mSampleRate;
        if (status == noErr && !(rate >= 4000.0 && rate <= 768000.0))
            status = kAudioUnitErr_FormatNotSupported;
    }
    if (status == noErr) {
        step = "set capture format";
        AudioStreamBasicDescription fmt;
        memset(&fmt, 0, sizeof(fmt));
        fmt.mSampleRate = rate; // the AUHAL converts format and channels, not rate: the callback resamples
        fmt.mFormatID = kAudioFormatLinearPCM;
        fmt.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked | kAudioFormatFlagIsNonInterleaved;
        fmt.mBytesPerPacket = 4;
        fmt.mFramesPerPacket = 1;
        fmt.mBytesPerFrame = 4;
        fmt.mChannelsPerFrame = 1;
        fmt.mBitsPerChannel = 32;
        status = AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 1, &fmt,
            sizeof(fmt));
    }
    if (status == noErr) {
        step = "set callback";
        AURenderCallbackStruct callback = {input_proc, 0};
        status = AudioUnitSetProperty(unit, kAudioOutputUnitProperty_SetInputCallback, kAudioUnitScope_Global, 0,
            &callback, sizeof(callback));
    }
    if (status == noErr) {
        step = "initialize";
        resampler_reset(rate);
        g_cap.unit = unit; // the callback reads it; set before the unit can run
        status = AudioUnitInitialize(unit);
    }
    if (status == noErr) {
        step = "start";
        status = AudioOutputUnitStart(unit);
        if (status != noErr)
            AudioUnitUninitialize(unit);
    }
    if (status != noErr) {
        if (unit != 0)
            AudioComponentInstanceDispose(unit);
        g_cap.unit = 0;
        log_line("xhv: the microphone did not start (Core Audio %s failed, error %d)\n", step, (int)status);
        return 0;
    }
    g_cap.device = device;
    watch(device, k_device_props, 2, 1);
    g_cap.last_callbacks = atomic_load(&g_cap.callbacks);
    g_cap.last_progress_ms = xhv_host_time_ms();
    return 1;
}

// The device capture should use now: the selected one while it is present, else the default (or unknown).
static AudioObjectID wanted_device(void)
{
    if (g_cap.explicit_device) {
        AudioObjectID device = find_input_device(g_cap.requested);
        if (device != kAudioObjectUnknown)
            return device;
    }
    AudioObjectID device = default_input_device();
    if (device != kAudioObjectUnknown && input_channels(device) == 0)
        device = kAudioObjectUnknown;
    return device;
}

static void log_device(const char *what, AudioObjectID device)
{
    char name[XHV_DEVICE_NAME_MAX];
    device_string(device, kAudioObjectPropertyName, name, sizeof(name));
    log_line("xhv: %s [%s]\n", what, name[0] ? name : "unnamed");
}

// Capture thread: follow device changes. Returns 1 while a unit runs, 0 while there is no device.
static int reconfigure_device(int force)
{
    AudioObjectID want = wanted_device();
    if (!force && want == g_cap.device && g_cap.unit != 0 && device_alive(want))
        return 1;
    int had_unit = g_cap.unit != 0;
    stop_unit();
    if (want == kAudioObjectUnknown) {
        if (had_unit)
            xhv_host_log("xhv: the microphone was disconnected; waiting for an input device\n");
        return 0;
    }
    if (!start_unit(want))
        return 0;
    log_device("microphone is now", want);
    return 1;
}

static void reset_ring(void)
{
    atomic_store(&g_cap.write, 0u);
    atomic_store(&g_cap.read, 0u);
    atomic_store(&g_cap.dropped, 0u);
}

int xhv_host_capture_open(const char *device_id, const char **backend)
{
    if (g_cap.opened)
        xhv_host_capture_close();

    int auth = mic_authorization();
    if (auth == k_auth_denied || auth == k_auth_restricted) {
        log_denied();
        return 0;
    }
    g_cap.permission_pending = auth == k_auth_not_determined;
    g_cap.permission_checked_ms = xhv_host_time_ms();

    if (g_cap.ready == 0)
        g_cap.ready = dispatch_semaphore_create(0);
    g_cap.explicit_device = !is_default_device(device_id);
    snprintf(g_cap.requested, sizeof(g_cap.requested), "%s", g_cap.explicit_device ? device_id : "default");

    AudioObjectID device = kAudioObjectUnknown;
    if (g_cap.explicit_device) {
        device = find_input_device(g_cap.requested);
        if (device == kAudioObjectUnknown)
            xhv_host_log("xhv: selected microphone unavailable; falling back to default\n");
    }
    if (device == kAudioObjectUnknown)
        device = wanted_device();
    if (device == kAudioObjectUnknown) {
        xhv_host_log("xhv: no microphone (Core Audio has no input device)\n");
        return 0;
    }

    reset_ring();
    atomic_store(&g_cap.reconfigure, 0);
    watch(kAudioObjectSystemObject, k_system_props, 2, 1);
    g_cap.system_listeners = 1;
    if (!start_unit(device)) {
        watch(kAudioObjectSystemObject, k_system_props, 2, 0);
        g_cap.system_listeners = 0;
        return 0;
    }
    if (g_cap.permission_pending)
        xhv_host_log("xhv: asking for microphone access (System Settings > Privacy & Security > Microphone)\n");
    g_cap.last_retry_ms = xhv_host_time_ms();
    g_cap.opened = 1;
    *backend = "coreaudio";
    return 1;
}

int xhv_host_capture_read(short *pcm, unsigned samples)
{
    if (!g_cap.opened || pcm == 0)
        return -1;
    if (samples == 0)
        return 1;
    if (samples > RING_SAMPLES / 2u)
        return -1;
    unsigned start = xhv_host_time_ms();
    unsigned done = 0;
    for (;;) {
        unsigned now = xhv_host_time_ms();

        if (g_cap.permission_pending && (unsigned)(now - g_cap.permission_checked_ms) >= 500u) {
            g_cap.permission_checked_ms = now;
            int auth = mic_authorization();
            if (auth == k_auth_denied || auth == k_auth_restricted) {
                log_denied();
                return -1;
            }
            if (auth != k_auth_not_determined)
                g_cap.permission_pending = 0;
        }

        if (atomic_exchange(&g_cap.reconfigure, 0)) {
            reconfigure_device(0);
            g_cap.last_retry_ms = now;
        }
        if (g_cap.unit == 0) {
            if ((unsigned)(now - g_cap.last_retry_ms) >= RETRY_MS) {
                g_cap.last_retry_ms = now;
                reconfigure_device(0);
            }
        } else if (!g_cap.permission_pending) {
            unsigned callbacks = atomic_load_explicit(&g_cap.callbacks, memory_order_relaxed);
            if (callbacks != g_cap.last_callbacks) {
                g_cap.last_callbacks = callbacks;
                g_cap.last_progress_ms = now;
            } else if ((unsigned)(now - g_cap.last_progress_ms) >= STALL_MS) {
                xhv_host_log("xhv: the microphone stalled; restarting it\n");
                reconfigure_device(1);
                g_cap.last_retry_ms = now;
                g_cap.last_progress_ms = now;
            }
        }

        uint32_t r = atomic_load_explicit(&g_cap.read, memory_order_relaxed);
        uint32_t w = atomic_load_explicit(&g_cap.write, memory_order_acquire);
        uint32_t avail = w - r;
        if (done == 0 && avail > MAX_LATENCY_SAMPLES) {
            r = w - KEEP_SAMPLES; // fell behind (a suspended process): no burst of stale frames
            avail = KEEP_SAMPLES;
        }
        unsigned take = avail < samples - done ? (unsigned)avail : samples - done;
        for (unsigned i = 0; i < take; i++)
            pcm[done + i] = g_cap.ring[(r + i) & RING_MASK];
        atomic_store_explicit(&g_cap.read, r + take, memory_order_release);
        done += take;
        if (done == samples)
            return 1;

        unsigned elapsed = (unsigned)(xhv_host_time_ms() - start);
        if (elapsed >= 100u) {
            if (done == 0)
                return 0;
            memset(pcm + done, 0, (size_t)(samples - done) * sizeof(short));
            return 1;
        }
        dispatch_semaphore_wait(g_cap.ready,
            dispatch_time(DISPATCH_TIME_NOW, (int64_t)(100u - elapsed) * (int64_t)NSEC_PER_MSEC));
    }
}

void xhv_host_capture_close(void)
{
    stop_unit();
    if (g_cap.system_listeners) {
        watch(kAudioObjectSystemObject, k_system_props, 2, 0);
        g_cap.system_listeners = 0;
    }
    atomic_store(&g_cap.reconfigure, 0);
    reset_ring();
    g_cap.permission_pending = 0;
    g_cap.opened = 0;
}

#else // PulseAudio / ALSA

// ---- PulseAudio (libpulse.so.0 async mainloop + stream, bounded 100 ms waits, zero UAF on stop) ----

typedef struct {
    int format;
    unsigned rate;
    unsigned char channels;
} pa_sample_spec_t;
typedef struct {
    unsigned maxlength, tlength, prebuf, minreq, fragsize;
} pa_buffer_attr_t;
#define PA_SAMPLE_S16LE 3
#define PA_STREAM_ADJUST_LATENCY 0x2000

// Prefix of pa_source_info (pulse/introspect.h): stable across PulseAudio and PipeWire.
typedef struct {
    const char *name;
    uint32_t index;
    const char *description;
} pa_source_info_head_t;

#define PA_CONTEXT_READY 4
#define PA_CONTEXT_FAILED 5
#define PA_CONTEXT_TERMINATED 6
#define PA_STREAM_READY 2
#define PA_STREAM_FAILED 3
#define PA_STREAM_TERMINATED 4
#define PA_OPERATION_RUNNING 0

static struct {
    void *library;
    int tried;
    void *(*mainloop_new)(void);
    void (*mainloop_free)(void *);
    void *(*mainloop_get_api)(void *);
    int (*mainloop_prepare)(void *, int);
    int (*mainloop_poll)(void *);
    int (*mainloop_dispatch)(void *);
    int (*mainloop_iterate)(void *, int, int *);
    void *(*context_new)(void *, const char *);
    void (*context_unref)(void *);
    int (*context_connect)(void *, const char *, int, const void *);
    void (*context_disconnect)(void *);
    int (*context_get_state)(const void *);
    void *(*context_get_source_info_list)(void *, void (*)(void *, const pa_source_info_head_t *, int, void *), void *);
    int (*operation_get_state)(const void *);
    void (*operation_unref)(void *);
    void *(*stream_new)(void *, const char *, const pa_sample_spec_t *, const void *);
    void (*stream_unref)(void *);
    int (*stream_connect_record)(void *, const char *, const pa_buffer_attr_t *, int);
    int (*stream_disconnect)(void *);
    int (*stream_get_state)(const void *);
    int (*stream_peek)(void *, const void **, size_t *);
    int (*stream_drop)(void *);
} g_pa;

static struct {
    void *ml;
    void *ctx;
    void *stream;
    size_t peek_offset;
} g_pulse;

static int load_pulse(void)
{
    if (!g_pa.tried) {
        g_pa.tried = 1;
        g_pa.library = dlopen("libpulse.so.0", RTLD_NOW | RTLD_LOCAL);
        if (g_pa.library != 0) {
            *(void **)&g_pa.mainloop_new = dlsym(g_pa.library, "pa_mainloop_new");
            *(void **)&g_pa.mainloop_free = dlsym(g_pa.library, "pa_mainloop_free");
            *(void **)&g_pa.mainloop_get_api = dlsym(g_pa.library, "pa_mainloop_get_api");
            *(void **)&g_pa.mainloop_prepare = dlsym(g_pa.library, "pa_mainloop_prepare");
            *(void **)&g_pa.mainloop_poll = dlsym(g_pa.library, "pa_mainloop_poll");
            *(void **)&g_pa.mainloop_dispatch = dlsym(g_pa.library, "pa_mainloop_dispatch");
            *(void **)&g_pa.mainloop_iterate = dlsym(g_pa.library, "pa_mainloop_iterate");
            *(void **)&g_pa.context_new = dlsym(g_pa.library, "pa_context_new");
            *(void **)&g_pa.context_unref = dlsym(g_pa.library, "pa_context_unref");
            *(void **)&g_pa.context_connect = dlsym(g_pa.library, "pa_context_connect");
            *(void **)&g_pa.context_disconnect = dlsym(g_pa.library, "pa_context_disconnect");
            *(void **)&g_pa.context_get_state = dlsym(g_pa.library, "pa_context_get_state");
            *(void **)&g_pa.context_get_source_info_list = dlsym(g_pa.library, "pa_context_get_source_info_list");
            *(void **)&g_pa.operation_get_state = dlsym(g_pa.library, "pa_operation_get_state");
            *(void **)&g_pa.operation_unref = dlsym(g_pa.library, "pa_operation_unref");
            *(void **)&g_pa.stream_new = dlsym(g_pa.library, "pa_stream_new");
            *(void **)&g_pa.stream_unref = dlsym(g_pa.library, "pa_stream_unref");
            *(void **)&g_pa.stream_connect_record = dlsym(g_pa.library, "pa_stream_connect_record");
            *(void **)&g_pa.stream_disconnect = dlsym(g_pa.library, "pa_stream_disconnect");
            *(void **)&g_pa.stream_get_state = dlsym(g_pa.library, "pa_stream_get_state");
            *(void **)&g_pa.stream_peek = dlsym(g_pa.library, "pa_stream_peek");
            *(void **)&g_pa.stream_drop = dlsym(g_pa.library, "pa_stream_drop");
        }
    }
    return g_pa.mainloop_new && g_pa.mainloop_free && g_pa.mainloop_get_api && g_pa.mainloop_prepare &&
           g_pa.mainloop_poll && g_pa.mainloop_dispatch && g_pa.mainloop_iterate && g_pa.context_new &&
           g_pa.context_unref && g_pa.context_connect && g_pa.context_disconnect && g_pa.context_get_state;
}

static int pa_step(void *ml, int timeout_us)
{
    if (g_pa.mainloop_prepare(ml, timeout_us) < 0)
        return -1;
    int rc = g_pa.mainloop_poll(ml);
    if (rc < 0)
        return errno == EINTR ? 0 : -1;
    if (g_pa.mainloop_dispatch(ml) < 0)
        return -1;
    return 1;
}

typedef struct {
    xhv_capture_device *out;
    unsigned capacity;
    unsigned count;
    int done;
} pa_enum_ctx;

static void pa_source_cb(void *ctx, const pa_source_info_head_t *info, int eol, void *userdata)
{
    (void)ctx;
    pa_enum_ctx *state = (pa_enum_ctx *)userdata;
    if (eol != 0) {
        state->done = 1;
        return;
    }
    if (info == 0 || info->name == 0 || info->name[0] == 0)
        return;
    // Skip sink monitor/loopback sources (PulseAudio and PipeWire always suffix them ".monitor").
    if (str_ends(info->name, ".monitor"))
        return;
    if (state->count >= state->capacity)
        return;
    for (unsigned i = 0; i < state->count; i++) {
        if (str_eq(state->out[i].id, info->name))
            return;
    }
    xhv_capture_device *dev = &state->out[state->count++];
    str_copy(dev->id, sizeof(dev->id), info->name);
    const char *label = (info->description != 0 && info->description[0] != 0) ? info->description : info->name;
    str_copy(dev->name, sizeof(dev->name), label);
}

static unsigned enum_pulse(xhv_capture_device *out, unsigned capacity)
{
    if (!load_pulse() || !g_pa.context_get_source_info_list || !g_pa.operation_get_state || !g_pa.operation_unref)
        return 0;

    void *ml = g_pa.mainloop_new();
    if (ml == 0)
        return 0;
    void *api = g_pa.mainloop_get_api(ml);
    void *ctx = api ? g_pa.context_new(api, "Halo 3") : 0;
    if (ctx == 0) {
        g_pa.mainloop_free(ml);
        return 0;
    }
    pa_enum_ctx state = {out, capacity, 0, 0};
    if (g_pa.context_connect(ctx, 0, 0, 0) == 0) {
        unsigned start = xhv_host_time_ms();
        int ready = 0;
        while ((unsigned)(xhv_host_time_ms() - start) < 500u) {
            int s = g_pa.context_get_state(ctx);
            if (s == PA_CONTEXT_READY) {
                ready = 1;
                break;
            }
            if (s == PA_CONTEXT_FAILED || s == PA_CONTEXT_TERMINATED)
                break;
            if (g_pa.mainloop_iterate(ml, 0, 0) <= 0)
                xhv_host_sleep_ms(2);
        }
        if (ready) {
            void *op = g_pa.context_get_source_info_list(ctx, pa_source_cb, &state);
            if (op != 0) {
                while (!state.done && (unsigned)(xhv_host_time_ms() - start) < 500u) {
                    int s = g_pa.context_get_state(ctx);
                    if (s == PA_CONTEXT_FAILED || s == PA_CONTEXT_TERMINATED)
                        break;
                    if (g_pa.operation_get_state(op) != PA_OPERATION_RUNNING)
                        break;
                    if (g_pa.mainloop_iterate(ml, 0, 0) <= 0)
                        xhv_host_sleep_ms(2);
                }
                g_pa.operation_unref(op);
            }
        }
        g_pa.context_disconnect(ctx);
    }
    g_pa.context_unref(ctx);
    g_pa.mainloop_free(ml);
    return state.count;
}

static void close_pulse_handles(void)
{
    if (g_pulse.stream != 0) {
        g_pa.stream_disconnect(g_pulse.stream);
        g_pa.stream_unref(g_pulse.stream);
        g_pulse.stream = 0;
    }
    if (g_pulse.ctx != 0) {
        g_pa.context_disconnect(g_pulse.ctx);
        g_pa.context_unref(g_pulse.ctx);
        g_pulse.ctx = 0;
    }
    if (g_pulse.ml != 0) {
        g_pa.mainloop_free(g_pulse.ml);
        g_pulse.ml = 0;
    }
    g_pulse.peek_offset = 0;
}

static int open_pulse(const char *device_id)
{
    if (!load_pulse() || !g_pa.stream_new || !g_pa.stream_unref || !g_pa.stream_connect_record ||
        !g_pa.stream_disconnect || !g_pa.stream_get_state || !g_pa.stream_peek || !g_pa.stream_drop)
        return 0;
    const char *dev = 0;
    if (!is_default_device(device_id)) {
        dev = str_starts(device_id, "pulse:") ? device_id + 6 : device_id;
        if (dev[0] == 0)
            dev = 0;
    }
    void *ml = g_pa.mainloop_new();
    if (ml == 0)
        return 0;
    void *api = g_pa.mainloop_get_api(ml);
    void *ctx = api ? g_pa.context_new(api, "Halo 3") : 0;
    if (ctx == 0) {
        g_pa.mainloop_free(ml);
        return 0;
    }
    if (g_pa.context_connect(ctx, 0, 0, 0) != 0) {
        g_pa.context_unref(ctx);
        g_pa.mainloop_free(ml);
        return 0;
    }
    unsigned start = xhv_host_time_ms();
    int ready = 0;
    while ((unsigned)(xhv_host_time_ms() - start) < 1000u) {
        int s = g_pa.context_get_state(ctx);
        if (s == PA_CONTEXT_READY) {
            ready = 1;
            break;
        }
        if (s == PA_CONTEXT_FAILED || s == PA_CONTEXT_TERMINATED)
            break;
        if (pa_step(ml, 20000) < 0)
            break;
    }
    if (!ready) {
        g_pa.context_disconnect(ctx);
        g_pa.context_unref(ctx);
        g_pa.mainloop_free(ml);
        return 0;
    }
    pa_sample_spec_t spec = {PA_SAMPLE_S16LE, 16000u, 1};
    // fragments of 20 ms (640 bytes), the rest the server's defaults
    pa_buffer_attr_t attr = {(unsigned)-1, (unsigned)-1, (unsigned)-1, (unsigned)-1, 640u};
    void *stream = g_pa.stream_new(ctx, "voice chat", &spec, 0);
    if (stream == 0 || g_pa.stream_connect_record(stream, dev, &attr, PA_STREAM_ADJUST_LATENCY) != 0) {
        if (stream != 0)
            g_pa.stream_unref(stream);
        g_pa.context_disconnect(ctx);
        g_pa.context_unref(ctx);
        g_pa.mainloop_free(ml);
        return 0;
    }
    start = xhv_host_time_ms();
    ready = 0;
    while ((unsigned)(xhv_host_time_ms() - start) < 1000u) {
        int cs = g_pa.context_get_state(ctx);
        int ss = g_pa.stream_get_state(stream);
        if (cs == PA_CONTEXT_FAILED || cs == PA_CONTEXT_TERMINATED ||
            ss == PA_STREAM_FAILED || ss == PA_STREAM_TERMINATED)
            break;
        if (ss == PA_STREAM_READY) {
            ready = 1;
            break;
        }
        if (pa_step(ml, 20000) < 0)
            break;
    }
    if (!ready) {
        g_pa.stream_disconnect(stream);
        g_pa.stream_unref(stream);
        g_pa.context_disconnect(ctx);
        g_pa.context_unref(ctx);
        g_pa.mainloop_free(ml);
        return 0;
    }
    g_pulse.ml = ml;
    g_pulse.ctx = ctx;
    g_pulse.stream = stream;
    g_pulse.peek_offset = 0;
    return 1;
}

// ---- ALSA ----

#define SND_PCM_STREAM_CAPTURE 1
#define SND_PCM_FORMAT_S16_LE 2
#define SND_PCM_ACCESS_RW_INTERLEAVED 3

static struct {
    void *library;
    void *pcm;
    int (*pcm_open)(void **, const char *, int, int);
    int (*pcm_set_params)(void *, int, int, unsigned, unsigned, int, unsigned);
    int (*pcm_wait)(void *, int);
    long (*pcm_readi)(void *, void *, unsigned long);
    int (*pcm_recover)(void *, int, int);
    int (*pcm_close)(void *);
    int (*device_name_hint)(int, const char *, void ***);
    char *(*device_name_get_hint)(const void *, const char *);
    int (*device_name_free_hint)(void **);
} g_alsa;

static int load_alsa(void)
{
    if (g_alsa.library == 0)
        g_alsa.library = dlopen("libasound.so.2", RTLD_NOW | RTLD_LOCAL);
    if (g_alsa.library == 0)
        return 0;
    *(void **)&g_alsa.pcm_open = dlsym(g_alsa.library, "snd_pcm_open");
    *(void **)&g_alsa.pcm_set_params = dlsym(g_alsa.library, "snd_pcm_set_params");
    *(void **)&g_alsa.pcm_wait = dlsym(g_alsa.library, "snd_pcm_wait");
    *(void **)&g_alsa.pcm_readi = dlsym(g_alsa.library, "snd_pcm_readi");
    *(void **)&g_alsa.pcm_recover = dlsym(g_alsa.library, "snd_pcm_recover");
    *(void **)&g_alsa.pcm_close = dlsym(g_alsa.library, "snd_pcm_close");
    *(void **)&g_alsa.device_name_hint = dlsym(g_alsa.library, "snd_device_name_hint");
    *(void **)&g_alsa.device_name_get_hint = dlsym(g_alsa.library, "snd_device_name_get_hint");
    *(void **)&g_alsa.device_name_free_hint = dlsym(g_alsa.library, "snd_device_name_free_hint");
    return g_alsa.pcm_open && g_alsa.pcm_set_params && g_alsa.pcm_readi && g_alsa.pcm_recover && g_alsa.pcm_close;
}

static unsigned enum_alsa(xhv_capture_device *out, unsigned capacity)
{
    if (!load_alsa() || !g_alsa.device_name_hint || !g_alsa.device_name_get_hint || !g_alsa.device_name_free_hint)
        return 0;
    void **hints = 0;
    if (g_alsa.device_name_hint(-1, "pcm", &hints) != 0 || hints == 0)
        return 0;
    unsigned count = 0;
    for (void **h = hints; *h != 0 && count < capacity; h++) {
        char *name = g_alsa.device_name_get_hint(*h, "NAME");
        char *desc = g_alsa.device_name_get_hint(*h, "DESC");
        char *ioid = g_alsa.device_name_get_hint(*h, "IOID");
        int capture = (ioid == 0 || str_eq(ioid, "Input"));
        if (capture && name != 0 && name[0] != 0 && !str_eq(name, "null") && !str_eq(name, "default") &&
            !str_eq(name, "sysdefault") && !str_eq(name, "pulse") && !str_eq(name, "pipewire")) {
            char full_id[XHV_DEVICE_ID_MAX];
            str_copy(full_id, sizeof(full_id), "alsa:");
            unsigned p = 5;
            for (unsigned i = 0; name[i] != 0 && p + 1 < sizeof(full_id); i++)
                full_id[p++] = name[i];
            full_id[p] = 0;
            int dup = 0;
            for (unsigned i = 0; i < count; i++)
                if (str_eq(out[i].id, full_id))
                    dup = 1;
            if (!dup) {
                xhv_capture_device *dev = &out[count++];
                str_copy(dev->id, sizeof(dev->id), full_id);
                // First line of DESC, or fall back to the PCM name.
                if (desc != 0 && desc[0] != 0) {
                    unsigned k = 0;
                    for (; desc[k] != 0 && desc[k] != '\n' && desc[k] != '\r' && k + 1 < sizeof(dev->name); k++)
                        dev->name[k] = desc[k];
                    dev->name[k] = 0;
                } else {
                    str_copy(dev->name, sizeof(dev->name), name);
                }
            }
        }
        if (name)
            free(name);
        if (desc)
            free(desc);
        if (ioid)
            free(ioid);
    }
    g_alsa.device_name_free_hint(hints);
    return count;
}

static int open_alsa(const char *device_id)
{
    if (!load_alsa())
        return 0;
    const char *pcm_name = "default";
    if (!is_default_device(device_id)) {
        pcm_name = str_starts(device_id, "alsa:") ? device_id + 5 : device_id;
        if (pcm_name[0] == 0)
            pcm_name = "default";
    }
    if (g_alsa.pcm_open(&g_alsa.pcm, pcm_name, SND_PCM_STREAM_CAPTURE, 0) < 0)
        return 0;
    if (g_alsa.pcm_set_params(g_alsa.pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 1, 16000u, 1,
            40000u) < 0) {
        g_alsa.pcm_close(g_alsa.pcm);
        g_alsa.pcm = 0;
        return 0;
    }
    return 1;
}

unsigned xhv_host_capture_devices(xhv_capture_device *out, unsigned capacity)
{
    if (out == 0 || capacity == 0)
        return 0;
    if (capacity > XHV_MAX_DEVICES)
        capacity = XHV_MAX_DEVICES;
    unsigned count = enum_pulse(out, capacity);
    if (count > 0)
        return count;
    return enum_alsa(out, capacity);
}

static enum { k_none, k_pulse, k_alsa } g_backend;

int xhv_host_capture_open(const char *device_id, const char **backend)
{
    int explicit_dev = !is_default_device(device_id);
    if (explicit_dev && str_starts(device_id, "alsa:")) {
        if (open_alsa(device_id)) {
            g_backend = k_alsa;
            *backend = "alsa";
            return 1;
        }
        xhv_host_log("xhv: selected ALSA microphone unavailable; falling back to default\n");
    } else if (explicit_dev) {
        if (open_pulse(device_id)) {
            g_backend = k_pulse;
            *backend = "pulse";
            return 1;
        }
        if (open_alsa(device_id)) {
            g_backend = k_alsa;
            *backend = "alsa";
            return 1;
        }
        xhv_host_log("xhv: selected microphone unavailable; falling back to default\n");
    }
    if (open_pulse(0)) {
        g_backend = k_pulse;
        *backend = "pulse";
        return 1;
    }
    if (open_alsa(0)) {
        g_backend = k_alsa;
        *backend = "alsa";
        return 1;
    }
    xhv_host_log("xhv: no microphone (neither libpulse.so.0 nor libasound.so.2 opened a capture stream)\n");
    return 0;
}

int xhv_host_capture_read(short *pcm, unsigned samples)
{
    if (g_backend == k_pulse) {
        unsigned char *dst = (unsigned char *)pcm;
        size_t total = (size_t)samples * 2u;
        size_t done = 0;
        unsigned start = xhv_host_time_ms();
        while (done < total) {
            if (g_pa.context_get_state(g_pulse.ctx) != PA_CONTEXT_READY ||
                g_pa.stream_get_state(g_pulse.stream) != PA_STREAM_READY)
                return -1;
            const void *data = 0;
            size_t nbytes = 0;
            if (g_pa.stream_peek(g_pulse.stream, &data, &nbytes) < 0)
                return -1;
            if (nbytes > 0) {
                if (g_pulse.peek_offset >= nbytes) {
                    g_pa.stream_drop(g_pulse.stream);
                    g_pulse.peek_offset = 0;
                    continue;
                }
                size_t avail = nbytes - g_pulse.peek_offset;
                size_t need = total - done;
                size_t take = avail < need ? avail : need;
                if (data != 0)
                    __builtin_memcpy(dst + done, (const unsigned char *)data + g_pulse.peek_offset, take);
                else
                    __builtin_memset(dst + done, 0, take);
                done += take;
                g_pulse.peek_offset += take;
                if (g_pulse.peek_offset >= nbytes) {
                    g_pa.stream_drop(g_pulse.stream);
                    g_pulse.peek_offset = 0;
                }
                continue;
            }
            unsigned elapsed = (unsigned)(xhv_host_time_ms() - start);
            if (elapsed >= 100u) {
                if (done == 0)
                    return 0;
                __builtin_memset(dst + done, 0, total - done);
                return 1;
            }
            if (pa_step(g_pulse.ml, (int)((100u - elapsed) * 1000u)) < 0)
                return -1;
        }
        return 1;
    }
    if (g_backend == k_alsa) {
        unsigned done = 0;
        unsigned start = xhv_host_time_ms();
        while (done < samples) {
            if (g_alsa.pcm_wait != 0) {
                unsigned elapsed = (unsigned)(xhv_host_time_ms() - start);
                if (elapsed >= 100u) {
                    if (done == 0)
                        return 0;
                    while (done < samples)
                        pcm[done++] = 0;
                    return 1;
                }
                int ready = g_alsa.pcm_wait(g_alsa.pcm, (int)(100u - elapsed));
                if (ready == 0) {
                    if (done == 0)
                        return 0;
                    while (done < samples)
                        pcm[done++] = 0;
                    return 1;
                }
                if (ready < 0) {
                    if (g_alsa.pcm_recover(g_alsa.pcm, ready, 1) < 0)
                        return -1;
                    continue;
                }
            }
            long n = g_alsa.pcm_readi(g_alsa.pcm, pcm + done, samples - done);
            if (n < 0) {
                if (g_alsa.pcm_recover(g_alsa.pcm, (int)n, 1) < 0)
                    return -1;
                continue;
            }
            if (n == 0) {
                xhv_host_sleep_ms(1);
                continue;
            }
            done += (unsigned)n;
        }
        return 1;
    }
    return -1;
}

void xhv_host_capture_close(void)
{
    if (g_backend == k_pulse) {
        close_pulse_handles();
    } else if (g_backend == k_alsa && g_alsa.pcm != 0) {
        g_alsa.pcm_close(g_alsa.pcm);
        g_alsa.pcm = 0;
    }
    g_backend = k_none;
}

#endif // __APPLE__
