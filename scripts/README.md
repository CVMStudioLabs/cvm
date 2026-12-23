# scripts

Helper scripts for this checkout. The root `README.md` is the build, test, and install guide. Use these scripts. Do not run `cmake` yourself for configure, build, test, or install.

- `setup [--install-pico2] [--clean] [debug|release|profile]` configures `build/` and starts a project shell. `build` in that shell builds the product only, never a test program. Both `build test` and `build check` build the test programs and run the suite. Use `ctest` to rerun without building. `--clean` runs `clean` first. `debug`, `release`, and `profile` select the CMake build type.
- `setup --install-pico2 release` shows the [Pico firmware tool installation plan](../docs/pico2.md#automatic-installation) on x86-64 Linux and asks for confirmation before any cleanup. It installs the SDK, TinyUSB and Arm GNU under `~/.local/opt/cvm-pico2/` and continues into the usual project shell. Run `build pico2` there to generate the UF2.
- `install [prefix]` builds the programs and installs them. With no argument the prefix is the one selected at configuration. A fresh configuration uses `$HOME/opt/cvm`. A prefix argument, or `--prefix` and a prefix, installs to that absolute path for this run. A relative prefix is rejected. `clean` does not remove installed programs.
- `clean` removes `bin/`, `build/`, `lib/`, `doc/out/`, and `share/`.
- `showdocs` builds the `docs` target and opens `doc/out/html/index.html` on desktops with xdg-open. Run it inside the project shell. Doxygen is optional.

- `preflight [commit]` and `merge-verified PR SHA` implement the [contribution workflow](../docs/ci.md).
