# Install CVM Studio

[Build the whole suite from source](build.md) covers dependencies, downloads,
folder layout and launch commands for Linux, macOS and Windows.

Studio runs C programs on a desktop VM and simulates a Pico 2 with sensors
and a display. The download includes the compiler, debugger, examples,
manuals, Python and Tk. You can work offline without a board or an account.

## Choose a download

Start at [GitHub Releases](https://github.com/CVMStudioLabs/cvm/releases).
Open a version and expand **Assets**. Pick one Studio file from the table.
The automatically generated source archives are for building Studio yourself.

| Your computer | Recommended file ending | Alternative |
| --- | --- | --- |
| Windows 10 or 11, x64 | windows-x86_64-setup.exe | windows-x86_64.zip |
| Linux x86-64, glibc 2.35+, graphical X11 or XWayland session | linux-x86_64.AppImage | linux-x86_64.tar.gz |
| macOS 12+, Apple silicon | macos-arm64.dmg | macos-arm64.zip |

These are build targets. There is no Intel Mac or ARM Linux package.
On a Mac check **About This Mac → Chip**. On Windows see **Settings →
System → About → System type**. For release checksums see
[verify downloads](releases.md).

### Physical Pico 2

Studio 0.1.1 and later include the non-wireless Pico 2 resident monitor
in every download above. In **Help → Connect your Pico 2…** choose
**Save monitor UF2…**. Follow the [one-time BOOTSEL installation](pico2.md#install-the-monitor-once)
before starting [Blink](studio.md#blink-on-a-physical-pico-2). Installing
Studio never flashes a board. Desktop and simulator users can skip this step.

### Development builds

For changes since the latest release, development packages are available from
[successful master builds](https://github.com/CVMStudioLabs/cvm/actions/workflows/cvm.yml?query=branch%3Amaster+is%3Asuccess).
Sign in to GitHub, open a successful **CVM** run on **master** and scroll to
**Artifacts**. Choose **Studio-windows-latest**, **Studio-ubuntu-24.04**
or **Studio-macos-26**. These names identify the build machines.
Extract the outer ZIP first. It contains both choices for your platform.
These temporary downloads expire. If an artifact has expired, choose a newer run.

Release and development packages lack publisher signing and Apple notarization. If your
system blocks a package, check the origin and follow your organization's
policy. Do not disable system protection. Wait for a trusted release if needed.

## Windows

1. Open the setup executable. Choose a location under your account.
2. Optionally select the desktop shortcut and Explorer commands for C
   files and headers. Existing editor defaults are preserved.
3. Select **Launch CVM Studio** on Finish or use the Start menu.

For the portable ZIP, choose **Extract All** first. Open the extracted
CVMStudio folder and run **CVMStudio.exe**. Keep the sdk and _internal
folders beside it.

## Linux

1. Download the **AppImage**. For a development build, extract it from
   the GitHub artifact ZIP first.
2. In the file's Properties, allow execution as a program. Double-click
   the AppImage to start Studio. No installation is required.
3. Optionally select **Help → Install or update Studio** to add a copy
   to the applications menu. You can also create a terminal command in
   `~/.local/bin/cvmstudio`.

To launch from a terminal, open the folder containing the downloaded
AppImage. If you have several versions, use the exact filename.

```sh
chmod +x CVMStudio-*.AppImage
./CVMStudio-*.AppImage
```

### Linux launch recovery

If double-clicking does nothing or you see a FUSE mount error, first
check the downloaded checksum and allow execution as above. Open a
terminal in the download directory. Run without mounting for one session.

```sh
./CVMStudio-*.AppImage --appimage-extract-and-run
```

For a permanent launcher without FUSE, use **Help → Install or update Studio**
in that session, or run this command once with the downloaded filename.

```sh
./CVMStudio-*.AppImage --appimage-extract-and-run --install-user
```

This copies the unpacked bundle to ~/.local/opt/cvmstudio and writes
io.github.embedded-vm.cvmstudio.desktop under $XDG_DATA_HOME/applications
(default ~/.local/share/applications). It needs no sudo, package downloads
or changes to system settings. The command omits the optional terminal
shortcut. Open CVM Studio from the applications menu to test the installed
copy. To update, run the same command with a new download. To uninstall,
choose Help → Remove local installation in the installed copy. Your
projects and preferences remain. If Studio detects modified installation
files, move the folder aside and review those changes before retrying.

The **tar.gz** archive is an alternative. Extract it, open the CVMStudio
folder and run `./AppRun`.

## macOS

1. Open the DMG. Drag CVM Studio onto the Applications shortcut.
2. Eject the disk image. Launch CVM Studio from Applications.
3. For the ZIP alternative, expand it and move the entire app to Applications.

## Your first two runs

![Welcome with New file, Projects, Browse examples and Recent work marked.](images/studio-welcome.png)

1. Select **New file** (1), then **Run**. The default greeting appears in
   Console. Use the toolbar if your keyboard assigns F5 to another function.
2. Close the untitled file to return to Welcome. Select **Open thermometer**,
   then **Run**. Studio copies the example into your project folder. The
   third reading deliberately disconnects the sensor. The last reading on
   the OLED is 27 C. Choose **Help → Pico 2 tutorial** to debug it.

![The thermometer run finishes at 27 C after the simulated sensor reconnects.](images/studio-thermometer.png)

**Set up Studio** is optional. Under Projects you can change the default
project folder from CVM in your home directory. Keep your projects outside
the installed application. See the [Studio manual](studio.md#first-launch).

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| No window or missing Python library | Extract the entire download again to a fresh directory. Check the OS and processor above. |
| Linux reports GLIBC or FUSE errors | Check the glibc minimum. For mount failures try the archive or extraction fallback. |
| Window opens but Run fails | Use Help → Check installation and inspect the Build tab. Confirm the project folder and temporary directory are writable. |
| Empty console | Check the exit code. Choose Hello World under Preferences → Editor → New C files. |
| Example contains old edits | Studio reopens working copies. Copy the example into a fresh project via Project → New project. |
| Still stuck | Use Help → Copy diagnostic report. Review the text for private information before sharing it. |

Report reproducible issues at https://github.com/CVMStudioLabs/cvm/issues.
Include the package filename and whether the problem occurs on a new profile.

## Update or remove

Close Studio before updating. Back up projects. Run Windows setup again,
replace the Mac app, or launch a new Linux bundle and choose **Help →
Install or update Studio**. For a portable AppImage, run the new file. For a
portable archive, extract into a new folder.

To uninstall, use Windows Settings → Apps, move the Mac app to Trash or
choose **Help → Remove local installation** in Linux Studio. For a portable
copy, delete the AppImage or remove its extracted folder after checking for personal files. Preferences
and projects are separate. See [configuration locations](studio.md#configuration-locations).

## Identify your build

**Help → About** shows the version and packaged build identifier.
**Help → Component notices** lists included runtimes and available notices.
**Help → Check for updates** asks before contacting GitHub for a stable
release. Installation is always manual. You can use Studio entirely offline.
