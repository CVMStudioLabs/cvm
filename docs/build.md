# Build the whole CVM Studio suite

**Download only [CVMStudioLabs/cvm](https://github.com/CVMStudioLabs/cvm).**
The default branch contains matching sources for Studio, the C compiler,
structured BASIC compiler, linker, VM, debugger, simulator,
guest libraries, starter projects and offline manuals. The desktop build needs no submodules,
board, external SDK or separate component checkouts. For the separate
firmware build see [Pico 2 dependencies](pico2.md#cross-build).

For a self-contained application with Python and Tk included, follow
[Install Studio](install.md). The source build below uses your own Python
and Tk. It works offline once you have the source and build tools.

## 1. Install dependencies

Use CMake 3.20 or newer for all commands below, including CTest. The
build itself supports 3.16+. Use Python 3 with Tk 8.6 and a graphical
desktop for Studio. Python 3.12 is a good choice. No pip packages are
needed to build the suite or run Studio. Git is optional for a ZIP download.

### Debian or Ubuntu

In a terminal install the compiler, Make, CMake and Python with Tk.

```sh
sudo apt update
sudo apt install git build-essential cmake python3 python3-tk
python3 -m tkinter
```

Close the Tk test window before continuing. For the Linux graphical tests
and comparisons against both GCC and Clang, also install the following
before configuring tests.

```sh
sudo apt install xvfb xauth fonts-dejavu-core clang
```

### macOS

Install Apple Command Line Tools with `xcode-select --install` for Clang,
Make and Git. Install [CMake](https://cmake.org/download/) with its
command-line tools and a [Python 3 distribution](https://www.python.org/downloads/macos/)
with Tk. Open Terminal and check `clang --version`, `make --version`,
`cmake --version` and `python3 -m tkinter`. Close the Tk test window.

### Windows x64

Install [Git for Windows](https://git-scm.com/download/win),
[CMake](https://cmake.org/download/), [Ninja](https://ninja-build.org/),
a 64-bit [MinGW-w64 GCC toolchain](https://www.mingw-w64.org/downloads/)
and [Python 3](https://www.python.org/downloads/windows/) with Tcl/Tk.
Add the executable directories to PATH, including the compiler's bin
directory. Open a new PowerShell window and check the following.

```powershell
git --version
cmake --version
ninja --version
gcc --version
python -m tkinter
```

Close the Tk window. Keep this compiler on PATH while using the build.
Studio uses the native Python build adapter on Windows. The cvmcc and
cvmar shell scripts and the full shell-based tests require a POSIX host.

## 2. Get the source

Start in any writable parent directory, for example your home directory.
Run these commands in Terminal or PowerShell.

```sh
git clone https://github.com/CVMStudioLabs/cvm.git
cd cvm
```

Alternatively, [download the development ZIP](https://github.com/CVMStudioLabs/cvm/archive/refs/heads/master.zip),
extract the entire archive, and open a terminal in the extracted
`cvm-master` directory. For an existing clone, open its root directly.
You should see CMakeLists.txt, src, include and examples together.
Run all remaining commands there. Keep personal projects outside this tree.

## 3. Build and launch

### Linux and macOS

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --parallel 4
cmake --install build --prefix "$PWD/build/Studio SDK"
python3 "build/Studio SDK/bin/cvmlab" run examples/basic/project.json
python3 "build/Studio SDK/bin/cvmstudio" --self-test
python3 "build/Studio SDK/bin/cvmstudio"
```

### Windows PowerShell

```powershell
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --parallel 4
cmake --install build --prefix "$PWD/build/Studio SDK"
python "build/Studio SDK/bin/cvmlab" run examples/basic/project.json
python "build/Studio SDK/bin/cvmstudio" --self-test
python "build/Studio SDK/bin/cvmstudio"
```

The example calls C from BASIC and back again. Expect **42**. The self-test
opens Tk briefly and exits with status zero on success. On headless Linux
prefix that command with `xvfb-run -a` and skip the interactive launch.
For the first session try the [Studio walkthrough](studio.md).

## 4. Find the output

```text
cvm/
  bin/                 tools built in the checkout
  lib/                 native and guest libraries
  build/               CMake cache and intermediate files
    Studio SDK/        complete local installation
      bin/             Studio, compiler stages, VM, debugger and utilities
      include/         native development headers
      lib/             libraries
      share/           guest headers, examples, themes and manuals
```

No administrator rights are needed for this local installation.
To keep it across source cleanups, change the install prefix to a new
directory outside the checkout and use that path to launch Studio.
Keep the entire installation together. Running `make clean` in the source
root removes bin, lib and build, including any SDK installed under build.

After editing source, repeat the build and install commands. If CMake
reports a different generator in an existing build directory, reuse the
original generator or choose a fresh build directory and update the
commands consistently. All builds in a checkout share bin and lib.

## 5. Run additional checks

On Linux, enable tests and build the test executables explicitly.

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --target test-binaries --parallel 4
ctest --test-dir build --parallel 4 --output-on-failure
```

CTest comes with CMake. See the [test guide](../tests/README.md) and
[Studio development guide](studio-development.md) for individual checks.

### Read the configuration summary

Run `cmake -S . -B build` again after installing or removing tools. From
inside `build/`, the equivalent command is `cmake ..`. The summary shows
the compiler, build configuration, Python and Tk versions, optional tools,
firmware prerequisites and test coverage. Check the **Tests skipped** line
even if CTest reports 100% success. CTest only runs registered tests.

| Missing dependency | What happens |
| --- | --- |
| C compiler, supported generator or a required POSIX shell | Configuration stops. Install the native build tools and ensure sh is on PATH for Unix builds and shell tests. |
| Python 3.8+ | Windows needs Python to build guest libraries. On Unix, CMake warns about unavailable Python tools and lists omitted test groups. Select an interpreter with `-DPython3_EXECUTABLE=/path/to/python3`. |
| Tk 8.6+ for the selected Python | Studio cannot launch. Install the matching Tkinter package. The probe imports Tkinter without opening a window. |
| Tkinter, xvfb-run, Xvfb or xauth on Linux | Four graphical tests are omitted together, including the monitor walkthrough. On Debian and Ubuntu install `python3-tk xvfb xauth`. |
| GCC or Clang | The corresponding differential tests are omitted. The other compiler's comparisons can still run. |
| Doxygen | HTML documentation is unavailable. Markdown manuals remain available. |
| Arm tools, Pico SDK or TinyUSB | Use `build` for the desktop suite. See [Clean setup](pico2.md#clean-setup) for the optional `build pico2` command and persistent tool locations. |

The enabled count comes from the CMake test registry. Skipped counts cover
tests excluded for missing dependencies in this configuration. Each case
counts once, even with several missing tools. Platform-specific cases and
features deliberately disabled with options such as `CVM_FLOAT=OFF` fall
outside that count. With `BUILD_TESTING=OFF` the summary says testing is
disabled and CMake skips test-only dependency checks.

For a complete host suite, use the same strict policy as the Linux GCC CI job.

```sh
cmake -S . -B build -DBUILD_TESTING=ON -DCVM_STRICT_DEPS=ON
cmake --build build --target check --parallel 4
```

Strict mode fails configuration if a missing dependency would omit any
selected test. Optional firmware and documentation tools remain optional
for host tests. The setting persists in the build directory. Restore the
default warning behavior with `cmake -S . -B build -DCVM_STRICT_DEPS=OFF`.
Use `ctest --test-dir build -N` to inspect the registered test list.

## Optional tools and repositories

- **HTML manuals** require Doxygen and a POSIX shell. On Debian or Ubuntu
  install `doxygen`, then run `sh scripts/build-docs` and open
  `doc/out/html/index.html`. The Markdown manuals are already included.
- **Installers** require PyInstaller and platform tools. Windows also needs pyserial 3.5. Linux needs
  squashfs-tools and the verified AppImage runtime, Windows needs Inno
  Setup 6, and macOS uses the system disk image and archive tools. Follow
  the [packaging guide](packaging.md) for versions and platform checks.
- **Additional projects** can live alongside cvm. Clone only the collections
  you want. From the cvm root, for example, run
  `git clone https://github.com/CVMStudioLabs/cvm-boards.git ../cvm-boards`
  and follow the [package guide](packages.md).
- **Cross-repository testing** uses [cvm-sdk](https://github.com/CVMStudioLabs/cvm-sdk).
  Its Linux qualification script fetches seven pinned revisions automatically.
  Use it to verify component compatibility. For edits in this checkout,
  use the build above. See [component ownership](components.md).

## Before submitting a change

Follow the [local preflight and protected PR guide](ci.md). The local hook
tests the exact commit, including when the editor has unsaved changes.
