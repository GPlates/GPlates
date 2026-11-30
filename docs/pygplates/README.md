# Generating the pyGPlates Python API documentation

This directory holds the Sphinx sources for the pyGPlates Python API reference. Sphinx builds
the HTML from the docstrings compiled into the `pygplates` module — it does not read the C++
sources, it *imports the built module* and reads `__doc__`.

## Building

Sphinx must run in the **same Python interpreter that pyGPlates was built against**, because
`autodoc`/`autosummary` import the `pygplates` extension module in-process. So the build target
runs Sphinx as `python -m sphinx` using exactly `GPLATES_PYTHON_EXECUTABLE`, rather than looking
for a `sphinx-build` on the `PATH` (one found there generally belongs to some other Python, and
`pygplates` then fails to import with an unhelpful "no module named pygplates").

Create the platform build environment, then overlay the documentation dependencies:

```bash
conda env create -n gplates -f env.Windows.yml   # or env.macOS.yml / env.Linux.yml
conda env update -n gplates -f env.docs.yml      # sphinx + sphinx_rtd_theme
conda activate gplates
```

See `BUILD-Windows.md` / `BUILD-macOS.md` / `BUILD-Linux.md` for the full build setup. At CMake
configure time you should see:

```
-- Looking for sphinx... - found <version> in <python>
```

If instead it reports `NOT found in <python>`, Sphinx is missing from *that* interpreter and no
documentation target is created.

Then build the `docs-pygplates` target — the `docs-pygplates` project in Visual Studio, or:

```bash
cmake --build <build-dir> --config Release --target docs-pygplates
```

The result is `<build-dir>/docs/pygplates/html/index.html`.

Warnings are errors (`-W`), so the build fails on anything Sphinx complains about; it also builds
in parallel (`-j auto`) on Linux and macOS — Sphinx ignores `-j` on Windows and builds serially.

> **Editing `conf.py.in` does not always trigger a rebuild.** Sphinx invalidates its cached
> doctrees when *config values* change, not when conf.py *code* changes — so editing a handler
> such as `process_docstring` leaves the previously built HTML in place. Delete
> `<build-dir>/docs/pygplates/_doctrees` (or run Sphinx by hand with `-E`) when verifying such a
> change.

> **Build from scratch for anything you publish.** An incremental rebuild produces HTML identical
> to a from-scratch build except for `searchindex.js`, where it silently drops *all* index entries
> (`indexentries` goes from 854 to 0, while `terms`, `docnames` and the rest are unchanged) —
> reproducible across repeated incremental runs. Search still works on page text, but index-entry
> matches are lost. Delete `<build-dir>/docs/pygplates/_doctrees` (and `generated/`) first, or
> pass `-E`.

## Docstring conventions

The docstrings are hand-written in the C++ sources under `src/api/` and in the Python-side API
files under `src/qt-resources/python/api/`. **Both** are compiled into the module, so a
convention or style sweep has to cover both.

Write "pyGPlates" in the middle of a sentence and "PyGPlates" as the first word of a sentence,
paragraph, bullet, note or table cell, in the docstrings and on the narrative pages alike.

### Signature and body

Autodoc cannot introspect a Boost.Python function, so the **first line of the docstring is the
signature** and the body is indented two spaces (`autodoc_docstring_signature` is on):

```
wrap(geometry, [tessellate_degrees])
  Wrap a geometry to the range ...

  :param geometry: the geometry to wrap
  :type geometry: GeometryOnSphere
```

Optional arguments use the bracket notation `[name=Default]`. This is not valid Python syntax, so
Sphinx renders it with `_pseudo_parse_arglist()`; that is fine, but it is also why
**`maximum_signature_line_length` must not be set** — the multi-line signature writer only knows
how to wrap real parameter nodes and emits the `[`/`]` markers with unbalanced HTML around them.

Every documented method needs such a signature, including `__init__`. A class that cannot be
constructed directly still needs an empty one:

```
__init__()
```

Without it, autosummary reports `error while formatting arguments for ...: <Boost.Python.function
object> is not a Python function`.

Do not mark a static method in the body (the old `[*staticmethod*]` marker). Boost.Python's
`.staticmethod()` installs a real `staticmethod` descriptor, which Sphinx detects and renders as
the italic *static* prefix itself (and which `process_docstring` reads for its `:staticmethod:`
option) — a marker only duplicates it.

**Never use single backquotes.** `default_role` is unset in `conf.py.in`, so `` `dict` `` renders
as an italic title reference, not code. Use double backquotes for a literal, or a role.

### Overloads

Boost.Python concatenates the docstrings of overloaded `def()`s into a single `__doc__`, and
pyGPlates deliberately gives each overload its own Parameters/Raises/example block. Extra
overloads are therefore written as further signature-led blocks in the same docstring.

Sphinx cannot render that natively, so `process_docstring` in `conf.py.in` splits the docstring on
those signature lines, dedents each block, and re-emits every extra one as a `py:method` /
`py:function` directive (with `:no-index:`, and `:staticmethod:` where applicable) whose content
is that block's body. Read that function before changing docstring layout — in particular it also
protects a `.. versionadded::` / `.. versionchanged::` written flush at column zero.

### Type fields

`:type x:` / `:rtype:` fields feed **two** consumers: Sphinx auto-links them, and
`pygplates/stub/generate_stub.py` parses them to produce the type stub
`pygplates/stub/__init__.pyi` (see `pygplates/stub/README.md`). One style serves both.

1. **`:type x:` and `:rtype:` contain only a type expression, 100% markup-free** — no
   `:class:`/`:meth:` roles, no ``` ``literals`` ```, no `*emphasis*`. Sphinx auto-links every
   identifier in a type field, but a *single* piece of inline markup anywhere in the field
   disables auto-linking for the whole field. The one intentional exception: the list-like
   docstrings templated in `src/api/PyRevisionedVector.h` interpolate the element type as a
   `` :class:`X` `` role (the stub generator accepts roles for them — see
   `pygplates/stub/README.md`).
2. **Hybrid syntax**: natural prose where unambiguous — `list of GeometryOnSphere`,
   `FiniteRotation, or None` — and Python bracket syntax whenever tuples, dicts or nesting
   appear: `tuple[GeometryOnSphere, dict]`, `dict[FeatureId, list[Feature]]`.
3. **Top-level union separator is `, or`** (house English); `|` is used inside brackets, eg
   `list[PointOnSphere | None]`.
4. **No conditions in type fields.** Clauses like "(if *return_x* is ``True``)" or "depending
   on ..." belong in `:returns:` (or the `:param:` description), where roles and emphasis are
   welcome. The `:rtype:` is the flat union of every possibility — type checkers cannot use the
   conditions anyway.
5. **Field order**: `:returns:` (optional, prose) directly before `:rtype:`; spell it `:returns:`,
   not `:return:`.
6. **Use the real Python type names, singular** — `str` (not `string`/`strings`), `int` (not
   `integer`/`integers`), `bool`, `float`. Only these link: each identifier is resolved as a
   `py:class` cross-reference, and `string` is not a Python type (the stdlib `string` *module* is
   unrelated, and a `py:class` reference never matches a module). Plurals never link either, so
   write `list of str`, not `list of strings`.
7. **Never separate a union with `/`.** Sphinx splits type fields on `[ ] ( ) , |`, ` or `, ` of `
   and `...` — but not on `/`, so `string/os.PathLike` stays one unresolvable token and neither
   half links. Write `str, or os.PathLike`. The sole exception is a union used as a prose
   container's element (`sequence of str/os.PathLike`), where `, or` would re-bind it to the top
   level and change the meaning.
8. Other conventions: a parameter taking an enumeration names the enumeration type
   (`:type property_return: PropertyReturn`), not a list of its values; "returns the *default*
   argument" cases are written `type(default)`; numpy arrays are `numpy.ndarray`.

`intersphinx` is enabled for the Python and numpy documentation, so `str`, `int`, `os.PathLike`
and `numpy.ndarray` resolve to their upstream pages. Note `None` never links — it is documented
as data, not a class.

Example:

```rst
:returns: list of :class:`PlateBoundaryStatistic` ..., or (if *return_shared_sub_segment_dict*
  is ``True``) a ``dict`` mapping each :class:`ResolvedTopologicalSharedSubSegment` to a list
  of :class:`PlateBoundaryStatistic`
:rtype: list[PlateBoundaryStatistic], or dict[ResolvedTopologicalSharedSubSegment, list[PlateBoundaryStatistic]]
```

This is deliberately *not* NumPy-style (napoleon). Napoleon converts to these same info fields
internally, so the HTML would be essentially unchanged, while its
one-Parameters-section-per-docstring assumption conflicts with the per-overload signature-led
blocks above, and both the stub generator's parser and hundreds of docstrings would need
rewriting. The rules above map one-to-one onto NumPy-style `name : type` lines should that ever
be wanted.

Possible future work: `nitpicky` with `nitpick_ignore_regex` would catch unresolvable `:class:`
and type-field references at build time, but its initial burst of warnings needs a triage pass
first.

## What goes in a docstring and what goes in the Primer

A docstring documents one member: what it does, its parameters, return value and exceptions, and
a short example. Anything a reader needs *before* they can use the member - a derivation, an
algorithm, a sign or ordering convention, or a workflow that spans several classes - belongs in
the Primer (a page in `primer/`), and the docstring points at it:

```
  .. seealso:: :ref:`pygplates_primer_equivalent_stage_rotation` in the *Primer* documentation.
```

`PyResolveTopologyParameters.cc` and `PyTopologicalModel.cc` follow this pattern. The reason is duplication: a convention explained inside one method's docstring
gets pasted into the next method that needs it, and the copies then drift. Conversely, a
docstring should not merely say "see the Primer" - it must still state the member's contract.

Enumerations (`bp::enum_`) take their docstring from the constructor's second argument; the
docstring is the only place their values are described (a table of `Value` / `Description`), so
a parameter that accepts an enumeration names it in its `:type:` field (which links to the
enumeration's page), and its `:param:` text mentions only the values that particular function
restricts or defaults to. Exceptions take their docstring from
`export_exception()` in `PyExceptions.cc`. Both are listed in the *Enumerations* and *Exceptions*
sections of `pygplates_reference.rst`; the enumerations use the custom autosummary template
`_templates/autosummary/enum.rst`, because the default class template would list every method
that a Boost.Python enum inherits from `int`. The pure-Python `CrossoverType` and `CrossoverResult`
(classes of integer constants in `Crossovers.py`) follow the same pattern: a class docstring with
the table of values, and an entry in the *Enumerations* section. The `Crossover` named tuple uses
the same template, so that its page shows the table of fields in its docstring and not what
`namedtuple` generates.

Pure-Python API files (`src/qt-resources/python/api/*.py`) are exec'd into the `pygplates`
module namespace, so every module-level name they define becomes a public attribute of
`pygplates`. Alias imports with a leading underscore (`import itertools as _itertools`).

## Links in Primer prose

These rules are for the prose of the Primer pages (`primer/*.rst`); docstrings keep the conventions
above. A *sub-section* here is the text under one heading, down to the next heading of any level.
So far the rules have been applied to the Topologies, Reconstruction using topologies and
Deformation pages only.

1. **Link every pyGPlates name at its first mention in each sub-section**, whether or not it is
   the subject of the sentence. Do not link a repeat in the same sub-section: write it as an
   inline literal.
2. **A link displays the name, in one of two forms.**
   - The first mention is the full name:
     `` :meth:`pygplates.TopologicalSnapshot.get_resolved_topologies` ``.
   - A later link in the same sub-section, once the class is clear from the text, uses the short
     `~` form, which displays the last part only:
     `` :meth:`~pygplates.TopologicalSnapshot.get_point_locations` `` reads `get_point_locations()`.
   - In running prose, a list of the members of one class gives the first in full and the rest
     short. In a bulleted list (or a table) whose lead-in names the class, every item uses the
     short form, so that the items look alike.
   - There is no partially qualified form (`TopologicalSnapshot.get_point_locations()`).
   - The one exception: prose may be the text of a link to a **class** when it names that class's
     concept, as in "a `` :class:`topology location <pygplates.TopologyPointLocation>` ``" or "the
     `` :class:`strain rates <pygplates.StrainRate>` `` of the points". Keep it to that. A method or
     an attribute is always linked by its name, since the name tells the reader more than prose
     would: "make a copy with `` :meth:`pygplates.Feature.clone` ``", not "make a
     `` :meth:`copy <pygplates.Feature.clone>` ``".
3. **An unqualified method name that means a member of a class named earlier is a short link**, not
   a literal. The link shows the reader its owner. (A second mention of the same method is a
   repeat, and so a literal.)
4. **Inline literals stay for what is code but not a pyGPlates name**: arguments and keyword values
   (``` ``export_topological_line_sub_segments=False`` ```), expressions
   (``` ``pygplates.TopologicalSnapshot(...)`` ```), attributes of the variables of an example, and
   Python's own names (``` ``None`` ```, ``` ``math.isnan()`` ```).
5. **Tables** may use the short form throughout, to keep the columns narrow.

A name that has no target of its own, such as an enumeration value or a class constant
(`pygplates.ScalarType.gpml_crustal_thickness`), links to its class with the name as the text:
`` :class:`pygplates.SortPartitioningPlates.by_plate_id <pygplates.SortPartitioningPlates>` ``.
In the short form the text is the last part alone. A constructor is linked the same way, to
`__init__`:
`` :meth:`pygplates.ResolveTopologyParameters() <pygplates.ResolveTopologyParameters.__init__>` ``.

Check the built page after changing links: an unresolved `:class:` or `:meth:` is not a build
error (`nitpicky` is off), it just renders without a link.

## Math markup

The narrative pages (the primer and the sample-code walkthroughs) use `:math:` roles and `.. math::`
directives, rendered in the browser by MathJax via `sphinx.ext.mathjax`. Do not set `mathjax_path` —
the extension's default already tracks a current MathJax release. The override this project carried
until 2026-08 pointed at `cdn.mathjax.org`, retired in 2017; it still answers, but only with a shim
that redirects to MathJax 2.7.1, so the docs silently ran an eight-year-old renderer off a service
that may stop answering at any time.

**Escape underscores inside `\text{...}`.** `_` is a math-mode-only character in LaTeX. MathJax 2
tolerated it and rendered it literally, so this went unnoticed for years; MathJax 3 and later reject
it, and `\text{geometry_final}` renders as the error `'_' allowed only in math mode`. Write
`\text{geometry\_final}`, which is correct under every renderer. Underscores *outside* `\text{}` are
ordinary subscripts and need no escaping (`t_{from}`, `P_{A}`).

Because MathJax runs in the browser, a clean Sphinx build proves nothing about the math — the build
only checks that the reST parses. Open the affected pages after changing any formula.

## Why autosummary with `:toctree:`

`pygplates_reference.rst` lists the API under `autosummary` directives with the `:toctree:
generated` option, so Sphinx writes a stub `.rst` file per class/function into `generated/` in the
build tree (hence `autosummary_generate = True`). Each class therefore gets its own HTML page —
lighter to load than one enormous page — and each page opens with a summary table of its members,
which `automodule` does not provide.

Autosummary emits a bare `.. autoclass::` into each stub, with no `:members:`, so members would go
undocumented. `autodoc_default_options` supplies the defaults instead:

- `'members': True` — document the members.
- `'inherited-members': False` — inherited members are deliberately *not* documented. They still
  appear in the class's summary listing, just without a link, which is a reasonable hint to go
  read the base class. It also avoids confusing entries such as `GeometryOnSphere.get_points()`
  showing up on `PointOnSphere`.
- `'show-inheritance': True` — show base classes.

Apart from `enum.rst` (see *What goes in a docstring and what goes in the Primer* above),
autosummary *templates* are not used; the defaults plus `autodoc_default_options` give good enough
output.

### Adding, removing or renaming classes and functions

The old advice was to delete the `generated/` directory whenever anything was added, removed or
renamed. Re-tested against the current Sphinx (2026-08):

- **Adding or changing members: nothing to do.** `autosummary_generate_overwrite` has defaulted to
  true since Sphinx 2.0, and a stub deliberately edited to be stale was overwritten on the next
  build.
- **Removing or renaming a class/function: delete its stale `generated/*.rst`.** Autosummary never
  deletes stubs it no longer generates. Because warnings are errors, this now *fails the build*
  rather than silently publishing a stale page — you get `autodoc: failed to import 'X'` plus
  `document isn't included in any toctree`. Deleting the file (or the whole `generated/`
  directory) fixes it.
