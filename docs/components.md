# Working across CVM repositories

[Build the whole suite from source](build.md) covers dependencies, downloads,
folder layout and launch commands for Linux, macOS and Windows.

For an ordinary build, clone [cvm](https://github.com/CVMStudioLabs/cvm).
It contains all required source, including matching copies of Studio and
the compilers. It also owns the release workflow, downloads, SDK driver,
linker, debugger, runtime, HAL, simulator models and common file formats.
The other checkouts are optional. Existing clones can update their remote
without changing branches or moving local projects.

```sh
git remote set-url origin https://github.com/CVMStudioLabs/cvm.git
```

Use git@github.com:CVMStudioLabs/cvm.git for SSH.

## Where to make a change

| Repository | Scope |
| --- | --- |
| [cvm-c](https://github.com/CVMStudioLabs/cvm-c) | C preprocessor, scanner, parser, C lowering |
| [cvm-basic](https://github.com/CVMStudioLabs/cvm-basic) | Experimental integer BASIC front end |
| [cvm-studio](https://github.com/CVMStudioLabs/cvm-studio) | Tk desktop client and project handling |
| [cvm-examples](https://github.com/CVMStudioLabs/cvm-examples) | Standalone projects checked against an installed SDK |
| [cvm-boards](https://github.com/CVMStudioLabs/cvm-boards) | Board starter projects and simulator profiles |
| [cvm-devices](https://github.com/CVMStudioLabs/cvm-devices) | Guest drivers and simulated peripheral projects |
| [cvm-sdk](https://github.com/CVMStudioLabs/cvm-sdk) | Pinned component revisions and installed SDK integration tests |
| [cvm-docs](https://github.com/CVMStudioLabs/cvm-docs) | Builds and publishes the [manual site](https://cvmstudiolabs.github.io/cvm-docs/) from the docs in cvm |

## Keep the offline build reproducible

Submit compiler or Studio changes in the corresponding component. Copy
the reviewed files to the same paths under src in cvm and run its tests.
For changes to headers shared with the runtime, coordinate the two updates.
Then update the affected pins in cvm-sdk. Its qualification job checks
the bundled files against those revisions. This is a separate check that
must be run for each new candidate. A merge in one repository never
updates another automatically. Keep the starter projects bundled with
Studio usable offline, even as the external collections grow.

Review the [front end contracts](front-ends.md) before changing IR,
objects, calls or debugging information. Keep language-specific syntax
inside the compiler. Use a versioned capability for an incompatible
change and test old clients against the new SDK. A fork changing bytecode
or project semantics should use distinct format identifiers and package
names, with explicit conversion before accepting existing user projects.
Compatible language experiments can use the current SDK directly.

For new hardware, start with a [simulation package](packages.md). Add
native services and models in cvm when a package needs capabilities the
simulator lacks. Record board tests separately from simulator results.
