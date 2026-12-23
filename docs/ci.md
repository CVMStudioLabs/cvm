# Submitting and verifying changes

## Local checks

Use a Linux checkout with the [full test dependencies](build.md#debian-or-ubuntu),
including GCC, Clang, CMake, Python with Tk, Xvfb and xauth. From the
repository root check for an existing hook manager with
`git config --get core.hooksPath` and an executable .git/hooks/pre-push.
If neither exists, run `git config --local core.hooksPath .githooks` once.
For managed hooks, integrate the pre-push script in the existing manager.
Review changes to tracked hooks before running them.

Commit first. Push your topic branch and wait for the complete host suite
to pass before opening a PR. The pre-push hook exports each proposed branch
or version tag commit into its own temporary directory, configures Release
with strict test dependencies, builds test binaries and runs CTest. It
ignores uncommitted files and never cleans the working tree. Ref deletions
need no build. Set CVM_JOBS to adjust parallelism. To reproduce a failure
use `scripts/preflight HEAD`. A new clone needs its own hook setup. Remote
checks enforce the merge policy independently of local hook configuration.

## Pull requests

Open a draft with a description covering motivation, design, compatibility,
risks and test results. Mark ready after review. Updating the branch cancels
superseded runs of the same PR. A new PR, manual run or release tag has its
own concurrency group. A merge to master does not start a duplicate matrix.

Every PR runs GCC, Clang, sanitizers, 32-bit Linux, coverage, the ARM compile
check and a Pico 2 firmware build. The plan reads the full base-to-head diff,
including deleted paths. Only the explicit low-risk paths in
[scripts/ci_policy.py](../scripts/ci_policy.py) can skip desktop packaging.
Mixed changes, unknown paths, release metadata and workflow edits select the
full matrix. The separate [package workflow](../.github/workflows/packages.yml)
exercises the installed tools, clean profiles and delivery formats on Linux,
Windows and macOS. Manual dispatch always includes packaging and assembly.

The required **CVM merge gate** checks all results, including whether skips
were expected. Repository protection requires an up-to-date PR and this
GitHub Actions check on master, including for administrators. A pending
macOS runner delays selected PRs. Inspect the job annotations before retrying
an infrastructure failure. Fix source failures on the same branch.

For an approved revision, run `scripts/merge-verified 123 "$(git rev-parse HEAD)"`
from its checkout with GitHub CLI authenticated, replacing 123 with the PR
number. It waits for the Actions gate, stops on failure or a changed head and
requests a merge commit pinned to that SHA. GitHub enforces protection at
merge time. A stale branch must be updated and checked again. Never
automatically approve arbitrary external contributions.

## Diagnosing a blocked merge

Open the PR Checks tab. Start with plan and the failed job rather than
the final aggregate message. The job summary distinguishes a test
assertion, a compiler warning promoted to an error and a runner that
never started. Use the job log to copy the failing CTest name.

After building locally, rerun a single case from the repository root.
Replace the expression with the failing test name and escape literal
dots. Remove the expression to run all cases again.

```sh
ctest --test-dir build --output-on-failure -R '^ci[.]gate$'
```

A local passing rerun is useful for diagnosis. The pre-push check still
tests the whole committed tree. Fixes sitting in the editor cannot make a
failing commit pass. If missing dependencies stop the check, install them
and retry the push.

If GitHub reports that no hosted runner acquired a job, leave a queued
run alone. Once it finishes, retry failed jobs on the same SHA after
capacity returns. Recheck that the head has not changed. Never retry a
publisher blindly. Inspect the release page first. Use the manual **CVM**
workflow on a branch for an independent full packaging rehearsal.

## Releases

Use [the release procedure](releases.md). Every version tag rebuilds the
entire matrix, assembles all six packages and verifies checksums before the
write-enabled publisher can run. Manual and PR builds cannot publish.
