cmake_minimum_required(VERSION 3.10) 

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_SYSTEM_NAME Linux)
set(TOOLCHAIN_LIB "/opt/arm-32bit-linux-toolchain")
set(TOOLCHAIN_HOST "${TOOLCHAIN_LIB}/bin/arm-linux-gnueabihf")
set(TOOLCHAIN_CC "${TOOLCHAIN_HOST}-gcc")
set(TOOLCHAIN_CXX "${TOOLCHAIN_HOST}-g++")
set(CMAKE_C_COMPILER ${TOOLCHAIN_CC})
set(CMAKE_CXX_COMPILER ${TOOLCHAIN_CXX})

# ---------- 查找并链接第三方库 ----------
set(LIBS_3RDPARTY ${TOOLCHAIN_LIB}/3rdParty)

include_directories(${LIBS_3RDPARTY}/include)
include_directories(${LIBS_3RDPARTY}/include/glib-2.0)
include_directories(${LIBS_3RDPARTY}/include/glib-2.0/glib)
include_directories(${LIBS_3RDPARTY}/include/glib-2.0/gio)
include_directories(${LIBS_3RDPARTY}/include/glib-2.0/gmodule)
include_directories(${LIBS_3RDPARTY}/include/glib-2.0/gobject)
include_directories(${LIBS_3RDPARTY}/lib/glib-2.0/include)

link_directories(${LIBS_3RDPARTY}/lib)

# ---------- 目标定义 ----------
set(WPAS_EXECUTABLES
    wpas-dbus-new
    wpas-dbus-new-getall
    wpas-dbus-new-signals
    wpas-dbus-new-wps
)

# 为每个可执行文件添加目标
foreach(executable IN LISTS WPAS_EXECUTABLES)
    add_executable(${executable}
        ${executable}.cpp
    )
endforeach()

# ---------- 链接库 ----------
set(COMMON_LIBS
    gio-2.0
    glib-2.0
    gmodule-2.0
    gobject-2.0
    ffi
    pcre2-8
    z
)

# 为所有可执行文件链接公共库
foreach(executable IN LISTS WPAS_EXECUTABLES)
    target_link_libraries(${executable} ${COMMON_LIBS})
endforeach()

# ---------- 编译选项 ----------
# 全局警告选项
add_compile_options(-Wall -Wextra)

# 调试选项
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_options(-g)
endif()

# 设置输出目录
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_BINARY_DIR}/bin)