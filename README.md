# sys_info

C library. `sys_info_get(int json)` returns a UTF-8 string (`0` text, `1` compact JSON, `2` pretty JSON). Free it with `sys_info_free()`. Optional `sysinfo` program prints the same string.

`os_type`: `0` unknown, `1` Linux, `2` Windows, `3` macOS.

## Examples

**Linux**

```text
Linux 7.1.6-arch1-1; Hyprland; wayland
```

```json
{
  "os_type": 1,
  "details": {
    "os_name": "Linux",
    "version": "7.1.6-arch1-1",
    "version2": "Hyprland",
    "additional": "wayland"
  }
}
```

**Windows**

```text
Microsoft Windows 11 Pro 25H2 10.0.26200.9168
```

```json
{
  "os_type": 2,
  "details": {
    "os_name": "Microsoft Windows 11",
    "version": "10.0.26200.9168",
    "version2": "25H2",
    "additional": "Pro"
  }
}
```

**Wine**

```text
Wine Windows 11 Pro 10.0.22000.588
```

```json
{
  "os_type": 2,
  "details": {
    "os_name": "Wine Windows 11",
    "version": "10.0.22000.588",
    "version2": "",
    "additional": "Pro"
  }
}
```

**macOS**

```text
macOS Sequoia 15.5 (24F74); Darwin 24.5.0 arm64
```

```json
{
  "os_type": 3,
  "details": {
    "os_name": "macOS",
    "version": "Darwin 24.5.0 arm64",
    "version2": "Sequoia 15.5",
    "additional": "24F74"
  }
}
```

## API

```c
#include "sys_info.h"

char *sys_info_get(int json);
void  sys_info_free(char *);
```

## Build on Linux

Dependencies: CMake 3.16+, a C compiler (GCC or Clang), and optionally Ninja.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/bin/sysinfo
```

Static library instead of shared:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF
cmake --build build
```

Skip the console app:

```sh
cmake -B build -DSYS_INFO_BUILD_CLI=OFF
```

Install (library, header, pkg-config, CMake package):

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build build
sudo cmake --install build
```

## Build on Windows

### Visual Studio (MSVC)

From a “x64 Native Tools” Developer Command Prompt, or any shell with `cmake` and MSVC on `PATH`:

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\bin\Release\sysinfo.exe
```

Visual Studio 16 2019 also works (`-G "Visual Studio 16 2019" -A x64`). For 32-bit, use `-A Win32`.

Ninja + MSVC:

```bat
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### MinGW-w64 (MSYS2)

In an MSYS2 UCRT64 or MINGW64 shell:

```sh
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/bin/sysinfo.exe
```

The DLL (`sys_info.dll`) and `sysinfo.exe` are placed in the same `build/bin` directory so the executable can load the library without extra `PATH` setup.

## Cross-compile

Toolchains live in `cmake/`. Configure from the source tree on Linux (or any host that has the matching cross compiler).

### Linux → Windows x86_64 (MinGW-w64)

```sh
# Debian/Ubuntu: sudo apt install gcc-mingw-w64-x86-64 cmake ninja-build
# Arch:          sudo pacman -S mingw-w64-gcc cmake ninja

cmake -B build-win64 -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-w64-x86_64.cmake
cmake --build build-win64
```

Outputs:

- `build-win64/bin/sysinfo.exe`
- `build-win64/bin/libsys_info.dll`
- `build-win64/lib/libsys_info.dll.a` (import library)

Smoke-test on Linux if Wine is installed:

```sh
wine build-win64/bin/sysinfo.exe
```

32-bit Windows:

```sh
cmake -B build-win32 -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-w64-i686.cmake
cmake --build build-win32
```

### Linux x86_64 → Linux aarch64

```sh
# Debian/Ubuntu: sudo apt install gcc-aarch64-linux-gnu
# Arch:          sudo pacman -S aarch64-linux-gnu-gcc

cmake -B build-aarch64 -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-linux-aarch64.cmake
cmake --build build-aarch64
```

### macOS

Native build on a Mac is the same as Linux (`cmake -B build && cmake --build build`). Cross-compiling *to* macOS from Linux needs a Darwin toolchain (for example osxcross) and is not covered by the bundled files.

### Custom toolchain

Any CMake toolchain file works. The library has no third-party dependencies; on Windows it only links `advapi32`.

```sh
cmake -B build -DCMAKE_TOOLCHAIN_FILE=/path/to/your-toolchain.cmake
```

## Usage

### Console app

After a default build:

```sh
./build/bin/sysinfo          # text
./build/bin/sysinfo json     # compact JSON (json=1)
./build/bin/sysinfo json2    # pretty JSON (json=2)
./build/bin/sysinfo 2        # same as json2
```

### C program (shared library)

```c
#include "sys_info.h"
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    char *info = sys_info_get(0);
    if (!info)
        return EXIT_FAILURE;
    puts(info);
    sys_info_free(info);

    info = sys_info_get(1); /* compact JSON */
    if (!info)
        return EXIT_FAILURE;
    puts(info);
    sys_info_free(info);

    info = sys_info_get(2); /* pretty JSON */
    if (!info)
        return EXIT_FAILURE;
    puts(info);
    sys_info_free(info);
    return EXIT_SUCCESS;
}
```

Compile against a build tree:

```sh
cc -Iinclude app.c -Lbuild/lib -lsys_info -o app
# Linux: ensure the .so is found
export LD_LIBRARY_PATH="$PWD/build/lib:$LD_LIBRARY_PATH"
./app
```

After `cmake --install` to `/usr/local`:

```sh
cc app.c -lsys_info -o app
# or
cc app.c $(pkg-config --cflags --libs sys_info) -o app
```

CMake consumer:

```cmake
find_package(sys_info REQUIRED)
target_link_libraries(app PRIVATE sys_info::sys_info)
```

Static linking (after `-DBUILD_SHARED_LIBS=OFF`):

```sh
cc -Iinclude -DSYS_INFO_STATIC app.c build/lib/libsys_info.a -o app
```

On Windows with a static MinGW library, also link `advapi32`:

```sh
x86_64-w64-mingw32-gcc -Iinclude -DSYS_INFO_STATIC app.c \
  build-win64/lib/libsys_info.a -ladvapi32 -o app.exe
```

### Other languages (FFI)

The ABI is C: `char *sys_info_get(int json)` and `void sys_info_free(char *)`. Decode the pointer as UTF-8, then call `sys_info_free`.

```python
import ctypes

lib = ctypes.CDLL("libsys_info.so")  # sys_info.dll on Windows
lib.sys_info_get.argtypes = [ctypes.c_int]
lib.sys_info_get.restype = ctypes.c_void_p
lib.sys_info_free.argtypes = [ctypes.c_void_p]

ptr = lib.sys_info_get(1)
text = ctypes.cast(ptr, ctypes.c_char_p).value.decode("utf-8")
lib.sys_info_free(ptr)
print(text)
```

## Layout

```
include/sys_info.h          Public header
src/sys_info.c              Linux, Windows, and macOS implementations
src/sys_info_cli.c          Optional sysinfo program
cmake/toolchain-*.cmake     Cross-compile toolchains
CMakeLists.txt
```

CMake options:

| Option | Default | Meaning |
| --- | --- | --- |
| `BUILD_SHARED_LIBS` | `ON` | Shared vs static library |
| `SYS_INFO_BUILD_CLI` | `ON` | Build `sysinfo` |
| `CMAKE_INSTALL_PREFIX` | platform default | Install root |
