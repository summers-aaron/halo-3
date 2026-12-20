// port/packaging/android: libhalo3_vulkan.so, the Vulkan loader the renderer opens on Android
// (port_vk_load_library, vulkan_host_linux.c).
//
// When the launcher selected a custom driver (the HALO3_GPU_DRIVER_* environment GpuDrivers.applyToProcess sets
// before libhalo3 starts), the driver (Turnip/Mesa or a Qualcomm package) is loaded through libadrenotools;
// otherwise, or when the custom driver exposes no usable GPU, this library forwards to the system libvulkan.so
// unchanged. The outcome goes to HALO3_GPU_DRIVER_STATUS for the launcher's GPU Driver card:
// "custom|system|fallback\n<label>\n<GPU> | Vulkan x.y.z | <driver name> | <driver info>\n".
#include <adrenotools/driver.h>
#include <android/log.h>
#include <dlfcn.h>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <unistd.h>
#include <vulkan/vulkan.h>

#define EXPORT extern "C" __attribute__((visibility("default")))
#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "Halo3GPU", __VA_ARGS__)

namespace {
std::once_flag g_once;
void *g_library;
PFN_vkGetInstanceProcAddr g_gipa;

const char *env(const char *name)
{
    const char *value = getenv(name);
    return value && *value ? value : nullptr;
}

void write_status(const std::string &text)
{
    LOG("%s", text.c_str());
    const char *path = env("HALO3_GPU_DRIVER_STATUS");
    if (!path) return;
    std::string tmp = std::string(path) + ".tmp";
    FILE *f = fopen(tmp.c_str(), "w");
    if (!f) return;
    fputs(text.c_str(), f);
    fclose(f);
    rename(tmp.c_str(), path);
}

// Creates a throwaway instance to confirm the driver exposes a GPU, and names it.
bool describe(PFN_vkGetInstanceProcAddr gipa, std::string *out)
{
    auto create = (PFN_vkCreateInstance)gipa(VK_NULL_HANDLE, "vkCreateInstance");
    if (!create) return false;
    VkApplicationInfo app = {VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion = VK_API_VERSION_1_1;
    VkInstanceCreateInfo info = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    info.pApplicationInfo = &app;
    VkInstance instance = VK_NULL_HANDLE;
    if (create(&info, nullptr, &instance) != VK_SUCCESS) return false;
    auto destroy = (PFN_vkDestroyInstance)gipa(instance, "vkDestroyInstance");
    auto enumerate = (PFN_vkEnumeratePhysicalDevices)gipa(instance, "vkEnumeratePhysicalDevices");
    auto properties = (PFN_vkGetPhysicalDeviceProperties)gipa(instance, "vkGetPhysicalDeviceProperties");
    auto properties2 = (PFN_vkGetPhysicalDeviceProperties2)gipa(instance, "vkGetPhysicalDeviceProperties2");
    bool ok = false;
    uint32_t count = 1;
    VkPhysicalDevice device = VK_NULL_HANDLE;
    VkResult r = enumerate ? enumerate(instance, &count, &device) : VK_ERROR_INITIALIZATION_FAILED;
    if ((r == VK_SUCCESS || r == VK_INCOMPLETE) && count && device && properties) {
        VkPhysicalDeviceProperties p;
        properties(device, &p);
        char text[768];
        VkPhysicalDeviceDriverProperties driver = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
        if (properties2 && p.apiVersion >= VK_API_VERSION_1_2) {
            VkPhysicalDeviceProperties2 p2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &driver};
            properties2(device, &p2);
        }
        snprintf(text, sizeof(text), "%s | Vulkan %u.%u.%u | %s | %s", p.deviceName, VK_VERSION_MAJOR(p.apiVersion),
                 VK_VERSION_MINOR(p.apiVersion), VK_VERSION_PATCH(p.apiVersion), driver.driverName, driver.driverInfo);
        *out = text;
        ok = true;
    }
    if (destroy) destroy(instance, nullptr);
    return ok;
}

void open_driver()
{
    const char *dir = env("HALO3_GPU_DRIVER_DIR"), *name = env("HALO3_GPU_DRIVER_LIB");
    const char *hooks = env("HALO3_GPU_HOOK_DIR"), *redirect = env("HALO3_GPU_REDIRECT_DIR");
    const char *label = env("HALO3_GPU_DRIVER_NAME");
    std::string fallback_reason;
    if (dir && name && hooks) {
        int flags = ADRENOTOOLS_DRIVER_CUSTOM | (redirect ? ADRENOTOOLS_DRIVER_FILE_REDIRECT : 0);
        void *library = adrenotools_open_libvulkan(RTLD_NOW | RTLD_LOCAL, flags, nullptr, hooks, dir, name,
                                                   redirect, nullptr);
        auto gipa = library ? (PFN_vkGetInstanceProcAddr)dlsym(library, "vkGetInstanceProcAddr") : nullptr;
        std::string device;
        if (gipa && describe(gipa, &device)) {
            g_library = library;
            g_gipa = gipa;
            write_status(std::string("custom\n") + (label ? label : name) + "\n" + device + "\n");
            return;
        }
        fallback_reason = library ? "the driver exposed no usable GPU" : "libadrenotools could not load the driver";
        LOG("custom driver %s%s failed: %s; using the system driver", dir, name, fallback_reason.c_str());
    }
    g_library = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    g_gipa = g_library ? (PFN_vkGetInstanceProcAddr)dlsym(g_library, "vkGetInstanceProcAddr") : nullptr;
    std::string device;
    if (g_gipa) describe(g_gipa, &device);
    if (fallback_reason.empty()) {
        write_status("system\nSystem driver\n" + device + "\n");
    } else {
        write_status("fallback\n" + std::string(label ? label : name) + " failed: " + fallback_reason + "\n" + device +
                     "\n");
    }
}

PFN_vkGetInstanceProcAddr loader()
{
    std::call_once(g_once, open_driver);
    return g_gipa;
}
} // namespace

// The renderer asks only for vkGetInstanceProcAddr; the global entry points are exported too so any other
// dlsym-based consumer gets the same driver.
EXPORT PFN_vkVoidFunction vkGetInstanceProcAddr(VkInstance instance, const char *name)
{
    PFN_vkGetInstanceProcAddr gipa = loader();
    return gipa ? gipa(instance, name) : nullptr;
}

EXPORT PFN_vkVoidFunction vkGetDeviceProcAddr(VkDevice device, const char *name)
{
    static PFN_vkGetDeviceProcAddr gdpa =
        loader() ? (PFN_vkGetDeviceProcAddr)loader()(VK_NULL_HANDLE, "vkGetDeviceProcAddr") : nullptr;
    return gdpa ? gdpa(device, name) : nullptr;
}

EXPORT VkResult vkCreateInstance(const VkInstanceCreateInfo *info, const VkAllocationCallbacks *allocator,
                                 VkInstance *instance)
{
    auto fn = loader() ? (PFN_vkCreateInstance)loader()(VK_NULL_HANDLE, "vkCreateInstance") : nullptr;
    return fn ? fn(info, allocator, instance) : VK_ERROR_INITIALIZATION_FAILED;
}

EXPORT VkResult vkEnumerateInstanceVersion(uint32_t *version)
{
    auto fn = loader() ? (PFN_vkEnumerateInstanceVersion)loader()(VK_NULL_HANDLE, "vkEnumerateInstanceVersion")
                       : nullptr;
    if (!fn) {
        *version = VK_API_VERSION_1_0;
        return VK_SUCCESS;
    }
    return fn(version);
}

EXPORT VkResult vkEnumerateInstanceExtensionProperties(const char *layer, uint32_t *count,
                                                       VkExtensionProperties *properties)
{
    auto fn = loader() ? (PFN_vkEnumerateInstanceExtensionProperties)loader()(
                             VK_NULL_HANDLE, "vkEnumerateInstanceExtensionProperties")
                       : nullptr;
    return fn ? fn(layer, count, properties) : VK_ERROR_INITIALIZATION_FAILED;
}

EXPORT VkResult vkEnumerateInstanceLayerProperties(uint32_t *count, VkLayerProperties *properties)
{
    auto fn = loader() ? (PFN_vkEnumerateInstanceLayerProperties)loader()(VK_NULL_HANDLE,
                                                                          "vkEnumerateInstanceLayerProperties")
                       : nullptr;
    return fn ? fn(count, properties) : VK_ERROR_INITIALIZATION_FAILED;
}
