# Chronix Repository Migration: GitHub and Git Commands

This is the operator guide for extracting `Test-Proj/nxtCore` into a separate
GitHub repository and switching NxtCore-SRT to a pinned submodule. Commands are
for PowerShell on Windows. Review each checkpoint before continuing. These are
instructions; they have not been run.

The RTOS product and new repository are named **Chronix**. `NxtCore-SRT` remains
the name of the existing integration repository. The current checkout path,
implementation target, and `NXT_*` configuration identifiers keep their
existing spellings during this migration unless a separate compatibility
change explicitly renames them.

Related plans:

- [Kernel repository extraction plan](kernel-repository-extraction-plan.md)
- [CMake extraction plan](cmake-repository-extraction.md)

## Names used below

The examples use:

- New kernel repository: `Pankaja-Suganda/Chronix`
- Existing integration repository: `Pankaja-Suganda/NxtCore-SRT`
- Kernel path in the integration repository: `Test-Proj/nxtCore`
- Example migration branch: `migration/nxtcore-repository`

If the new repository name, owner, or visibility changes, substitute those
values consistently. Create it private until the project license and public
distribution terms are settled. Create it empty: do not initialize it with a
README, license, or `.gitignore`, because the extracted history supplies the
initial tree.

## 0. Preflight and protect the current work

Run these commands from the current NxtCore-SRT clone:

```powershell
Set-Location D:\Engineering\Projects\NxtCore-SRT
git status --short
git status --ignored --short Test-Proj/nxtCore
git branch --show-current
git log -1 --oneline --decorate
git submodule status
gh auth status
git subtree -h
```

Stop if there are source changes you have not reviewed. Commit only the
intended changes, or leave them on their existing branch and make the migration
from a clean clone. Do not use `git add -A` to sweep up build output, traces,
captures, or unrelated work. `git subtree split` includes committed history;
uncommitted files are not included.

Check that the kernel tree contains only the intended tracked project files:

```powershell
git ls-files Test-Proj/nxtCore
git check-ignore -v Test-Proj/nxtCore/build Test-Proj/nxtCore/kconfig/.config
```

Build directories and generated `.config` files should remain ignored and must
not be copied into the new source repository.

## 1. Create the empty GitHub repository

After choosing visibility and confirming the license plan, create the empty
remote with GitHub CLI. This example creates a private repository:

```powershell
gh repo create Pankaja-Suganda/Chronix --private --description "Chronix real-time kernel"
```

Use `--public` only after the license and third-party notices are approved.
If GitHub reports that the name already exists, inspect that repository before
using it. Do not force-push over an existing project.

Set a PowerShell variable for the remote URL:

```powershell
$chronixRepoUrl = "https://github.com/Pankaja-Suganda/Chronix.git"
```

## 2. Split the kernel history

From the NxtCore-SRT repository root, create a branch whose root tree is the
current `Test-Proj/nxtCore` directory:

```powershell
git subtree split --prefix=Test-Proj/nxtCore --branch=extract/chronix
```

Inspect the split branch. Paths should begin with `api/`, `kernel/`, `port/`,
`modules/`, and the other contents of the former kernel directory, without the
`Test-Proj/nxtCore/` prefix:

```powershell
git ls-tree --name-only extract/chronix
git log --oneline --decorate -10 extract/chronix
```

Push only this extracted history to the empty Chronix repository's `main`:

```powershell
git push $chronixRepoUrl extract/chronix:main
```

This does not push or change the NxtCore-SRT branch. Do not push parent-repo
tags as Chronix release tags; create Chronix version tags after the extracted
project has its own release review.

Clone the new repository to a separate sibling directory for kernel work:

```powershell
Set-Location D:\Engineering\Projects
git clone $chronixRepoUrl Chronix
Set-Location D:\Engineering\Projects\Chronix
git status --short
git log --oneline --decorate -10
```

Verify authorship and history. The split history may rewrite commit IDs because
the tree root changes; confirm the source commits and file history are present.

## 3. Prepare the extracted repository

Work on a migration branch in the new clone:

```powershell
git switch -c migration/standalone-cmake
```

Before integrating it back into NxtCore-SRT, complete the CMake and repository
work described in `cmake-repository-extraction.md`:

1. Add the standalone project entry, keep `nxtCore` as the implementation
   target and `NxtCore::Core` as a compatibility alias, and add `Chronix::Core`
   as the canonical public alias.
2. Make port selection, CMSIS/device include paths, memory layout and Kconfig
   input explicit. Remove dependence on an ambient `STM32CUBE_F4_DIR` variable.
3. Keep source and generated output paths correct both standalone and when
   included by a parent project.
4. Establish the Chronix-owned files versus board test files. The board test
   sources and tools currently inside the kernel path are listed in Step 4.
5. Add a top-level README, supported-target/build instructions, license and
   notices, contribution/reporting guidance, and standalone CI.
6. Build and test this clone independently before pushing the integration
   change. Do not claim generic Cortex-M4 support while STM32F401 headers and
   register accesses remain in core code.

Commit and push the completed kernel work:

```powershell
git add -u
git add CMakeLists.txt README.md LICENSE
git diff --cached --check
git diff --cached --stat
git commit -m "Prepare Chronix for standalone builds"
git push -u origin migration/standalone-cmake
```

Only use the `git add` paths that exist and have been reviewed. Add third-party
notice files and any other intended files explicitly. Do not add generated
build folders.

Open a GitHub pull request for this branch and merge it after standalone build,
host test, and documentation checks pass. Example:

```powershell
gh pr create --repo Pankaja-Suganda/Chronix `
  --base main `
  --head migration/standalone-cmake `
  --title "Prepare Chronix for standalone builds" `
  --body "Preserves the extracted kernel history and makes the build boundary explicit."
```

## 4. Move board-only tests and tools out of the kernel path

Do this in a migration branch of NxtCore-SRT **before** replacing
`Test-Proj/nxtCore` with a submodule. These currently live inside that path but
depend on the STM32 board, linker script, Saleae, and NxtCore-SRT build layout:

- `Test-Proj/nxtCore/tests/firmware/`
- `Test-Proj/nxtCore/tests/specifications/`
- `Test-Proj/nxtCore/tools/test/`

Choose and document their new homes, for example:

- `Test-Proj/tests/firmware/`
- `Test-Proj/tests/specifications/`
- `Test-Proj/tools/test/`

Create destination parents and move only the named tracked directories:

```powershell
Set-Location D:\Engineering\Projects\NxtCore-SRT
git switch -c migration/nxtcore-submodule
New-Item -ItemType Directory -Force Test-Proj/tests/firmware | Out-Null
New-Item -ItemType Directory -Force Test-Proj/tests/specifications | Out-Null
New-Item -ItemType Directory -Force Test-Proj/tools/test | Out-Null
git mv Test-Proj/nxtCore/tests/firmware Test-Proj/tests/firmware/nxtcore
git mv Test-Proj/nxtCore/tests/specifications Test-Proj/tests/specifications/nxtcore
git mv Test-Proj/nxtCore/tools/test Test-Proj/tools/test/nxtcore
```

Then update every path reference before committing:

```powershell
rg -n "nxtCore/tests/firmware|nxtCore/tests/specifications|nxtCore/tools/test|CMAKE_SOURCE_DIR.*nxtCore" `
  Test-Proj .github
```

At minimum, update the root `Test-Proj/CMakeLists.txt`, firmware CMake file,
presets, VS Code tasks, test runner paths, NxTrace workflow paths, and artifact
upload/download paths. Replace source-root assumptions with stable project
variables. Firmware tests should link `Chronix::Core`, while keeping board
startup sources, linker script, MCU flags, STM32Cube and Saleae tools in
NxtCore-SRT.

Review and commit these moves and path updates while the kernel is still a
normal directory. This makes the test harness independently visible when the
kernel path is later replaced by a submodule.

## 5. Replace the tracked kernel directory with a pinned submodule

First confirm the integration branch is clean and the Chronix repo contains
the commit you intend to pin:

```powershell
git status --short
git -C D:\Engineering\Projects\Chronix status --short
git -C D:\Engineering\Projects\Chronix rev-parse HEAD
```

In the clean NxtCore-SRT migration branch, remove the tracked kernel tree and
add the new repository at the same path:

```powershell
git rm -r Test-Proj/nxtCore
git submodule add $chronixRepoUrl Test-Proj/nxtCore
```

If `git submodule add` reports that the path is not empty, stop and inspect the
path. Do not recursively delete it. This usually means ignored build output or
untracked files remain; preserve them separately and use a clean checkout for
the migration.

Checkout the reviewed immutable Chronix commit or release tag and stage the
submodule gitlink plus `.gitmodules`:

```powershell
git -C Test-Proj/nxtCore fetch --tags
git -C Test-Proj/nxtCore checkout <reviewed-chronix-tag-or-commit>
git add .gitmodules Test-Proj/nxtCore
git diff --cached --submodule=log
git status --short
```

The parent repository stores a gitlink commit, not the kernel source files.
Commit and push the integration branch:

```powershell
git commit -m "Use Chronix as a pinned submodule"
git push -u origin migration/nxtcore-submodule
```

Open a pull request in NxtCore-SRT. Review the submodule SHA shown by GitHub;
it must be the same commit that passed standalone checks.

## 6. Update CMake and CI for both repositories

### Chronix

- Standalone CMake configures without `Test-Proj`, the old parent variables, or
  the board's linker script.
- Keep the library target and alias stable.
- Kconfig and documentation targets write only into the build tree.
- Add host regression and standalone build jobs to Chronix CI.
- Add the STM32F401 cross-build job only with an explicit port contract and
  available toolchain/CMSIS inputs.

### NxtCore-SRT

- Keep `Test-Proj` executable, board startup, STM32Cube, linker settings,
  firmware test ELFs, Saleae pipeline and specs in the integration repo.
- Configure Chronix with the selected STM32F401 port and defconfig.
- Link new board targets to `Chronix::Core`; retain `NxtCore::Core` only for
  transition compatibility.
- Initialize the Chronix submodule in all workflows. Record the gitlink SHA in
  build/test artifacts.
- Keep test selection variables such as `NXT_SCHEDULER_TEST`,
  `NXT_MUTEX_TEST`, `NXT_COMPONENT_TEST`, and `NXT_BENCH_CASE` in the board test
  project, not in the kernel's public CMake API.

## 7. Verify clean checkouts

Run from fresh directories, not from existing build trees. Substitute the
actual preset names once the standalone presets are committed.

Chronix standalone:

```powershell
Set-Location D:\Engineering\Projects
git clone $chronixRepoUrl Chronix-verify
Set-Location Chronix-verify
git checkout <reviewed-chronix-tag-or-commit>
cmake --preset <standalone-host-preset>
cmake --build --preset <standalone-host-preset>
ctest --preset <standalone-host-preset> --output-on-failure --no-tests=error
```

NxtCore-SRT integration:

```powershell
Set-Location D:\Engineering\Projects
gh repo clone Pankaja-Suganda/NxtCore-SRT NxtCore-SRT-verify
Set-Location NxtCore-SRT-verify
git submodule update --init --recursive
Set-Location Test-Proj
cmake --preset ReleaseSoak
cmake --build --preset ReleaseSoak
```

Then configure/build the documented complete firmware test selection and run
host, hardware, benchmark, and soak workflows according to the release plan.
Use the Saleae analyzer with all required IRQ channels connected. Archive
results with both repository commits, tool versions, resolved `.config`, build
flags, firmware SHA-256 values, specifications, raw captures and analyses.

## 8. Version and publish

After the standalone Chronix review passes, create a version tag in the Chronix
repository. For example, after the version has been agreed:

```powershell
Set-Location D:\Engineering\Projects\Chronix
git switch main
git pull --ff-only
git tag -a v0.1.0-rc.1 -m "Chronix 0.1.0 pre-release 1"
git push origin v0.1.0-rc.1
gh release create v0.1.0-rc.1 --repo Pankaja-Suganda/Chronix `
  --title "Chronix 0.1.0-rc.1" `
  --notes-file .\docs\release-notes.md
```

Use the actual version and notes path. Do not publish until license/notice
terms and the release gates are complete. Update NxtCore-SRT to the tag's
commit, run the final hardware regression and 24-hour soak, then publish the
NxtCore-SRT integration evidence with that exact kernel SHA.

## Rollback

Before merging the submodule conversion, return to the pre-migration branch if
the clean checkout fails:

```powershell
git switch <pre-migration-branch>
```

The original kernel directory remains in that branch's history. Do not rewrite
or force-push either repository to roll back. Fix the migration branch or make
a corrective commit and repeat the clean-clone checks.

