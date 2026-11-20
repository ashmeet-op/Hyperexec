cmake_minimum_required(VERSION 3.22.1)

project(mojoexec DESCRIPTION "Android porting utility library")

add_library(mojoexec SHARED
        vulkan_loader.c
        mojoexec.c
        affinity.c
        driver_helper/nsbypass.c
        driver_helper/fake_dlfcn.c
        driver_helper/func_locator.c
        utils.c)

target_include_directories(mojoexec PRIVATE ".")
target_include_directories(mojoexec PUBLIC include)

target_compile_definitions(mojoexec PRIVATE _GNU_SOURCE)

target_link_libraries(mojoexec PRIVATE log android)

if(CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
    target_sources(mojoexec PRIVATE driver_helper/arm64_func_locator.c)
    target_compile_definitions(mojoexec PRIVATE USE_ARM64_LOCATOR)
    target_compile_definitions(mojoexec PRIVATE ENABLE_TURNIP_LOADER)

    add_library(linkerhook SHARED
            driver_helper/hook.c
    )
    target_link_options(linkerhook PRIVATE "-Wl,-z,global")
endif()

target_link_options(mojoexec PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/version.script")

set_target_properties(mojoexec PROPERTIES
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/version.script"
)

add_library(mojoexec_fopen_hook SHARED
        driver_helper/fopen_hook.c)
target_include_directories(mojoexec_fopen_hook PUBLIC include)
target_include_directories(mojoexec_fopen_hook PRIVATE ".")
target_link_options(mojoexec_fopen_hook PRIVATE "-Wl,-z,global")
target_link_libraries(mojoexec_fopen_hook PRIVATE mojoexec)