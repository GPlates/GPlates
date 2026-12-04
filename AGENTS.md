# AGENTS.md

Guidance for AI coding agents working in this repository.

## One repo, two products

GPlates (Qt desktop app) and pyGPlates (Boost.Python extension module) are built from the
same sources, selected by the CMake option `GPLATES_BUILD_GPLATES`. It is declared in
`cmake/modules/Version.cmake` (not `ConfigDefault.cmake`) and **defaults to `TRUE`**, so a
pyGPlates build that omits `-DGPLATES_BUILD_GPLATES=FALSE` silently builds GPlates instead.

There is one development branch, `main`, and both products are developed on it. Building
either one from the same worktree is normal; keep them in separate build trees
(`build-pygplates/`, `build-gplates/`) so neither reconfigure invalidates the other.

Versions are **derived, not written**. `cmake/modules/VersionRelease.cmake` holds the release
each line is heading towards (`GPLATES_RELEASE_VERSION`, `PYGPLATES_RELEASE_VERSION`), and
`cmake/modules/VersionFromGit.cmake` adds a development number counted from the first-parent
distance to the nearest release tag — giving `GPLATES_SEMANTIC_VERSION` (eg, `2.6.0-47`) and
`PYGPLATES_PEP440_VERSION` (eg, `1.1.0.dev46`) in `cmake/modules/Version.cmake`. Do not add a
literal version back: a hand-incremented development number has to anticipate the order in
which branches *merge*, which is why the old one repeatedly collided and drifted.

To see what a checkout resolves to, without configuring a build:

```
cmake -P cmake/modules/VersionFromGit.cmake pygplates
cmake -P cmake/modules/VersionFromGit.cmake gplates
```

Counting needs the full history, so a shallow clone is refused rather than allowed to produce
a plausible but wrong number. A build with no repository at all (a source archive, or a wheel
built inside the Linux container) takes the versions from `-D` defines, environment variables
of the same names, or the generated `cmake/modules/VersionRecorded.cmake` that ships in the
sdist; `VersionFromGit.cmake` documents the whole resolution order.

**Both versions are always resolved, whichever product is being built** — `src/global/Version.cc`
is compiled into pyGPlates as well, and the GPlates version string reaches user data (exported
shapefiles carry it). So supplying only `PYGPLATES_PEP440_VERSION` to a git-less pyGPlates build
is not enough.

## Build

Dependencies come from conda-forge; the environment files are per-platform and all create an
environment named `gplates`.

```
conda env create -n gplates -f env.Windows.yml   # or env.macOS.yml / env.Linux.yml
conda activate gplates
```

```
cmake -S . -B build-pygplates -G Ninja -DCMAKE_BUILD_TYPE=Release -DGPLATES_BUILD_GPLATES=FALSE
cmake -S . -B build-gplates   -G Ninja -DCMAKE_BUILD_TYPE=Release -DGPLATES_BUILD_GPLATES=TRUE
cmake --build <build-dir>
```

- Do **not** pass `-DCMAKE_PREFIX_PATH` or `-DBoost_ROOT`. The root `CMakeLists.txt` detects
  `CONDA_PREFIX` itself. Configure output must include `Detected active conda environment`; if
  it does not, the environment was not activated and the build will find the wrong dependencies.
- The conda environment must use OpenBLAS, never MKL (`libblas=*=*openblas`). MKL cannot be
  bundled into a standalone GPlates, and numpy then fails to import.
- **Windows: plain PowerShell cannot configure a Ninja build.** `conda activate` runs the
  `vs2022_win-64` vcvars script in a nested `cmd`, so the compiler environment never propagates
  back and CMake reports "No CMAKE_C_COMPILER could be found". Use **Anaconda Prompt (cmd)** or
  **Developer PowerShell for VS 2022**. CI does the same via `shell: cmd /C call {0}`.
- `GPLATES_USE_PRECOMPILED_HEADERS` must stay `FALSE` in CI — sccache cannot cache PCH
  translation units.
- The environment files install **Qt6**. A Qt5 build needs a *second* environment, hand-edited
  as the comment at the top of each `env.*.yml` describes (`qt-main<6` and `qwt<=6.2.0`;
  Windows may optionally use `vs2019_win-64`). Agents: **do not create or modify conda
  environments unprompted** — if the environment a task needs is missing, say so and ask.
  Which environments exist, and what they are called, is the developer's choice.
- `.clangd` is **generated** on every configure from the committed `.clangd.in`, pointing at the
  most recently configured in-source build tree. Edit `.clangd.in`, never `.clangd`. Generation
  is skipped for out-of-tree builds (`pip install .`, `conda build`) and for VS/Xcode generators.

Full instructions: `BUILD-Windows.md`, `BUILD-macOS.md`, `BUILD-Linux.md`.

## Test

CTest is the only top-level test runner, and the tests run in every build configuration. Pass
`-C` the configuration you built:

```
ctest --test-dir build-pygplates -C Release --output-on-failure
ctest --test-dir build-gplates   -C Release --output-on-failure
```

On a single-config (Ninja) tree `ctest` finds every test without `-C`; with a multi-config
generator (Visual Studio, Xcode) `-C` is what selects the configuration to test.

A failed `GPlatesGlobal::Assert` aborts by default in a GPlates debug build (`GPLATES_DEBUG`, which
is Debug *and* RelWithDebInfo), so that a debugger stops where it failed.
`gplates_unit_test_main.cc` makes it throw instead (`GPLATES_UNIT_TEST_ABORT_ON_ASSERT` restores
the abort), and the pygplates module always throws, so error-path tests pass everywhere — never
guard one with `#ifndef GPLATES_DEBUG`. The per-product default is in
`src/global/GPlatesAssert.cc`, keyed on `GPLATES_PYTHON_EMBEDDING`. Do not move that choice into
`BOOST_PYTHON_MODULE(pygplates)`: the module init also runs inside GPlates' embedded interpreter,
so it would flip GPlates too.

On Windows every configuration builds against the release C runtime
(`cmake/modules/ConfigDefault.cmake`): conda has no debug builds of the dependencies, and a Debug
tree on the debug C runtime crashes before running a single test.

**One passing test is not a green suite.** `version-resolver-test` belongs to neither product — it
runs a CMake script and builds nothing — so it is registered, and passes, in every tree. If it is
the only test in `build-gplates`, GoogleTest was not found at configure time and there is no
unit-test target.

The GPlates unit-test binary is `EXCLUDE_FROM_ALL`, so build it explicitly:

```
cmake --build build-gplates --target gplates gplates-unit-test
```

Use GoogleTest for all new C++ tests; do not mix frameworks. Conventions (headless,
working-directory independent, `GPLATES_UNIT_TEST_DATA_DIR`, `QTemporaryDir`, and leaving
`git status` clean) are in `docs/design/testing/README.md`.

## Architecture pages

`docs/design/architecture/` maps the code by *area* (a subject such as reconstruction, not a
directory). Its `README.md` is the map of `src/` and lists the areas; each area with a page has its
own directory there. **Before changing an area, read its page. A pull request that changes an
area's structure updates its page in the same pull request.** The layer diagrams in
`dependency-matrix.md` are generated; the layer groups they measure against are `LAYERS` in
`cmake/pygplates_source_closure.py`, described in the README.

Some designs also have an overview (`<design>-overview.md`, beside the design document it
explains; the README lists them and says how the kinds of document are read). A pull request that
changes a design with an overview checks the overview in the same pull request.

## The pyGPlates module boundary

The pygplates module compiles only the **include closure of the pyGPlates API** — not the
whole tree. The layering, which directory a new class belongs in (a directory is a subject,
not a shape of code; `property-values/` holds property values, not code that operates on
them), the rules for new files (which directory kind defaults to GPlates-only, `.h`/`.cc`
pairing for AUTOMOC, no `QMessageBox` in shared code) and the enforcement are described in
`docs/design/architecture/README.md`. Two pyGPlates CTests enforce the boundary:
`pygplates-source-closure-test` (the source list must equal the closure computed by
`cmake/pygplates_source_closure.py`, which also drift-checks the committed dependency matrix)
and `pygplates-linkage-test` (`cmake/check_linkage.py` - the built module must have no direct
dependency on GPlates' GUI/rendering libraries). When either fails after adding a file or an
`#include`, the failure message says which CMake list to fix — do that rather than
weakening the tracer.

**CI builds both products on every push**, which is what makes the boundary enforceable: the
two CTests above are pyGPlates tests, so only a pyGPlates build can run them. Until the develop
branches were unified each workflow ran on its own branch and built only its own product, and a
change to the shared sources or the CMake source lists could break the other product undetected
— discovered at the next sync merge, where it looked like the merge's fault. Both defects PR #70
fixed had been hiding in exactly that gap.

What CI still does **not** cover is Qt5. Build GPlates under Qt5 locally before pushing a change
that could plausibly be Qt-version-sensitive (any `QT_VERSION` conditional, `qt-widgets`, or a Qt
include whose header moved between Qt5 and Qt6). That needs a second conda environment (see
*Build* above); if it is not set up, say what you could not verify rather than skipping it
silently.

## Python API docstrings and the `.pyi` stub

Docstrings are hand-written in **two** locations — `src/api/*.cc` (C++) and
`src/qt-resources/python/api/*.py` (Python) — and both are compiled into the module. A given
entity's docstring lives in exactly one of them, so edit it where the entity is defined; but
check both when searching, and **any convention or style sweep must cover both**.

`pygplates/stub/generate_stub.py` parses the `:type:`/`:rtype:` fields to produce
`__init__.pyi`, so docstring wording is load-bearing: a change can stale the stub and fail
`pygplates-stub-test`. After changing the Python API surface or its docstrings, regenerate and
verify the stub rather than leaving it stale.

```
# Rewrite the committed stub, and report whether it had drifted:
python pygplates/stub/generate_stub.py --module-dir <dir-containing-built-pygplates>     --output pygplates/stub/__init__.pyi --check pygplates/stub/__init__.pyi
```

`--check` only compares and exits non-zero; `--output` is what actually rewrites the stub.

`*.pyi` is pinned to LF in `.gitattributes` because `--output` always writes LF; a CRLF checkout
would show every regeneration as a whole-file change (`--check` ignores line endings).

The docstring conventions are strict and are the highest-value style document in the repo:
`docs/pygplates/README.md`

## Docs

```
conda env update -n gplates -f env.docs.yml
cmake --build <build-dir> --config Release --target docs-pygplates
```

Sphinx must run in the same interpreter pyGPlates was built against (autodoc imports the module
in-process), which is why the target invokes `${GPLATES_PYTHON_EXECUTABLE} -m sphinx` rather than
a `sphinx-build` on `PATH`. Sphinx runs with `-W`, so warnings are errors.

**Build docs from scratch for anything published.** An incremental rebuild silently drops *all*
index entries from `searchindex.js` while leaving the HTML identical. Delete
`<build-dir>/docs/pygplates/_doctrees` and `generated/`, or pass `-E`. Removing or renaming a
class also requires deleting its stale `generated/*.rst` or the build fails.

**Published docs** are served by GitHub Pages from the generated `gh-pages` branch, at
`https://gplates.github.io/GPlates/pygplates/`: `dev/` from each push to `main` that CI builds, and
each release series when its GitHub release is published. Only CI writes to `gh-pages`. A pull
request's Linux leg builds the docs too, so a docstring that makes Sphinx warn fails CI. So does
dropping a page that is published, or an old anchor the build keeps: links to them are in papers
and other sites, so a page that is removed or renamed keeps a page at its old path. How publishing
works, why, and which addresses must keep working: `docs/design/documentation-hosting/README.md`.
How to re-publish: `docs/pygplates/README.md`, *Publishing*.

## Code style

There is no `.clang-format` or `.clang-tidy` in this repo, but the existing C++ is consistent and
new code is expected to match it. Measured over `src/`:

- **Hard tabs** for indentation, never spaces (~97% of files).
- **Allman braces throughout** — the opening brace goes on its own line for namespaces, classes and
  functions *and* for `if` / `for` / `while` bodies (~92%). Do not use K&R style.
- **Wrap at 100 columns**, counting a tab as 4. In existing code, match the surroundings instead:
  a line you add or change may be as long as the longest code line within 30 lines of it (either
  side), up to a hard limit of 130, so that it does not look out of place among them. pyGPlates
  docstring literals (`src/api/`) neither count as neighbours nor are bound by either limit: they
  have a limit of their own (`docs/pygplates/README.md`, *Line width*).
  Don't rewrap old code to suit either limit. (Much of the existing tree wraps nearer 80; about 4%
  of its lines exceed 100, and 0.4% exceed 130.)
- **Pointer and reference tokens bind to the name**: `Type *name` and `Type &name`, never
  `Type* name` or `Type& name`. This one wins over the file-matching rule below: a few older
  files bind them to the type, and new code in them still binds to the name.
- **Data members are prefixed `d_`** — `d_feature_ref`, `d_is_active`.
- **Function and method signatures always break across lines**, however short they are. The return
  type goes on its own line, the name and `(` on the next, and **every** parameter on its own line
  indented **two tabs** relative to the name (~93% of multi-parameter signatures). The closing `)`
  stays on the last parameter's line, carrying any trailing qualifiers. A leading `virtual` or
  `static` goes on its own line too, above the return type:

  ```
  boost::optional<PointOnSphere>
  is_close_to(
  		const PointOnSphere &test_point,
  		const AngularExtent &closeness_angular_extent_threshold,
  		real_t &closeness) const;

  static
  non_null_ptr_type
  save_session(
  		QString project_filename);
  ```

  When a single parameter is itself too long to fit, wrap it however reads best — there is no fixed
  rule for that case.

- Every file opens with the **GPL-2 header block** carrying the `$Id$` / `$Revision$` / `$Date$`
  keywords; copy the block from a neighbouring file.
- Include guards are `GPLATES_<DIR>_<FILE>_H`.
- Group `#include`s by source subdirectory, separated by blank lines.

Where this guidance and a specific file disagree, match the file you are editing.

## Branches and pull requests

This is **no longer** gitflow — it is the trunk-plus-release-series model, described in `README.md`
and argued for in `docs/design/versioning/README.md`.

- **`main`** is the single development branch and the repository's default. Both products are
  developed on it; there is no per-product branch.
- **release series** branches — `release/gplates-<X.Y>`, `release/pygplates-<X.Y>` — are
  permanent, cut from `main` when the first release in the series is prepared. **Release tags
  live only here**, never on `main`: candidates, the release, and each later patch release are
  successive commits on the one branch, so the tip is always the newest X.Y.z. There is no
  `hotfix/` concept and no permanent 'production' branch.
- **short-lived** branches: `feature/<name>` and `fix/<name>` off `main` (a fix rather than a
  feature, but otherwise identical), and patch branches off a release series branch.
- **fixes move between `main` and a series branch by `git cherry-pick -x`**, in either
  direction — never by merging a series branch into `main`. Such a merge conflicts on
  `VersionRelease.cmake` every time (each side has moved its release target), and when it does
  not conflict it silently hands `main` the series branch's target.
- GitHub rulesets refuse force pushes to `main` and `release/*`, deleting either, and moving or
  deleting a release or anchor tag: the version count depends on that history. See section 13 of
  `docs/design/versioning/README.md`.

**Base pull requests on `main`, never on a release series branch.** CI enforces this: both
`build-test-gplates.yml` and `build-test-pygplates.yml` run only on `main`. Building **both**
products on every push is deliberate — it is what closes the coverage gap that two develop
branches used to leave open (see *The pyGPlates module boundary*).

Pull requests are merged with a merge commit (`Merge pull request #N from …`), so a branch's
commits become the permanent record. **Whether to tidy a branch before merging is a judgement
about that branch, not a convention** — there is no squash policy. Ask what a reader hitting the
commit in
`git log` or `git bisect` a year from now gets from it:

- **Squash** commits that exist only because of iteration — "fix the CI", "try again", a typo
  fixed three commits later, a build fixed in the next commit. They carry no information and
  they make `bisect` land on broken trees. The cibuildwheel PRs each landed as one or two
  commits for exactly this reason; the CI thrash behind them was worth nothing to anyone.
- **Keep** commits that record a distinct decision — including a revert whose message says why
  the change turned out to be unnecessary. That is history, not churn.

When in doubt, keep. Rewriting a branch that has already been pushed is a decision for the
author, not something to do in passing: force-pushing detaches any review comments, and other
people may have fetched it.

**Commit messages.** Because the commits are the permanent record, write them for that reader:

- Subject: imperative mood, no trailing period, **at most 72 characters**, ideally 50-65. Tools
  that show one line per commit (`git log --oneline`, GitHub's commit list, shortlogs) cut or
  wrap anything longer.
- A blank line, then a body wrapped at 72 columns.
- The body says *why*, and what the diff cannot show: the alternative rejected, the trap avoided,
  how the change was verified. Don't narrate the diff, list files, or restate a comment or doc
  the commit adds — point to it instead.
- Scale the body to the change. A one-line fix needs a line or two, or none; a body longer than
  its diff is a signal to cut. The message should still make sense on its own.
- No Conventional Commits `type:` prefixes; nothing here consumes them.

The GitHub remote is `https://github.com/GPlates/GPlates.git`, usually named `origin`. Some
checkouts give it another name and have no `origin` at all, so **name the remote explicitly** in
push and fetch commands rather than assuming. There is an active downstream fork tracking the
development branch, so changes merged there warrant extra care.

## Releases (pyGPlates wheels)

Set `PYGPLATES_RELEASE_VERSION` in `cmake/modules/VersionRelease.cmake` to the release version,
commit, then tag **exactly** `PyGPlates-<version>` on the release series branch
`release/pygplates-<X.Y>` (release tags belong only there — see *Branches and pull requests*).
Pushing the tag starts the run, which fails in its first minute on a mismatch, a `.dev`
version, a commit that does not freeze GPlates or record its cut, or a final release that is not
its last candidate unchanged (plus one commit setting the target and the changelog heading). Tag
locally and check the version before pushing: after a candidate, the release's target is refused
on any commit not yet tagged as it, because the version there would sort below the candidate. The
commit that cuts a series branch also freezes the other product's version there, and records
the `main` commit it was cut from (`VersionRelease.cmake` says how): otherwise that product's
own later releases stop every configure on this branch, tags included, and this series' releases
stop every configure on branches made from `main` before the cut. A development version is
built only by a manual dispatch — from a `PyGPlates-*.dev*` tag, by preference, so that the build
stays findable — and a dispatch can never publish. Standing on the release tag, the derived
version *is* the release target (no development number), which is what makes the two agree.
Afterwards move the targets on, on both branches: the series branch to the next patch after a
release (nothing after a candidate — the next commit there sets the next candidate or is the
release), and `main` to the next minor when the series gets its *first* tag. Left behind,
the following commit resolves to a version sorting below the one just released, or re-issues
numbers the development branch has already used — a hard error rather than a bad package. The
resolver also refuses a target that sorts below the nearest release or skips a version;
`cmake -P cmake/modules/VersionFromGitTest.cmake` runs those rules as tests.
Publishing uses PyPI Trusted Publishing (OIDC, no tokens) and pauses for manual approval on the
`pypi` deployment environment. **Renaming `.github/workflows/build-wheels.yml` silently breaks
publishing** — the trusted-publisher registration binds to the filename. Adding a Python version
requires updating both `[tool.cibuildwheel].build` in `pyproject.toml` and `PYTHON_VERSIONS` in
`pygplates/wheel/versions.sh`, or the sdist job fails. Details: `pygplates/wheel/README.md`.

Cutting a series branch of either product also closes that series to features, so move every
issue still open in its GitHub milestone (`PyGPlates 1.1`, say) to the next series' milestone
(`PyGPlates 1.2`), creating it if need be. Milestones are per series, not per release, because a
patch release takes only cherry-picked fixes.

## Working agreements

- Propose a plan and get agreement before multi-file refactors, and before changing build logic
  or CI: `find_package` calls, options, targets, install and packaging, version resolution, or
  workflow files. A plan the developer has already agreed covers the changes it describes.
  Adding or removing a file in a source list, or the fix a test's failure message prescribes,
  needs no plan.
- `pyproject.toml` is heavily commented and is the authoritative reference for the
  scikit-build-core and cibuildwheel configuration; read those comments before changing it. Note
  that its per-platform `config-settings` tables *override* rather than merge with the base table.
- The `pygplates.pygplates` private submodule must not be flattened: `dill` resolves dotted names
  via `getattr` on the parent package, unlike stdlib `pickle`.

### Changelogs

Each product has its own: `CHANGELOG-GPlates.md` and `CHANGELOG-pyGPlates.md`, newest release
first. A pull request that changes something users can see adds its entry **in the same pull
request**, under the product's `(unreleased)` section — the author has the context, and whoever
prepares the release does not.

- One bullet per change, describing what changed for the user; sub-bullets only for detail a user
  needs. No implementation detail or file names. Descriptive, not verbose — the same standard as
  commit messages.
- A change in shared code that users of both products can see goes in both files, worded for each
  audience: menus and dialogs for GPlates, API names for pyGPlates.
- Refactors, CI and build plumbing that users cannot see get no entry.

### Planning documents

A plan records work in progress: steps, status, open questions, findings. Design documents
describe the design as it is and why. They may record rejected alternatives and deferred work, but
not progress, so a plan never goes in `docs/design/`. Distilling a plan means moving what lasts out
of it:

- rationale, constraints and rejected alternatives go into `docs/design/`, or the README next to
  the code;
- traps go into comments at the code where they bite;
- user-visible changes go into the changelog.

An explainer written for the developer while a branch is in progress is a plan document too. At
distillation it becomes the design's overview, rewritten from the code, where the design document
has become too detailed to learn the design from (most of it is degenerate-case handling, or a core
idea needs worked examples); otherwise it goes the way of the plan: what lasts in it is distilled,
and it is deleted with the plan. The developer may also ask for an overview of existing code: it is
written from the code, and every statement in it is checked against the code, as an area page's
are.

Where the plan lives depends on the branch:

- **A short-lived branch** keeps its plan outside the repository, and distils it once, before its
  pull request is opened.
- **A long-lived branch** keeps its plan in the repository, in `docs/plans/<name>/`, where `<name>`
  is the branch name without its `feature/` or `fix/` prefix. The plan then travels with the branch
  to every clone. `PLAN.md` is the entry point; add files beside it as the plan grows. Distil as the
  work goes, not all at the end:
  - Record a decision, a rejected alternative or a trap when it is made or found, in the plan or
    in a comment at the code. The code will never show a rejected alternative, so one left for
    the end is lost.
  - Write a stage's design document when the stage is complete. A design document written ahead of
    the code describes a moving target, and has to be rewritten.
  - Before the branch merges, check every design statement against the code, then delete
    `docs/plans/<name>/`.
  - If the work reaches `main` in several pull requests, the plan merges with them: each pull
    request distils what it completed, and the last one deletes the plan.

Whether a branch is long-lived is the developer's decision; an agent does not promote a branch on
its own judgement. When the developer says that a branch is long-lived, move its plan into
`docs/plans/<name>/PLAN.md` on that branch, from wherever it was kept outside the repository (an
agent's plan directory, say), and commit it. From then on, update the copy in the repository and
not the old one.

Once a plan is deleted, anything it held that was not distilled survives only in git history, which
nobody reads. So distil with the most capable model available, and check the result against the
code.
