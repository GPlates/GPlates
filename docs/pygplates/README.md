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

## Publishing

The documentation is published by GitHub Pages from the `gh-pages` branch, under
<https://gplates.github.io/GPlates/pygplates/>:

| Path | What | Published by |
|---|---|---|
| `dev/` | `main` | `build-test-pygplates.yml`, after each push to `main` that it builds (it skips a push that changes only Markdown files) and that passes its tests on all three platforms |
| `<X.Y>/` | the newest release in the X.Y series | `publish-docs-pygplates.yml`, when the GitHub release of a final `PyGPlates-X.Y.Z` tag is published |
| `stable` | a link to the newest release series | the same, when it publishes a newer series than the one `stable` points at |
| `1.0/` | pyGPlates 1.0 | a copy, made once |

Only CI writes to `gh-pages`, always through `publish_docs.py`, which replaces one of these
directories and nothing else. How this works, why it is done this way, and which published
addresses have to keep working are in `docs/design/documentation-hosting/README.md`.

To publish again by hand, run the workflow from the Actions tab: `build-test-pygplates.yml` on
`main` for `dev`, or `publish-docs-pygplates.yml` with the release's tag and *publish* ticked.
With *publish* unticked, `publish-docs-pygplates.yml` only builds, keeps the HTML as a run
artifact, and runs what publishing would without pushing: that is how to try it on a release
candidate, which is never published.

Both workflows set `PYGPLATES_DOCS_BASE_URL` for the build, so that every published page names
its `stable/` page as its canonical URL (see `build_docs.py`). A local build has no need to.

### What a pull request is checked for

The Linux leg of `build-test-pygplates.yml` runs the `dev` build on a pull request too, without
publishing it. Three things can fail it:

- **A Sphinx warning.** A docstring or page that makes Sphinx warn fails the build (`-W`).
- **A lost anchor.** Links to some sections of the pyGPlates 1.0 documentation are published, so
  the build keeps their anchors: those of the old single-page Primer (`write_primer_anchors` in
  `conf.py.in`) and twenty-three section anchors on other pages (`check_old_anchors`). A rewrite that
  drops one gets a warning naming it. A local build checks this too.
- **A dropped page.** Every page of the release series `stable` points at must still be built,
  since links to `stable/` follow it to the next release. To run the check on a local build,
  fetch `gh-pages` and name its remote:

  ```bash
  python docs/pygplates/publish_docs.py --html <build-dir>/docs/pygplates/html --check-against <remote>/gh-pages
  ```

So a page that is removed or renamed keeps a page at its old path, which redirects to its
replacement or says where the page went. The design document says how, what cannot be done that
way yet (a page under `generated/`), and how a page is given up where it cannot
(`GIVEN_UP_PAGES` in `publish_docs.py`).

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

The signature lines also make the message of a `pygplates.ArgumentError`, raised when no
overload accepts the arguments of a call: `src/qt-resources/python/api/ArgumentErrors.py` lists the
function's documented signatures, each followed by its parameters' `:type:` fields, in place of
Boost.Python's C++ signatures. It does so only if each documented parameter has the same name in
the C++ (its `bp::arg`), which a keyword argument needs anyway; `pygplates-test` fails for a
function where one doesn't. A function without a signature line gets the first paragraph of its
docstring instead (so a pickle-only constructor's "You cannot directly instantiate this class from
Python." is what a caller sees).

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

### Line width

A docstring line is at most **150 columns**, measured on the source line with a tab counted as 4,
in both corpora. A long line scrolls sideways in an editor, and in the stub, which copies the
docstring text.

In `src/api/*.cc`, one source line holds one docstring line: end the literal with `\n`, as every
docstring line already ends, and continue the text in the next literal, at the same indentation.
Don't split one docstring line across several literals without a `\n`: the source lines get
shorter, but the docstring and the stub keep the long line. reStructuredText joins the lines of a
paragraph again, so the page is the same either way.

- A line that continues a field (`:param x:`) or a bullet is indented past the field's or the
  bullet's marker, as reStructuredText requires (eg, four spaces for a field at two).
- That includes the type fields (`:type x:`, `:rtype:`, `:type:`): `generate_stub.py` and the
  `ArgumentError` messages (`ArgumentErrors.py`) join a type field's continuation lines before
  reading it. A continuation line is a non-blank line indented more than the field, that doesn't
  start another field or a bullet.
- A simple table may let its last column run past the border, so a long row wraps its last column
  onto continuation lines, whose first column is blank. Sphinx gives the columns no widths, so the
  page does not change.
- A literal block (`::`) and the signature line are never wrapped.

A line at or under the limit is left as it is: rewrapping short lines only churns the history.

### Links to a constructor

A link that names a constructor shows the call and links to `__init__`, as Primer prose does (see
*Links in Primer prose*): `` :meth:`GmlDataBlock() <GmlDataBlock.__init__>` ``, or, in the class's own
docstrings, `` :meth:`GmlDataBlock() <__init__>` ``. Not `` :meth:`GmlDataBlock.__init__` ``, which
shows `GmlDataBlock.__init__()`. A link with prose for its text (`` :meth:`constructor<__init__>` ``)
is fine as it is.

### Class attributes

A class attribute that Boost.Python defines with `def_readonly()` on a value that isn't a data
member (`FeatureType.gpml_coastline`, `Vector3D.x_axis`, `Earth.mean_radius_in_kms` and the like)
can't have a docstring: Boost.Python drops it, and Python can't add one. Its documentation lives in
`conf.py.in` instead:

- A feature type's or property name's text is generated from its value: its GPGIM name, linked to
  that name's entry in the GPGIM documentation. A property name of an enumeration or geometry
  property is also in `_ENUMERATION_PROPERTY_NAMES` or `_GEOMETRY_PROPERTY_NAMES`, and its text
  says so.
- Any other's text is one sentence in `_CLASS_ATTRIBUTE_DOCSTRINGS`. An attribute added without
  one fails the docs build, and so does an entry for an attribute that no longer exists, a text
  that doesn't name its value (where the value has a qualified name, eg `gpml:CrustalThickness`),
  and an attribute of a nested class (documented on its outer class's page, which the template
  doesn't reach).

The class template (`_templates/autosummary/class.rst`) writes the attributes' summary table and
an entry for each. A class docstring refers to them ("listed under *Attributes* below", or by an
`:attr:` role) rather than listing them again.

### Type fields

`:type x:` / `:rtype:` fields feed **two** consumers: Sphinx auto-links them, and
`pygplates/stub/generate_stub.py` parses them to produce the type stub
`pygplates/stub/__init__.pyi` (see `pygplates/stub/README.md`). One style serves both. (The
`ArgumentError` message also shows the `:type x:` fields, as written; see *Signature and body*.)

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
9. **`iterable of X` or `sequence of X` follows the binding.** Write `iterable of X` when it reads
   the argument with `PythonExtractUtils::extract_iterable` (one pass, so any iterable works: a
   generator, `zip(...)`, a numpy array), and `sequence of X` when it needs a real sequence
   (`check_sequence`, which raises `TypeError` for an iterator, or Python `len()` and indexing).
   One exception: a field taking a `dict` or a sequence of (key, value) pairs keeps `sequence of
   (K, V) tuples` even where any iterable works. With `Iterable` in that union, mypy rejects a
   `dict` literal, since a `dict` is an iterable of its keys. (The generator makes an argument's
   `dict` a `Mapping`, which is covariant, so a `dict` that pyGPlates returns, such as
   `dict[ScalarType, list[float]]`, can be passed back where `dict[ScalarType, iterable of float]`
   is documented. A returned `dict` stays a `dict`.)
10. **A point given by its coordinates** is `sequence (latitude,longitude) in degrees or (x,y,z)`,
    which the generator makes `Sequence[float]`: the converters take any non-iterator sequence
    (a list, a tuple) of the right length, which the stub can't express. A vector is `sequence
    (such as list or tuple) of float`, or `sequence (x,y,z)` as the element of a sequence (where
    `or sequence of float` would trip the generator's bare-`or` lint). Any group of coordinates
    (`sequence (magnitude, azimuth, inclination)`) is a sequence, even where the binding would
    also take an iterator. A value the binding *returns* as a tuple stays a tuple
    (`tuple (float, float)`).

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
`export_exception()` in `PyExceptions.cc`, except `ArgumentError` (Boost.Python's class, which
`src/qt-resources/python/api/ArgumentErrors.py` names and documents). Both are listed in the
*Enumerations* and *Exceptions* sections of `pygplates_reference.rst`; the enumerations use the custom autosummary template
`_templates/autosummary/enum.rst`, because the default class template would list every method
that a Boost.Python enum inherits from `int`. The pure-Python `CrossoverType` and `CrossoverResult`
(classes of integer constants in `Crossovers.py`) follow the same pattern: a class docstring with
the table of values, and an entry in the *Enumerations* section. The `Crossover` named tuple uses
the same template, so that its page shows the table of fields in its docstring and not what
`namedtuple` generates. That table's *Type* column is also where the stub generator finds each
field's type (written as a type field is, though it may use a `:class:` role).

Pure-Python API files (`src/qt-resources/python/api/*.py`) are exec'd into the `pygplates`
module namespace, so every module-level name they define becomes a public attribute of
`pygplates`. Alias imports with a leading underscore (`import itertools as _itertools`).

## Links in Primer prose

These rules are for the prose of the Primer pages (`primer/*.rst`); docstrings keep the conventions
above. A *sub-section* here is the text under one heading, down to the next heading of any level.
The rules apply to every Primer page.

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

A class constant that has an entry of its own on its class's page is linked like any other name,
with `:attr:`: `` :attr:`pygplates.ScalarType.gpml_crustal_thickness` ``, or
`` :attr:`~pygplates.ScalarType.gpml_crustal_thickness` `` in the short form. The constants of the
classes defined in C++ have one (`pygplates.FeatureType.gpml_coastline`,
`pygplates.PropertyName.gpml_reconstruction_plate_id`, `pygplates.Earth.mean_radius_in_kms`,
`pygplates.StrainRate.zero`, `pygplates.PointOnSphere.north_pole`). A name that has no entry of its
own, such as an enumeration value (`pygplates.ResolveTopologyType.line`) or a value of
`CrossoverType` or `CrossoverResult` (which list their values in a table, as an enumeration does),
links to its class with the name as the text:
`` :class:`pygplates.SortPartitioningPlates.by_plate_id <pygplates.SortPartitioningPlates>` ``.
In the short form the text is the last part alone. When unsure, look for the name's entry on its
class's page. A constructor is linked the same way, to `__init__`:
`` :meth:`pygplates.ResolveTopologyParameters() <pygplates.ResolveTopologyParameters.__init__>` ``.

Check the built page after changing links: an unresolved `:class:` or `:meth:` is not a build
error (`nitpicky` is off), it just renders without a link.

## Sample code

Every page under `sample-code/` gets its code from a script beside it, `sample-code/<page>.py` (one
per "Sample code" block, so a page with several sub-examples has `<page>_<slug>.py` files). The
page includes the script through the `sample-code` directive defined in `conf.py.in`: the whole
file for the listing, and named fragments for the "Details" walkthrough:

```
.. sample-code:: pygplates_plate_rotation_hierarchy.py

.. sample-code:: pygplates_plate_rotation_hierarchy.py
   :fragment: load-rotations
```

Fragments are delimited in the script by comment markers, which the directive strips from every
listing (and it dedents a fragment shown on its own):

```
# [fragment: load-rotations]
rotation_model = pygplates.RotationModel('rotations.rot')
# [end: load-rotations]
```

Fragments may nest, since the ends are named. A fragment the script does not contain is a Sphinx
warning, which `-W` turns into a failed build - so renaming a marker cannot leave a page silently
showing nothing. So is a marker that appears twice, or a fragment without its end. Never paste code
into a page's `::` block: the code exists once, in the script. A `::` block may still show a shortened
excerpt, marked with `...` (a long list of coordinates cut down, or a branch reduced to its shape), as
long as every line it does show matches the script.

A fragment named `overview` is not quoted by the script's own page. It is the snippet that the
Overview chapter shows (see *Overview and landing page* below).

The directive is not `literalinclude` with `:start-after:`/`:end-before:` because the whole-script
listing must lose its markers too, which `literalinclude` can only do by hard-coded line numbers.
It is defined in `conf.py.in` rather than in an extension module of its own because
`build_docs.py` builds from a scratch copy of the sources it knows about, and `conf.py.in` is
already one of them.

### Page template

Each page - or each sub-example, on a page with several under a `.. contents::` - has, in order:

- **Data files**: every file the script reads, what it must contain for the script to work (which
  properties, which plate IDs) and where to get such data, normally the GPlates sample data. A
  script that creates its features from scratch has no Data files section.
- **Sample code**: the whole script.
- **Details**: the walkthrough, quoting the script by fragment.
- **Output**, only where the page has one: what the script printed on real geodata, kept as
  captured. It is never the fixtures' output.
- **See also**: a bullet each for Primer, Reference and Sample code. The Primer bullet links the
  Primer sections on the page's own subject: the specific section rather than its page or chapter,
  and one for each subject that the page covers (two or three as a rule), not everything related.
  Where the Primer links a sample page, that page's Primer bullet normally links the section back,
  or a better section on the same subject. Link only to sections that exist: a missing label fails
  the build.

The samples use the model classes (`ReconstructSnapshot`, `PlatePartitioner`, `TopologicalModel`,
...) rather than `reconstruct()` and `partition_into_plates()`. The one page that calls
`partition_into_plates()` - the import page, which partitions once - does so on purpose and says
why.

**Never rename a page.** `sample-code/<page>.rst` is the page's URL, so renaming it breaks every
existing link to it. The index (`pygplates_sample_code.rst`) can be regrouped freely; the pages stay
where they are.

### Testing

The scripts are tested. `pygplates-sample-code-test` (`pygplates/test/sample_code_test.py`) runs
each one in a temporary directory seeded with `pygplates/test/fixtures/`, where the data files the
samples name (`rotations.rot`, `coastlines.gpml`, `static_polygons.gpml`, ...) are small stand-ins:
a few dozen real features cut from the GPlates sample data by
`pygplates/test/fixtures/generate_sample_fixtures.py`, or synthetic geometry. The test asserts that a
script runs; a page's "Output" block stays as captured from real geodata, so it need not match what
the fixtures produce. When a new sample names a data file the fixtures lack, add it there (and to
the generator if it is cut from real data) rather than special-casing the test.

The test lays two more directories over the shared fixtures. `fixtures/sample-code/` holds files for
every sample that must differ from the unit tests' files of the same name: its `topologies.gpml` has
a ridge that diverges and a trench that converges at every time the samples visit, and a deforming
network (with a rigid block in it) that overlays a plate and stretches from 30.5 Ma to present day,
where the unit tests' one has only unclassified sections on plates that do not move. The comments
in the generator say what a sample can rely on there. `fixtures/sample-code/<script>/`
holds files for one script: one whose page reproduces its own input in full
(`create_topological_features` shows its `features.gpml`), or one that needs what the other
samples must not have (`calculate_velocities_of_plate_boundaries` has a `topologies.gpml` whose
trench and ridge move, where the shared one keeps them still so that its plates stay closed for
140 My; `clamp_and_smooth_strain_rates_and_set_rift_parameters_rift` has one that is a rift between
two plates, with a deforming network on each side of its axis).

To run a sample by hand, run it in a copy of the layered fixtures, not in `fixtures/` itself: the
scripts write their output files into the working directory, and pyGPlates writes a
`<name>.gmt.gplates.xml` sidecar beside every `.gmt` file it reads. Neither belongs in the
repository.

After changing a script or a page, build the docs from scratch (`-W` catches a fragment the script
no longer has) and run the test.

The test only checks that each script exits normally, so a script that reads nothing still passes.
pyGPlates loads no features, without an error, from a GPML file with anything before its XML
declaration, even a blank line: a fixture with one made the topology-creation sample build empty
topologies for as long as it was there. When adding a fixture, check that the script actually finds
something in it.

## Overview and landing page

`pygplates_overview.rst` ("What can pyGPlates do?") is the chapter between Getting started and the
Primer. It shows a new user what pyGPlates is used for and where to read on. It explains what a
reader needs in order to follow each snippet and use its result, and leaves the rest to the Primer
section that it links. *Links in Primer prose* applies to its prose.

- **A use case** is a section whose heading says the outcome ("Reconstruct features to a past time
  and export them"). It has one short paragraph (three to five sentences), one snippet, and two
  links: *Read more*, to the Primer section that explains the concept (the section, not just its
  page), and *Example*, to the sample that the snippet comes from.
- **A snippet is a sample fragment**, never a `::` block, so `pygplates-sample-code-test` runs it
  and it cannot drift from the sample. It is the fragment named `overview` of its script:

  ```
  .. sample-code:: sample-code/pygplates_calculate_net_rotation.py
     :fragment: overview
  ```

  The path is relative to the page, which is not in `sample-code/`. The `overview` markers nest
  with the fragments that the sample's own page quotes, and only the Overview uses them, so
  re-cutting a sample's walkthrough does not change the Overview, and moving an `overview` marker
  changes nothing else. Keep a snippet to about ten lines of code, and choose a region that shows
  where its data comes from and what its result is. Where it uses a name that is defined outside it
  (the body of a loop over time, say), the prose says what the name is. The page's introduction
  says that the `import` lines (`pygplates`, `math`) are left out.
- **No numbers.** A sample page's Output comes from real geodata, and the test's fixtures give other
  numbers, so the Overview states no results.
- **The "How do I...?" table** (label `pygplates_overview_how_do_i`) has a row for each task: the
  task, the Primer section, the Reference entry and, where there is one, the sample. It is a
  `list-table`, since its cells hold links that are too long for the columns of a simple table. A
  Reference entry is in the short `~` form, and a method is two links on two lines (a line block):
  its class, then the method, since a short method name does not say whose it is. A row whose other
  cells are empty is a group heading. Give a row to a new sample or Primer section that answers a
  common question. A row's Reference entry is one that its sample calls, and a link to a
  sub-section whose title does not stand alone (such as *With topologies*) names its parent too.

The landing page (`index.rst`) shows the chapters as cards. Each card is a reST `container` with the
class `pygplates-card`, holding the chapter's title as a `:ref:` link (so that Sphinx checks it) and
one sentence. All of them are inside one `container` with the class `pygplates-cards`. The grid is
plain CSS in `_static/theme_overrides.css`, with no Sphinx extension (such as `sphinx-design`) to
install: as many equal columns as fit the content column, and a single column on a narrow screen.
A new chapter needs a card and a toctree entry.

## Common pitfalls page

`pygplates_gotchas.rst` ("Common pitfalls") is the chapter between Sample code and the Reference. It
lists the places where pyGPlates does not do what a user might expect, each with a link to where it
is explained. Its file name is its published address, so the file keeps its name whatever the title
is. *Links in Primer prose* applies to its prose.

- **What earns an entry.** First, code that runs without an error and gives a wrong or surprising
  answer. Then an error whose message does not say what to do. A rule that is merely detailed is not
  a trap. The page is meant to be read through, so it aims for 15 to 25 entries: fewer that are real
  are better than more that are padding.
- **An entry describes the release it is published with**: how that release behaves, whether the
  behaviour is by design, a known limitation, or something that a later release may change.
  Behaviour that is by design, but that a reader could take for a defect, says so, and why (a
  feature has no result outside its valid time because that is what a valid time is for). An entry
  does not predict a later release, since each release series keeps its own documentation, frozen at
  its versioned address (see *Publishing*). When a later release changes the behaviour, the pull
  request that changes it updates or removes the entry. So the issue or plan for such a change names
  the entry's label.
- **A bug that is being fixed is not an entry**: it is reported, not documented. A known limitation
  that stays in the release can be an entry, stated as behaviour.
- **Nor is a problem with the installation.** A problem that comes from how pyGPlates was installed,
  or from the system it runs on, goes in *Troubleshooting* (in `pygplates_getting_started.rst`),
  whenever it shows up. This page is for behaviour that is the same in every installation.
- **An entry** has a label (`pygplates_gotchas_<subject>`), a heading that states the rule (or the
  symptom), a few sentences on what happens and what to do about it, an example where code makes it
  clearer, and a *Read more* line that links the Primer section (or the Reference entry) that
  explains it. The explanation stays there. An entry says only enough to recognise the trap, so that
  the two cannot drift apart.
- **The groups** are the Primer's pages, in the Primer's order.
- **An example is a `::` block**, as in the Primer, and no test runs it. So run each one when you
  write or change it. It must run as shown, given what the page's introduction says of every example
  (the `import` lines and `rotation_model` are left out, and the files are the Primer's example
  files) and anything the entry itself says it uses, such as the variables of an example in the
  Primer. A result is in a comment beside its `print()`: the text that is printed, which may be
  followed by `: ` or ` (` and a remark. Round a number in the code (`round(x, 2)`) unless its value
  is exact and prints the same everywhere (a whole number of degrees, say, or π/2), and don't
  shorten it in the comment.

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
- `'inherited-members': False` — inherited members are deliberately *not* documented on a derived
  class's page. That avoids confusing entries such as `GeometryOnSphere.get_points()` documented
  on `PointOnSphere`. They still appear in the class's summary listing, as references through the
  derived class (`pygplates.PointOnSphere.distance`) that nothing defines, so
  `resolve_inherited_member` in `conf.py.in` (a `missing-reference` handler) resolves them through
  the class's MRO and links each one to the base class's entry (`pygplates.GeometryOnSphere.distance`).
  A role in a docstring that names a member through a derived class resolves the same way.
- `'show-inheritance': True` — show base classes.

Two autosummary templates, in `_templates/autosummary/`, change the defaults: `enum.rst` (selected
by the Enumerations block of `pygplates_reference.rst`, and for `Crossover`; see *What goes in a
docstring and what goes in the Primer* above) leaves out the members an enum inherits from `int`,
and `class.rst` adds the class attributes (see *Class attributes* above).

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
