# CMake toolchains

The root `CMakeLists.txt` configures the complete project. Native Windows
selects Clang targeting `x86_64-unknown-elf` for the kernel and MinGW-w64 GCC
for the UEFI application. Linux and WSL2 use the host C compiler for the
kernel and MinGW-w64 GCC for UEFI.

The optional `toolchains/windows-clang-elf.cmake` file can be passed through
`-DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/windows-clang-elf.cmake` when an
explicit native-Windows kernel compiler selection is desired.

Tool paths can be customized with CMake cache variables such as
`ORIGIN_BOOT_CC`, `ORIGIN_NASM`, `ORIGIN_QEMU`, `ORIGIN_GDB`, and
`ORIGIN_OVMF_CODE`.
