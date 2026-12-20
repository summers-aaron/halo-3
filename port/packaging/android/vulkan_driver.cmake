# Custom Vulkan drivers on Android (included by port/build/CMakeLists.txt for the android target).
#
# libhalo3_vulkan.so (vulkan_driver.cpp) is the loader the renderer opens. It loads a launcher-selected driver
# through libadrenotools (third_party/libadrenotools), which opens its hook libraries by path from
# nativeLibraryDir: the APK ships them next to libhalo3.so and extracts native libraries (AndroidManifest.xml).
set(adrenotools "${HALO3_REPO}/third_party/libadrenotools")

add_library(halo3_linkernsbypass STATIC "${adrenotools}/lib/linkernsbypass/android_linker_ns.cpp"
                                        "${adrenotools}/lib/linkernsbypass/elf_soname_patcher.cpp")
target_include_directories(halo3_linkernsbypass PUBLIC "${adrenotools}/lib/linkernsbypass")
set_target_properties(halo3_linkernsbypass PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_STANDARD 20)
target_link_libraries(halo3_linkernsbypass PUBLIC android log dl)

add_library(halo3_vulkan SHARED "${HALO3_PORT}/packaging/android/vulkan_driver.cpp" "${adrenotools}/src/driver.cpp")
target_include_directories(halo3_vulkan PRIVATE "${adrenotools}/include" "${adrenotools}/src")
set_target_properties(halo3_vulkan PROPERTIES CXX_STANDARD 20 CXX_VISIBILITY_PRESET hidden)
target_link_libraries(halo3_vulkan PRIVATE halo3_linkernsbypass)
# nodelete keeps the opened driver resident across the renderer's dlclose.
target_link_options(halo3_vulkan PRIVATE "-Wl,-z,nodelete" "-Wl,--exclude-libs,ALL" "-Wl,-z,max-page-size=16384")

# The hooks are loaded by soname into the driver's linker namespace.
add_library(hook_impl SHARED "${adrenotools}/src/hook/hook_impl.cpp")
target_include_directories(hook_impl PRIVATE "${adrenotools}/include")
set_target_properties(hook_impl PROPERTIES CXX_STANDARD 20 CXX_VISIBILITY_PRESET hidden)
target_link_libraries(hook_impl PRIVATE halo3_linkernsbypass)
target_link_options(hook_impl PRIVATE "-Wl,--exclude-libs,ALL" "-Wl,-z,max-page-size=16384")
set(halo3_adrenotools_hooks hook_impl)
foreach(hook IN ITEMS main_hook file_redirect_hook gsl_alloc_hook)
  add_library(${hook} SHARED "${adrenotools}/src/hook/${hook}.c")
  set_target_properties(${hook} PROPERTIES C_VISIBILITY_PRESET hidden)
  target_include_directories(${hook} PRIVATE "${adrenotools}/include")
  target_link_libraries(${hook} PRIVATE hook_impl log dl)
  target_link_options(${hook} PRIVATE "-Wl,-z,global" "-Wl,-z,max-page-size=16384")
  list(APPEND halo3_adrenotools_hooks ${hook})
endforeach()
set(halo3_android_vulkan_targets halo3_vulkan ${halo3_adrenotools_hooks})
