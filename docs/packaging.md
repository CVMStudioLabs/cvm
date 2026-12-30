# Offline Studio packages

For desktop users, start with [Install CVM Studio](install.md).

Each desktop CI job builds for its own OS and architecture. Download the
matching Studio workflow artifact and extract the outer archive. These are
development builds without publisher signing or notarization. Distribution
requires a separate review of licensing, signatures and platform trust.

* Linux x86-64 uses the AppImage as its primary release download.
  The tar.gz archive with AppRun is the alternative.
  Make the AppImage executable after download. If FUSE is unavailable, run
  it with `--appimage-extract-and-run`. A graphical desktop, compatible
  system libraries and standard shell tools are required.
* Windows ships a portable ZIP and a per-user installer. Extract the whole
  ZIP and run CVMStudio.exe, or run the file ending in `-setup.exe`.
* macOS ships an app in a DMG and a ZIP. Copy the whole app to Applications.
  The release build targets Apple silicon.

The bundled IDE includes Python, Tcl/Tk, the VM, compiler, debugger, examples,
guest archives and manuals. Keep the folder together. Run the executable
with `--self-test` from a graphical session to create Tk, check manuals and
build and run temporary desktop, thermometer and weather examples. A successful test
exits with status zero. No guest hardware or network is needed at runtime.

The firmware job produces both Cortex-M33 and Hazard3 UF2s for the non-wireless Pico 2.
All desktop jobs download that run’s artifact before packaging. Studio
exports the selected image via **Help → Connect your Pico 2… → Save monitor UF2…**
or `--save-pico2 FILE` (a new file, Arm by default). Add `--pico2-cpu riscv` for Hazard3. Delivery tests compare exported bytes
with the build artifact. Windows setup checks the installed files twice.

## Desktop compatibility

Target Windows 10/11 x64, Apple silicon macOS 12 or later and Linux x86-64
with glibc 2.35 or later and an X11 or XWayland desktop. CI builds Linux
packages inside Ubuntu 22.04 and checks symbol versions throughout the
bundle. Use the same environment when packaging locally. On macOS set
`MACOSX_DEPLOYMENT_TARGET=12.0` before configuring a clean build. Packaging
checks native deployment commands and declares the minimum in Info.plist.
The version gates do not replace testing on the oldest supported OS.

## Building packages

Before packaging, extract the matching **pico2-monitors** CI artifact
into `build/firmware`. The packager expects `bin/cvmmon-pico2-arm.uf2`, `bin/cvmmon-pico2-riscv.uf2` and
`bin/pico2-notices.txt` inside that directory. Alternatively pass
`--firmware DIR` pointing directly to all three files from your own build.
Combine the Pico SDK, TinyUSB and newlib notices as in the firmware job.
Only the UF2s and notices are distributed. Packaging fails for missing,
malformed, wrong-target or mismatched firmware. Ordinary desktop builds
and CMake SDK installs still work without cross-compilers.

From the repository root, use a Python environment with Tk. Install
PyInstaller 6.22.3 in the build environment. For Windows USB support also install pyserial 3.5. Start from a clean CMake install
prefix to avoid shipping old files. Windows needs Inno Setup 6 on PATH.
Linux also needs squashfs-tools and a verified type-2 x86-64 AppImage runtime.
The [CI recipe](../.github/workflows/packages.yml) checks the runtime SHA-256.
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
with `xvfb-run -a`. See [versions and releases](releases.md) for tag publication.

## Qualification

Use a separate testing build on the development machine. From a fresh
checkout run the following commands with Python, Tk and Xvfb installed.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --target test-binaries --parallel
ctest --test-dir build -L studio --output-on-failure
ctest --test-dir build -R studio.stress -V
ctest --test-dir build --output-on-failure
cmake --build build --target docs
```

The stress case loads 65 files including 10,000 comment lines, checks
highlighting at the end, moves a breakpoint with an insertion, restores
a recovery copy and checks the source on disk. It reports Tk initialization
through first update and a single insertion through the next update. The
second number excludes the delayed syntax refresh. Compare repeated runs
on the same host and display. Timings are diagnostic. The tests also cover
modified build outputs, VM limits, definitions, argument quoting, local
manual links and the normal editing and debugging workflows.

Before distribution, test each artifact on a clean target host without
development tools. Extract or install it, disconnect the network, run
the self-test and follow the [Studio quick start](studio.md#desktop-quick-start).
Check console input, stopping a waiting program, reopening a project,
editing a watched variable and replaying a trace. Verify uninstall leaves
projects intact. Record OS, architecture and artifact checksum with the
results. CI smoke tests on build runners cover only part of this checklist.

### Studio identity

`themes/studio.svg` defines the bracket and slash mark. Keep the Tk PNG,
multi-size Windows ICO and Apple ICNS alongside it in sync when changing
the mark. The packaged macOS identifier is `io.github.embedded-vm.cvmstudio`.
The executable remains CVMStudio for compatibility with existing scripts.

### Windows installer

Choose the x64 setup executable. Setup installs for your account under
`%LOCALAPPDATA%/Programs/CVMStudio` and creates a Start menu shortcut.
Desktop shortcut and Explorer **Open with CVM Studio** for C files and
headers are optional. Existing default editors stay in place. On Windows 11
the command may appear under **Show more options**. Finish can start Studio.

Close Studio and run the newer installer over the same folder to update.
Use Settings → Apps to uninstall. Keep projects outside the install folder.
For portable use extract the entire ZIP to a new folder and keep the
_internal and sdk directories next to CVMStudio.exe.

### Linux desktop installation

Open the AppImage or extract the tar.gz and run AppRun. Choose **Help →
Install or update Studio** for a per-user copy in `~/.local/opt/cvmstudio`.
The installer registers the menu entry and offers `~/.local/bin/cvmstudio`.
Use the newly downloaded app to update with the old one closed. Choose
**Help → Remove local installation** to remove the managed copy. The original
download remains portable. Keep projects elsewhere. The installer checks
its file inventory and refuses to replace a modified installation.

### macOS disk image

Open the Apple silicon DMG, drag CVMStudio.app to Applications, eject the
volume and launch the installed copy. The ZIP contains the same app.
Quit Studio before replacing it. Keep projects outside the application.

Building the Finder layout requires `dmgbuild==1.6.7` on the Mac packaging
host. CI verifies the app signature and disk image integrity. Development
builds are ad hoc signed. The optional local `CVM_MAC_IDENTITY` variable
selects a Developer ID identity already available in the keychain. That
path signs the nested tools, hardened app and disk image. It requires
separate qualification before distribution. No keys, credentials, notarization
requests or publication steps are part of this setup.

### Test the final downloads

After packaging run `python tests/studio/delivery.py build/packages`
on the matching desktop, with `xvfb-run -a` on headless Linux. This uses
a temporary profile, runs the bundled compiler, VM and debugger and creates
an example outside the source checkout. Linux exercises the archive,
AppImage extraction fallback and per-user integration. macOS mounts the
DMG read-only and launches a copy after detaching it, then checks the ZIP.
Windows checks the portable ZIP. Disposable Windows CI separately runs
setup twice and removes the application. These automated checks do not
simulate download reputation dialogs, a previous released version or
native file manager clicks.
