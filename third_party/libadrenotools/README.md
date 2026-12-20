# libadrenotools (vendored subset)

Custom Vulkan driver loading on Android (Turnip/Mesa or Qualcomm driver packages) for
`port/packaging/android/vulkan_driver.cpp`.

- Upstream: https://github.com/bylaws/libadrenotools at `8fae8ce254dfc1344527e05301e43f37dea2df80`
- `lib/linkernsbypass`: https://github.com/bylaws/liblinkernsbypass at `aa3975893d83ef1bc84c321ec60c65fbf1287887`

Only the driver loader (`src/driver.cpp`), its hook libraries (`src/hook`) and the linker namespace bypass
are kept, unmodified; the BCn enabler and upstream build files are not used. The build is in
`port/packaging/android/vulkan_driver.cmake`. BSD 2-Clause licensed (`LICENSE`, `lib/linkernsbypass/LICENSE`).
