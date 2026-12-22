cmake_minimum_required(VERSION 3.22.1)
project(gaterunner3d LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Build android_native_app_glue as a static library
add_library(native_app_glue STATIC
    ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c
)
target_include_directories(native_app_glue PUBLIC
    ${ANDROID_NDK}/sources/android/native_app_glue
)

# Export ANativeActivity_onCreate so NativeActivity can find it
set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -u ANativeActivity_onCreate")

add_library(gaterunner3d SHARED
    main.cpp
    game.cpp
    glb_loader.cpp
    renderer.cpp
)

target_include_directories(gaterunner3d PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(gaterunner3d
    native_app_glue
    android
    EGL
    GLESv3
    log
    m
)
