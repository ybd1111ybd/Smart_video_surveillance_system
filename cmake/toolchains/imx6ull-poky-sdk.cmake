set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(IMX6ULL_POKY_SDK_ROOT
    "/opt/fsl-imx-x11/4.1.15-2.1.0"
    CACHE PATH "ATK i.MX6ULL Poky SDK installation directory"
)

set(IMX6ULL_POKY_HOST_SYSROOT
    "${IMX6ULL_POKY_SDK_ROOT}/sysroots/x86_64-pokysdk-linux"
)
set(IMX6ULL_POKY_TARGET_SYSROOT
    "${IMX6ULL_POKY_SDK_ROOT}/sysroots/cortexa7hf-neon-poky-linux-gnueabi"
)
set(IMX6ULL_POKY_TOOLCHAIN_BIN
    "${IMX6ULL_POKY_HOST_SYSROOT}/usr/bin/arm-poky-linux-gnueabi"
)

set(CMAKE_C_COMPILER
    "${IMX6ULL_POKY_TOOLCHAIN_BIN}/arm-poky-linux-gnueabi-gcc"
)
set(CMAKE_CXX_COMPILER
    "${IMX6ULL_POKY_TOOLCHAIN_BIN}/arm-poky-linux-gnueabi-g++"
)
set(CMAKE_AR
    "${IMX6ULL_POKY_TOOLCHAIN_BIN}/arm-poky-linux-gnueabi-ar"
)
set(CMAKE_RANLIB
    "${IMX6ULL_POKY_TOOLCHAIN_BIN}/arm-poky-linux-gnueabi-ranlib"
)
set(CMAKE_STRIP
    "${IMX6ULL_POKY_TOOLCHAIN_BIN}/arm-poky-linux-gnueabi-strip"
)

set(CMAKE_SYSROOT "${IMX6ULL_POKY_TARGET_SYSROOT}")
set(CMAKE_C_FLAGS_INIT
    "-march=armv7ve -mfpu=neon -mfloat-abi=hard -mcpu=cortex-a7"
)
set(CMAKE_CXX_FLAGS_INIT
    "-march=armv7ve -mfpu=neon -mfloat-abi=hard -mcpu=cortex-a7"
)

set(CMAKE_FIND_ROOT_PATH
    "${IMX6ULL_POKY_TARGET_SYSROOT}"
    "${IMX6ULL_POKY_HOST_SYSROOT}"
)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

set(ENV{PKG_CONFIG_SYSROOT_DIR} "${IMX6ULL_POKY_TARGET_SYSROOT}")
set(ENV{PKG_CONFIG_PATH}
    "${IMX6ULL_POKY_TARGET_SYSROOT}/usr/lib/pkgconfig:${IMX6ULL_POKY_TARGET_SYSROOT}/usr/share/pkgconfig"
)
