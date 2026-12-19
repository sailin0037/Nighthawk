# Nighthawk for Windows

Requires Visual Studio with the Desktop development with C++ workload, a current Windows SDK, CMake 3.25 or later, and vcpkg. Set `VCPKG_ROOT` to your vcpkg checkout and bootstrap vcpkg before configuring.

From the repository root in PowerShell:

```powershell
cmake -S app -B app/build -A x64 `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  "-DVCPKG_TARGET_TRIPLET=x64-windows-static" `
  "-DVCPKG_HOST_TRIPLET=x64-windows-static"
cmake --build app/build --config Release
```

The dependency versions come from [`vcpkg.json`](vcpkg.json). A release build needs MuPDF and uses its vcpkg package. See the [MuPDF source and license](https://github.com/ArtifexSoftware/mupdf/tree/1.26.10) for that dependency.

The app is built as `app/build/Release/Nighthawk.exe`. With Inno Setup 6 installed, compile [`installer.iss`](installer.iss) to create `app/build/installer/Nighthawk-Setup.exe`. For a portable archive, zip the Release executable at the archive root.

## Linux rendering preview

This experimental target renders one PDF page to PNG using MuPDF and Nighthawk's
shared CPU reading-mode filter. It requires CMake 3.25 or newer, a C++20 compiler,
and a shared MuPDF development library. On Ubuntu 26.04, install
`cmake`, `g++`, `make`, and `libmupdf-dev`.

From the repository root:

```sh
cmake -S app -B build-linux -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux
./build-linux/nighthawk-render document.pdf 1 'Smart Invert' preview.png
```

Page numbers start at 1. Use the reading mode name shown in the Windows mode picker,
such as `Original`, `Smart Invert`, or `Predator`. Choose a new PNG output path.
