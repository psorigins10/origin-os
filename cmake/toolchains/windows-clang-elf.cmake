# Optional explicit toolchain file for native Windows kernel builds.
# The UEFI application is still built separately with ORIGIN_BOOT_CC (MinGW).

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)

find_program(ORIGIN_CLANG_EXECUTABLE NAMES clang REQUIRED)
set(CMAKE_C_COMPILER "${ORIGIN_CLANG_EXECUTABLE}" CACHE FILEPATH "Kernel C compiler")
set(CMAKE_C_COMPILER_TARGET "x86_64-unknown-elf" CACHE STRING "Kernel compiler target")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
