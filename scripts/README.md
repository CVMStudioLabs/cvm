# scripts

Helper scripts for this checkout. The root `README.md` is the build, test, and install guide. Use these scripts. Do not run `cmake` yourself for configure, build, test, or install.

- `setup [--clean] [debug|release|profile]` configures `build/` and starts a project shell. `build` in that shell builds the product only, never a test program. `build check` builds the test programs and runs the suite; `build test` reruns it without rebuilding. `--clean` runs `clean` first. `debug`, `release`, and `profile` select the CMake build type.
- `install [prefix]` builds the programs and installs them. With no argument the prefix is the one selected at configuration. A fresh configuration uses `$HOME/opt/cwoagc`. A prefix argument, or `--prefix` and a prefix, installs to that absolute path for this run. A relative prefix is rejected. `clean` does not remove installed programs.
- `clean` removes `bin/`, `build/`, `lib/`, `doc/out/`, and `share/`.
- `showdocs` builds the `docs` target and opens `doc/out/html/index.html` in Firefox. Run it inside the shell `setup` starts. This checkout defines no `docs` target yet, so the script prints that and exits 1 until one is added.
