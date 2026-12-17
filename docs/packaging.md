# Offline Studio packages

Each desktop CI job builds for its own OS and architecture. Download the
matching Studio workflow artifact and extract the outer archive. These are
development builds without publisher signing or notarization. Distribution
requires a separate review of licensing, signatures and platform trust.

* Linux x86-64 ships a tar.gz directory with AppRun and a single AppImage.
  Make the AppImage executable after download. If FUSE is unavailable, run
  it with `--appimage-extract-and-run`. A graphical desktop, compatible
  system libraries and standard shell tools are required.
* Windows ships a portable ZIP and a per-user installer. Extract the whole
  ZIP and run CVMStudio.exe, or run Studio-setup.exe.
* macOS ships an app in a DMG and a ZIP. Copy the whole app to Applications.
  The CI architecture is the architecture of the macOS runner.

The bundled IDE includes Python, Tcl/Tk, the VM, compiler, debugger, examples,
guest archives and manuals. Keep the folder together. Run the executable
with `--self-test` from a graphical session to create Tk, check manuals and
build and run temporary desktop and weather examples. A successful test
exits with status zero. No guest hardware or network is needed at runtime.

## Building packages

From the repository root, use a Python environment with Tk. Install
PyInstaller 6.22.3 in the build environment. Start from a clean CMake install
prefix to avoid shipping old files. Windows needs Inno Setup 6 on PATH.
Linux also needs squashfs-tools and a verified type-2 x86-64 AppImage runtime.
The [CI recipe](../.github/workflows/cvm.yml) checks the runtime SHA-256.
Review any upstream runtime change before replacing the pinned digest.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --parallel
cmake --install build --prefix build/sdk
# Linux
python scripts/package-studio.py build/sdk --runtime build/runtime
# Windows or macOS
python scripts/package-studio.py build/sdk
```

Outputs go to `build/packages`. The package builder launches the staged
executable before archiving. On headless Linux prefix the packaging command
with `xvfb-run -a`. CI stores artifacts without creating a public release.
