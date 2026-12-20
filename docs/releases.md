# CVM versions and GitHub Releases

Use [GitHub Releases](https://github.com/CVMStudioLabs/cvm/releases) for tagged
downloads. The [packaging guide](packaging.md) describes the files and how to
run them. Workflow artifacts are temporary snapshots and may expire.

## Identify an SDK

Run `bin/cvm --version`, `bin/cvmcc --version` or `bin/cvmdbg --version`.
The same option works on the individual compiler stages and the Studio and
lab scripts. Windows uses `python bin/studio_build.py --version` for the
compiler bridge. In the desktop application use **Help → About**.

[include/cvm_version.h](../include/cvm_version.h) defines `CVM_VERSION` for
native and guest builds. The native functions `cvm_version()`,
`cvm_hal_version()` and `cvm_sim_version()` identify the linked libraries.
Guest code can query the two archives independently, as shown in
[library_versions.c](../examples/vm/library_versions.c).

```sh
bin/cvmcc examples/vm/library_versions.c -lguest -lperipherals -o build/versions.cvm
bin/cvm build/versions.cvm
```

Use MAJOR.MINOR.PATCH with optional `-dev.N`, `-alpha.N`, `-beta.N` or
`-rc.N`. Use decimal numbers without leading zeros. During 0.x development
advance the minor number for breaking changes and features, and the patch
number for compatible fixes. From 1.0 onward use major increments for
incompatible API changes, minor for compatible features and patch for fixes.
Image and object formats, debugger protocols and device schemas have their
own compatibility identifiers. An SDK version change leaves these intact.

## Prepare a release

1. Change the single definition in the version header through a pull request.
   Rebuild and reinstall into a fresh prefix. Check the release notes, licenses
   and redistribution notices for CVM and bundled dependencies. Decide on
   signing and notarization before distribution. The current builds have
   no publisher signature or notarization.
2. Review the [CVM workflow](../.github/workflows/cvm.yml) results and
   [test the packages](packaging.md). Pull requests, master pushes and manual
   runs exercise assembly without publishing. The three desktop jobs check
   the installed tools and start each bundled application. The assembly job
   requires all compiler tests and desktop jobs to pass.
3. After merge, select the tested commit on master. The following commands
   **publish a release** when the tag push passes CI. Use a public Git identity
   for the annotated tag. Restrict creation and modification of `v*` tags to
   release maintainers in the repository rulesets.

```sh
git switch master
git pull --ff-only
version=$(sed -n 's/^#define CVM_VERSION "\(.*\)"$/\1/p' include/cvm_version.h)
test -n "$version" && git tag -a "v$version" -m "CVM $version" &&
    git push origin "refs/tags/v$version"
```

4. Check the generated notes, version, commit and downloads on GitHub.
   Advance to the next development version in a follow-up pull request.

Only a tag push matching the version exactly (for example `v0.1.0-rc.1`)
can publish. CI checks that the commit belongs to the history of master.
A suffix produces a GitHub prerelease excluded from Latest. A plain version
uses GitHub's automatic Latest selection. Only the publish job receives
repository write permission. It downloads the checked bundle, rechecks
the hashes and tag commit, and creates the release with generated notes.
A failed run can be retried after investigating the cause. Check for an
existing release or partial draft first. Never move a published tag or
replace published bytes. Use a new version for a correction.

## Verify the files

Each release contains six Studio packages for Linux x86-64, Windows x86-64
and macOS Apple silicon, plus `manifest.json` and `SHA256SUMS`. The
manifest's `recommended` field identifies the primary download for each
platform. Release notes link directly to the Linux x86-64 AppImage.
The tar.gz archive remains available for Linux users who prefer it. Compare
the manifest commit with the tagged commit. Download one package and compare
its SHA-256 with the corresponding entry using `sha256sum FILE`,
`shasum -a 256 FILE` or PowerShell `Get-FileHash FILE -Algorithm SHA256`.
Checksums detect corruption. They do not authenticate a publisher.

To rehearse locally, extract the six files from the same CI run into an
otherwise empty directory. Use a fresh output path and the checkout that
produced those packages. The script runs offline.

```sh
python3 scripts/release.py build/packages build/release --commit "$(git rev-parse HEAD)"
(cd build/release && sha256sum -c SHA256SUMS)
```

## Preflight before publishing

- Check the package inventory in **Help → Component notices**. Review
  outstanding licenses and redistribution notices for each delivered
  binary and the platform installers. This inventory is a starting point.
- Compare **Help → About** with the version, system, architecture and
  commit under test. The manifest records byte sizes as well as SHA-256
  digests. Verify checksums again after downloading the release.
- Check signing, notarization, installation from a browser download and
  upgrading from the previous version on clean systems. Test the documented
  minimum versions before advertising compatibility.
- Keep the release tag and publication under maintainer control. A normal
  branch build rehearses assembly only.

## Optional update check

**Help → Check for updates** asks permission each time before querying
the public GitHub latest stable release endpoint. It sends no project
data. GitHub sees the usual network request. No requests run on startup.
The check ignores prereleases and never downloads or installs software.

## Organization migration

Use `git remote set-url origin https://github.com/CVMStudioLabs/cvm.git`
for an existing HTTPS checkout, or `git remote set-url origin git@github.com:CVMStudioLabs/cvm.git`
for SSH. The repository history and v0.1.0 packages moved together.
The v0.1.0 in-app checker may report an unavailable service because it
does not follow API redirects. Use the releases link above in that case.
Keep existing Linux desktop and macOS bundle identifiers stable across upgrades.
