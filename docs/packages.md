# Install simulator packages

The [board](https://github.com/CVMStudioLabs/cvm-boards) and
[device](https://github.com/CVMStudioLabs/cvm-devices) collections contain
ordinary editable projects plus package metadata. A board package selects
an existing simulator profile, guest code and optional bus trace. A device
package can bring its own C driver and header. The native model and HAL
services must exist in the trusted SDK. Packages cannot install firmware,
native plugins or launch commands. Simulation has no bearing on physical
board qualification.

After cloning the collections beside the SDK, run the following commands
from the SDK directory with Python 3 available.

```sh
bin/cvmpack install ../cvm-boards/pico2
bin/cvmpack install ../cvm-devices/tmp102
bin/cvmpack list
bin/cvmpack new pico2 build/my-thermometer
bin/cvmlab run build/my-thermometer/project.json
bin/cvmstudio build/my-thermometer/project.json
```

On Windows prefix Python scripts with `python`. Use `--store PATH` before
the action to override the packages directory under the user's cvmstudio
preferences. The new project has no dependency on this directory.
Installation never replaces an existing ID. To retire a version, move
its folder outside the store. A copied project's sources stay unchanged.

## Author a package

Use a flat directory containing package.json, project.json and only the
declared UTF-8 guest source, header and replay files. A minimal description
looks like this.

```json
{"schema":1,"kind":"board","id":"sample","version":"1.0.0","name":"Sample board"}
```

Choose board or device as the kind. Start the ID with a lowercase letter
and use up to 48 lowercase letters, digits or hyphens. Keep names portable.
Use a simulator target from the [simulation guide](simulation.md). Project
build fields may declare sources, headers and SDK libraries. Keep each
file at most 1 MiB and use at most 128 guest files. Symlinks, nested paths,
settings overrides and extra files are rejected. Review third-party source
before building it. Installing or copying a package never executes it.

For a new native target, implement the [HAL](hal.md), add its model and
capabilities to the SDK, and run the hardware verification plan separately.
