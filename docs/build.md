# Build the whole CVM Studio suite

**Download only [CVMStudioLabs/cvm](https://github.com/CVMStudioLabs/cvm).**
The default branch contains matching sources for Studio, the C compiler,
experimental integer BASIC compiler, linker, VM, debugger, simulator,
guest libraries, starter projects and offline manuals. No submodules,
board, external SDK or separate component checkouts are needed.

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

CTest comes with CMake. Available compilers, Python, Tk and virtual display
tools affect which tests are registered. See the [test guide](../tests/README.md)
and [Studio development guide](studio-development.md) for individual checks.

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
