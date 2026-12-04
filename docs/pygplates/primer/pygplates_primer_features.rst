.. _pygplates_primer_features:

Features
--------

This section covers features, their properties, and the feature collections that load and save them.

.. contents::
   :local:
   :depth: 2

.. note:: The following sample codes load, create and query features:

   * :ref:`pygplates_load_and_save_feature_collections`
   * :ref:`pygplates_create_common_feature_types`
   * :ref:`pygplates_query_common_feature_types`
   * :ref:`pygplates_import_geometries_and_assign_plate_ids`


.. _pygplates_primer_what_is_a_feature:

What is a feature
^^^^^^^^^^^^^^^^^

Almost everything that pyGPlates reads from a file, or writes to one, is a *feature*: a coastline, an isochron,
a subduction zone, a topological plate boundary, and even a sequence of rotation poles. A
:class:`pygplates.Feature` models one geological or plate-tectonic object, and consists of:

* a :class:`feature type <pygplates.FeatureType>`, such as ``gpml:Coastline``, that says what kind of object it is,
* a :class:`feature ID <pygplates.FeatureId>` that identifies it uniquely (topologies use these IDs to refer to
  the features that make up their boundaries), and
* a collection of :ref:`properties <pygplates_primer_feature_properties>`, such as a name, a plate ID, a period of
  existence and one or more geometries.

A feature has no fixed set of attributes. Everything it knows is a property, and the feature type only
determines which properties it is *allowed* to have. Those rules are the
`GPlates Geological Information Model <https://www.gplates.org/docs/gpgim/>`_ (GPGIM), which lists every
feature type, the properties of each, and the type of value each property holds. GPlates and pyGPlates share it,
which is why a feature saved by one loads in the other.

The following loads some volcano features and prints what one of them contains:
::

   import pygplates

   volcanoes = pygplates.FeatureCollection('volcanoes.gpml')

   volcano = volcanoes[0]
   print(volcano.get_feature_type())  # gpml:Volcano
   print(volcano.get_feature_id())    # GPlates-d13bba7f-57f5-419d-bbd4-105a8e72e177
   for property in volcano:
       print(property.get_name(), property.get_value())

...and the four properties it prints are ``gml:name``, ``gml:validTime``, ``gpml:reconstructionPlateId`` and
``gpml:position`` (the geometry).


.. _pygplates_primer_feature_collections:

Feature collections
^^^^^^^^^^^^^^^^^^^

A :class:`pygplates.FeatureCollection` is a group of features. Its purpose is to load, or save, those features
in a single operation: a collection corresponds to a file.
::

   coastlines = pygplates.FeatureCollection('coastlines.gpml')   # load
   ...
   coastlines.write('modified_coastlines.gpml')                  # save

A collection can also be created from features that are already in memory, or created empty and then added to:
::

   young_volcanoes = pygplates.FeatureCollection(
       [volcano for volcano in volcanoes if volcano.get_valid_time()[0] < 25])
   young_volcanoes.write('young_volcanoes.gpml')

   old_volcanoes = pygplates.FeatureCollection()
   for volcano in volcanoes:
       if volcano.get_valid_time()[0] >= 25:
           old_volcanoes.add(volcano)

A collection keeps its features in the order in which they were read or added. It can be iterated over, and indexed
(``volcanoes[0]`` above is the first volcano in the file). :meth:`~pygplates.FeatureCollection.add` adds features
after the existing ones (it has no position argument). To find features use :meth:`~pygplates.FeatureCollection.get`
(or a list comprehension, as above) with a feature type, a feature ID, or a function that accepts a feature:
::

   all_volcanoes = volcanoes.get(
       pygplates.FeatureType.gpml_volcano,
       pygplates.FeatureReturn.all)

   volcanoes_on_plate_801 = volcanoes.get(
       lambda feature: feature.get_reconstruction_plate_id() == 801,
       pygplates.FeatureReturn.all)

The default, :class:`pygplates.FeatureReturn.exactly_one <pygplates.FeatureReturn>`, returns ``None`` unless exactly
one feature matches, so it suits a lookup by feature ID.

.. _pygplates_primer_file_formats:

File formats
""""""""""""

The format of a file is determined by its filename extension, both when reading and when writing:

=============================== ======================= ===== ===== ==========================================================
File format                     Filename extension      Read  Write What it stores
=============================== ======================= ===== ===== ==========================================================
GPlates Markup Language (GPML)  .gpml                   Yes   Yes   Everything: all feature types and all properties.
Compressed GPML                 .gpmlz or .gpml.gz      Yes   Yes   The same as GPML, in a smaller file.
GPlates rotation                .grot                   Yes   Yes   Rotation features. Reading also gives one more feature, a
                                                                    ``gpml:FeatureCollectionMetadata`` with the file's metadata.
PLATES4 rotation                .rot                    Yes   Yes   Rotation features only.
PLATES4 line                    .dat or .pla            Yes   Yes   Geometry, feature type, name, plate ID, conjugate plate ID and valid time.
ESRI Shapefile                  .shp                    Yes   Yes   Geometry, and attributes (see below).
GeoJSON                         .geojson or .json       Yes   Yes   Geometry, and attributes (see below).
GeoPackage                      .gpkg                   Yes   Yes   Geometry, and attributes (see below).
OGR GMT                         .gmt                    Yes   Yes   Geometry, and attributes (see below).
GMT xy                          .xy                     No    Yes   Geometry, with a short header, for plotting with GMT.
GMAP Virtual Geomagnetic Poles  .vgp                    Yes   No    Virtual geomagnetic pole features.
GeoSciML                        .gsml                   Yes   No    Features read from a GeoSciML document.
=============================== ======================= ===== ===== ==========================================================

A filename whose extension is not recognised raises :class:`pygplates.FileFormatNotSupportedError`. So does reading a
format that can only be written (``.xy``), or writing one that can only be read (``.vgp`` or ``.gsml``). A file that
cannot be opened raises :class:`pygplates.OpenFileForReadingError` or :class:`pygplates.OpenFileForWritingError`.

**Only GPML stores everything.** Every other format stores the subset of a feature that it has room for, so a
feature that is saved to it and loaded again can come back with fewer properties. For example a description
survives a Shapefile but not a PLATES4 line file, and topological features survive only GPML. A Shapefile, GeoJSON,
GeoPackage or OGR GMT file leaves them out, and writing nothing but topological features to one raises
:class:`pygplates.GPlatesError`. Use GPML (or compressed GPML) for anything you intend to load again with pyGPlates
or GPlates, and the other formats to exchange data with other software.

The Shapefile, GeoJSON, GeoPackage and OGR GMT formats are all written through the same library (OGR) and behave alike:

* The feature type, feature ID and common properties are stored as attributes with fixed names (such as
  ``GPGIM_TYPE``, ``FEATURE_ID``, ``PLATEID1``, ``FROMAGE``, ``TOAGE``, ``NAME`` and ``DESCR``), and are converted
  back when the file is read. The mapping between them is saved beside the file (as ``volcanoes.shp.gplates.xml``, for
  example), so keep the two files together. All attributes, including any the file had that pyGPlates does not
  recognise, are also available from :meth:`pygplates.Feature.get_shapefile_attributes`.
* Writing a feature to one of these formats **also updates the feature in memory**: its
  ``gpml:shapefileAttributes`` property is created, or updated, to match the attributes that were written.
* Each file holds one type of geometry. If the features being written contain more than one type (points and
  polylines, say) then a *directory* is created instead, named after the file, containing a file for each type (such
  as ``volcanoes/volcanoes_point.shp`` and ``volcanoes/volcanoes_polyline.shp``). Load those files individually.
  Points and multi-points count as two types, and go in a ``_point`` and a ``_multi_point`` file. (An OGR GMT file of
  multi-points is the exception when loading: it loads as no features.)

More than one file can be read at once with :meth:`pygplates.FeatureCollection.read`, which returns a list of
feature collections when it is given a list of filenames. A filename can be a string or an ``os.PathLike`` object
(such as a ``pathlib.Path``).

.. _pygplates_primer_features_function_argument:

Passing features to functions
"""""""""""""""""""""""""""""

Wherever a pyGPlates function or class accepts features - for example the rotation features of a
:class:`pygplates.RotationModel`, or the reconstructable features of a :class:`pygplates.ReconstructModel` - the
argument can be any of the following, so there is usually no need to create a feature collection yourself:

* a filename,
* a :class:`pygplates.FeatureCollection`,
* a single :class:`pygplates.Feature`,
* a sequence of features, or
* a sequence of any combination of the above.

::

   rotation_model = pygplates.RotationModel('rotations.rot')

   reconstruct_model = pygplates.ReconstructModel(
       ['coastlines.gpml', volcanoes, extra_feature],
       rotation_model)

Features that are already loaded are *not* copied when they are passed this way. So loading a file once, and passing
the feature collection to several functions, avoids reading the file several times. The few functions that *modify*
the features they are given (such as :func:`pygplates.reverse_reconstruct`) modify them in place and, if they were
given a filename, save the modified features back to that file.

The classes that rotate, reconstruct and resolve features each use the features that they can, and ignore the rest,
without an error: a rotation model ignores features that are not rotation features, a reconstruction ignores rotation
features and topological features, and resolving topologies ignores rotation features. So a file of features and a
rotation file that are passed the wrong way around give an empty result, not an error.


.. _pygplates_primer_feature_properties:

Properties
^^^^^^^^^^

A :class:`pygplates.Property` is a :class:`name <pygplates.PropertyName>` paired with a
:class:`value <pygplates.PropertyValue>`. A property name, like a feature type, is qualified by a namespace:
``gpml:`` for names specific to GPlates, and ``gml:`` for names borrowed from the
`Geography Markup Language <https://www.ogc.org/standards/gml>`_. The common names are attributes of
:class:`pygplates.PropertyName` (and the common feature types are attributes of :class:`pygplates.FeatureType`),
and any other name in the GPGIM can be created from its string:
::

   pygplates.PropertyName.gpml_reconstruction_plate_id          # gpml:reconstructionPlateId
   pygplates.PropertyName.gml_valid_time                        # gml:validTime
   pygplates.PropertyName.create_gpml('subductionZoneAge')      # gpml:subductionZoneAge

Each attribute is named after the GPGIM name: the namespace, then the name with each capital letter replaced by an
underscore and its lower case letter. The GPGIM page of a
property (for example `gpml:reconstructionPlateId <https://www.gplates.org/docs/gpgim/#gpml:reconstructionPlateId>`_)
lists the type of its value and how many times it may occur in a feature.

The value is an instance of one of the classes derived from :class:`pygplates.PropertyValue`, such as
:class:`pygplates.GpmlPlateId` for a plate ID, :class:`pygplates.XsString` for a string,
:class:`pygplates.GmlTimePeriod` for a period of time and :class:`pygplates.GmlPoint` for a point geometry. The
*Reference* lists them all, grouped by what they hold.

The generic methods of :class:`pygplates.Feature` work with any property:

* :meth:`~pygplates.Feature.add` adds a property (or several), after the existing properties (a feature keeps its
  properties in order).
* :meth:`~pygplates.Feature.set` replaces all properties of a name. It is the same as removing, then adding, except
  that the new properties take the places of the old ones.
* :meth:`~pygplates.Feature.remove` removes properties by name, by instance, or by a function that accepts a property.
* :meth:`~pygplates.Feature.get` returns the properties matching a name (or function), and
  :meth:`~pygplates.Feature.get_value` returns their *values*, which is usually what is wanted.

::

   feature = pygplates.Feature(pygplates.FeatureType.gpml_subduction_zone)
   feature.add(
       pygplates.PropertyName.gpml_reconstruction_plate_id,
       pygplates.GpmlPlateId(801))
   feature.add(
       pygplates.PropertyName.gml_name,
       [pygplates.XsString('Tonga'), pygplates.XsString('Tonga-Kermadec')])

   plate_id = feature.get_value(pygplates.PropertyName.gpml_reconstruction_plate_id).get_plate_id()
   names = [name.get_string() for name in
       feature.get_value(pygplates.PropertyName.gml_name, property_return=pygplates.PropertyReturn.all)]

Because a name can occur more than once (``gml:name`` above), every query takes a
:class:`pygplates.PropertyReturn` argument, which works the same way as
:class:`pygplates.FeatureReturn` does for a feature collection. The default,
:class:`exactly_one <pygplates.PropertyReturn>`, returns ``None`` both when there is no match and when there is more
than one. So test the result before using it, even for a property that the GPGIM says occurs exactly once: a feature
loaded from a file need not follow the GPGIM (see below).

.. _pygplates_primer_information_model:

Checking against the information model
""""""""""""""""""""""""""""""""""""""

When a property is added or set, it is checked against the GPGIM, and
:class:`pygplates.InformationModelError` is raised if:

* the property name is not in the GPGIM, or is not one that the feature's type allows,
* the value is not of a type that the property name allows, or
* the feature would end up with more properties of that name than are allowed.

::

   volcano = pygplates.Feature(pygplates.FeatureType.gpml_volcano)

   # All three raise InformationModelError...
   volcano.add(pygplates.PropertyName.gpml_left_plate, pygplates.GpmlPlateId(801))  # Not in a volcano.
   volcano.add(pygplates.PropertyName.gml_name, pygplates.GpmlPlateId(801))         # Not a string.
   volcano.add(pygplates.PropertyName.create_gpml('myProperty'), pygplates.XsString('mine'))  # Not in the GPGIM.

This catches mistakes early, since a property with the wrong name or type is otherwise silently ignored by
whatever reads the feature later. A feature of type ``gpml:UnclassifiedFeature`` (the default type of
:meth:`pygplates.Feature() <pygplates.Feature.__init__>`) accepts every property in the GPGIM, which is convenient
for data that does not fit a specific feature type.

The check can be turned off, by passing :class:`pygplates.VerifyInformationModel.no <pygplates.VerifyInformationModel>`
to any method that adds or sets a property, in order to store a property that is outside the GPGIM:
::

   volcano.add(
       pygplates.PropertyName.create_gpml('myProperty'),
       pygplates.XsString('mine'),
       pygplates.VerifyInformationModel.no)

.. note:: Such a property is saved to a GPML file, but nothing in GPlates or pyGPlates acts on it. And when the file
   is loaded again, a property whose name is not in the GPGIM comes back as an opaque
   :class:`pygplates.PropertyValue`, whose content cannot be queried (it can only be saved again).

   Loading a file does not enforce the GPGIM, and raises no error when a feature breaks its rules. So a loaded
   feature can contain properties that :meth:`~pygplates.Feature.add` would have rejected, and can lack properties
   that its feature type requires. Where a GPML file has more properties of one name than the GPGIM allows, all of
   them come back as opaque ``PropertyValue`` objects.

.. _pygplates_primer_feature_convenience_methods:

Convenience methods
"""""""""""""""""""

Working with property names and values directly is verbose, so :class:`pygplates.Feature` also has a pair of
``get_...()`` and ``set_...()`` methods for each of the properties that are common to many feature types. These
accept and return ordinary Python values, and hide the property value classes:

=================================================================== ============================================================
Convenience methods                                                 Property
=================================================================== ============================================================
:meth:`~pygplates.Feature.get_name`                                 ``gml:name`` (one or more)
:meth:`~pygplates.Feature.get_description`                          ``gml:description``
:meth:`~pygplates.Feature.get_valid_time`                           ``gml:validTime``
:meth:`~pygplates.Feature.get_reconstruction_plate_id`              ``gpml:reconstructionPlateId``
:meth:`~pygplates.Feature.get_conjugate_plate_id`                   ``gpml:conjugatePlateId`` (one or more)
:meth:`~pygplates.Feature.get_left_plate`                           ``gpml:leftPlate``
:meth:`~pygplates.Feature.get_right_plate`                          ``gpml:rightPlate``
:meth:`~pygplates.Feature.get_relative_plate`                       ``gpml:relativePlate``
:meth:`~pygplates.Feature.get_times`                                ``gpml:times``
:meth:`~pygplates.Feature.get_reconstruction_method`                ``gpml:reconstructionMethod``
:meth:`~pygplates.Feature.get_geometry_import_time`                 ``gpml:geometryImportTime``
:meth:`~pygplates.Feature.get_total_reconstruction_pole`            ``gpml:fixedReferenceFrame``, ``gpml:movingReferenceFrame`` and ``gpml:totalReconstructionPole``
:meth:`~pygplates.Feature.get_geometry`                             the geometry properties (see :ref:`pygplates_primer_feature_geometry`)
:meth:`~pygplates.Feature.get_topological_geometry`                 the topological geometry properties
:meth:`~pygplates.Feature.get_shapefile_attribute`                  ``gpml:shapefileAttributes``
=================================================================== ============================================================

For example, these two lines do the same thing:
::

   plate_id = feature.get_value(pygplates.PropertyName.gpml_reconstruction_plate_id).get_plate_id()
   plate_id = feature.get_reconstruction_plate_id()

...except when the property is missing. The first line then fails (``None`` has no ``get_plate_id()``), whereas a
convenience method returns a *default* value that means "not specified": plate ID zero, an empty name, a valid time
of all time, a geometry import time of present day. That default is usually what the rest of pyGPlates assumes
for a feature without that property, so code using the convenience methods tends to need no special cases. To find
out whether the property is actually there, ask for a default of ``None`` (the few convenience methods that have no
*default* argument, such as ``get_geometry()`` and ``get_times()``, already
return ``None`` when the property is missing):
::

   plate_id = feature.get_reconstruction_plate_id(None)
   if plate_id is None:
       print('Feature has no reconstruction plate ID.')

For a property that has no convenience method of its own, there are convenience methods for its *type* of value:
:meth:`~pygplates.Feature.get_string`, :meth:`~pygplates.Feature.get_double`, :meth:`~pygplates.Feature.get_integer`,
:meth:`~pygplates.Feature.get_boolean` and :meth:`~pygplates.Feature.get_enumeration` (each with a ``set_...()``).
An enumeration is a string restricted to the values that the GPGIM lists for that property:
::

   feature.set_enumeration(pygplates.PropertyName.gpml_subduction_polarity, 'Left')
   feature.set_double(pygplates.PropertyName.create_gpml('subductionZoneAge'), 12.5)

Anything else needs :meth:`~pygplates.Feature.get_value` and the property value classes.

.. _pygplates_primer_feature_geometry:

Geometry
""""""""

A geometry is stored in a property like anything else, and most feature types allow geometry properties of several
names. A coastline, for example, allows both ``gpml:centerLineOf`` and ``gpml:unclassifiedGeometry``. One of them is
the *default geometry property* of the feature type (:meth:`pygplates.FeatureType.get_default_geometry_property_name`),
and it is the one that :meth:`pygplates.Feature.set_geometry` and :meth:`~pygplates.Feature.get_geometry` use unless
they are given a property name:
::

   print(pygplates.FeatureType.gpml_coastline.get_default_geometry_property_name())  # gpml:centerLineOf
   print(pygplates.FeatureType.gpml_volcano.get_default_geometry_property_name())    # gpml:position

So the same two methods work for every feature type, without knowing what its geometry property is called. When no
property name is given, and the feature has no geometry in its default property, ``get_geometry()`` falls back to
the geometry in its other properties. :meth:`~pygplates.Feature.get_geometries` returns a list, for a feature with
more than one default geometry, and :meth:`~pygplates.Feature.get_all_geometries` returns the geometries of every
geometry property.

A geometry can also carry scalar values, one per point (velocities, or crustal thicknesses, say). For a polygon that
is one for each point of every ring, interior rings included. The two together are a *coverage*, which
``set_geometry()`` accepts in place of a geometry, and which
``get_geometry()`` returns when asked for :class:`pygplates.CoverageReturn.geometry_and_scalars
<pygplates.CoverageReturn>`.

The information model also restricts the *type* of geometry. A volcano's ``gpml:position`` must be a point, so
setting a polyline on a volcano raises :class:`pygplates.InformationModelError`.

.. warning:: The geometry stored in a feature is always its **present day** geometry, even for a feature that does
   not exist at present day. See :ref:`pygplates_primer_present_day_geometry`.


.. _pygplates_primer_creating_features:

Creating features
^^^^^^^^^^^^^^^^^

A feature can be built up from an empty one, with one call per property:
::

   coastline = pygplates.Feature(pygplates.FeatureType.gpml_coastline)
   coastline.set_geometry(pygplates.PolylineOnSphere([(-70, 40), (-68, 60), (-67, 80)]))
   coastline.set_name('East Antarctica')
   coastline.set_valid_time(600, pygplates.GeoTimeInstant.create_distant_future())
   coastline.set_reconstruction_plate_id(802)

...or in a single call to one of the ``create_...()`` functions of :class:`pygplates.Feature`, each of which suits
a family of feature types and accepts the properties that the family has in common:

========================================================================= ==========================================================
Function                                                                  Creates
========================================================================= ==========================================================
:meth:`~pygplates.Feature.create_reconstructable_feature`                 Any feature that is reconstructed by plate ID: coastlines,
                                                                          isochrons, volcanoes, basins, and most other types.
:meth:`~pygplates.Feature.create_tectonic_section`                        Mid-ocean ridges, subduction zones, transforms and other
                                                                          features that lie between a left and a right plate.
:meth:`~pygplates.Feature.create_flowline`                                A flowline.
:meth:`~pygplates.Feature.create_motion_path`                             A motion path.
:meth:`~pygplates.Feature.create_total_reconstruction_sequence`           A rotation feature: the rotation poles of one moving plate
                                                                          relative to one fixed plate.
:meth:`~pygplates.Feature.create_topological_feature`                     A topological line, or a topological plate boundary.
:meth:`~pygplates.Feature.create_topological_network_feature`             A topological (deforming) network.
========================================================================= ==========================================================

::

   coastline = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_coastline,
       pygplates.PolylineOnSphere([(-70, 40), (-68, 60), (-67, 80)]),
       name='East Antarctica',
       valid_time=(600, pygplates.GeoTimeInstant.create_distant_future()),
       reconstruction_plate_id=802)

The functions that accept a feature type raise :class:`pygplates.InformationModelError` if the GPGIM does not
list it as one of that family (the others create a single feature type). A mid-ocean ridge, for example, is both a
tectonic section and a reconstructable feature, so either function creates one, but only
``create_tectonic_section()`` has arguments for its left and right plates. Properties that a
function has no argument for can be passed in its *other_properties* argument, or added afterwards.

Either way, nothing checks that a feature is *complete*. Adding a property is checked against the GPGIM (see
:ref:`pygplates_primer_information_model`), but only for what is added: a property that is not allowed, a value of
the wrong type, or one property too many. A missing property is never reported, and removing a property is not
checked. And the GPGIM requires very few properties: even the geometry is optional for most feature types. So a
feature built up one call at a time can be saved, or used, before it has what it needs. A volcano with no geometry,
for example, saves to a file and loads again without an error, but has nothing to reconstruct. The ``create_...()``
functions guard against that, since the geometry (or, for a rotation feature, the poles) is one of their required
arguments.


.. _pygplates_primer_geological_time:

Geological time
^^^^^^^^^^^^^^^

Times are in millions of years before present (Ma). So **positive times are in the past**, zero is present day,
and a *larger* time is an *earlier* time. Everywhere that pyGPlates accepts a time, it accepts a ``float`` or an
``int`` (including the NumPy scalar types, such as ``numpy.float64`` and ``numpy.int32``), or a
:class:`pygplates.GeoTimeInstant`. And wherever it returns one, it returns a ``float``.

A period of time is a begin time and an end time, where the begin time is the earlier (hence *larger*) of the two.
The period that a feature exists for is its valid time:
::

   feature.set_valid_time(100, 40)   # Appears at 100 Ma and disappears at 40 Ma.

   begin_time, end_time = feature.get_valid_time()
   feature.is_valid_at_time(50)      # True
   feature.is_valid_at_time(150)     # False

Swapping them, as in ``feature.set_valid_time(40, 100)``, raises
:class:`pygplates.GmlTimePeriodBeginTimeLaterThanEndTimeError`.

Most features have no known beginning, or still exist today, and for them a period is open-ended. The *distant past*
is a time earlier than all others and the *distant future* is later than all others. They are created with
:meth:`~pygplates.GeoTimeInstant.create_distant_past` and :meth:`~pygplates.GeoTimeInstant.create_distant_future`, and
are returned as ``float('inf')`` and ``float('-inf')``:
::

   feature.set_valid_time(
       pygplates.GeoTimeInstant.create_distant_past(),
       pygplates.GeoTimeInstant.create_distant_future())
   print(feature.get_valid_time())   # (inf, -inf)

They can also be passed as ``float('inf')`` and ``float('-inf')``, but the two functions make the intent clearer.

A feature with no valid time property is also valid for all time. Note that a feature whose valid time ends at
present day (``0``) is not valid at any time in the future, which matters only if you reconstruct to negative times.

``GeoTimeInstant`` exists for comparing times. Its comparison operators treat two times as equal when
they differ by less than a tiny tolerance, which a ``float`` comparison does not, and it can be compared directly
with a ``float``:
::

   pygplates.GeoTimeInstant(20) > pygplates.GeoTimeInstant(10)   # True: 20 Ma is further in the past.
   pygplates.GeoTimeInstant(10) == 10.0 + 1e-12                  # True
   pygplates.GeoTimeInstant(float('inf')).is_distant_past()      # True

The tolerance is also why a ``GeoTimeInstant`` is not hashable: it cannot be a key of a ``dict``, or a member of a
``set``. Use the ``float`` returned by :meth:`~pygplates.GeoTimeInstant.get_value` for that.


.. _pygplates_primer_time_dependent_properties:

Time-dependent properties
^^^^^^^^^^^^^^^^^^^^^^^^^

The GPGIM declares some properties to be *time-dependent*: their value can change over geological time. The value of
such a property is not stored directly. It is stored inside one of three *time-dependent wrappers*, which are
themselves property values:

* :class:`pygplates.GpmlConstantValue` - a single value, for all time.
* :class:`pygplates.GpmlIrregularSampling` - a list of :class:`time samples <pygplates.GpmlTimeSample>`, each a value
  at a time. The value between two samples is interpolated.
* :class:`pygplates.GpmlPiecewiseAggregation` - a list of :class:`time windows <pygplates.GpmlTimeWindow>`, each a
  value over a period of time.

In practice nearly every time-dependent property is a constant value. Reconstruction plate IDs, and most geometry
properties (such as ``gpml:centerLineOf``), are declared time-dependent and are wrapped in a
``GpmlConstantValue``. Other properties are not time-dependent at all, and hold their value directly:
names, valid times, and some geometry properties (such as the ``gpml:position`` of a volcano). The important
exception is the total reconstruction pole of a rotation feature, which is a ``GpmlIrregularSampling``
of :class:`finite rotations <pygplates.GpmlFiniteRotation>` (one time sample per line of a rotation file).

The wrappers mostly stay out of the way, because pyGPlates unwraps and wraps for you:

* :meth:`pygplates.Feature.get_value` and :meth:`pygplates.Property.get_value` accept a *time* (default present day)
  and return the value *at that time*, never a wrapper.
* :meth:`~pygplates.Feature.add` and :meth:`~pygplates.Feature.set` wrap a value in a
  ``GpmlConstantValue`` if the GPGIM says the property is time-dependent. (Creating a
  :class:`pygplates.Property` directly does not. Let the feature create its properties.)
* The :ref:`convenience methods <pygplates_primer_feature_convenience_methods>` do both.

::

   property = feature.set(
       pygplates.PropertyName.gpml_reconstruction_plate_id,
       pygplates.GpmlPlateId(801))

   print(type(property.get_value()).__name__)                   # GpmlPlateId
   print(type(property.get_time_dependent_value()).__name__)    # GpmlConstantValue

:meth:`~pygplates.Property.get_time_dependent_value` returns the wrapper itself, which is needed in order to look at
all the time samples or time windows, rather than the value at one time. For example, to print the times of the
rotation poles of each moving plate in a rotation file:
::

   for rotation_feature in pygplates.FeatureCollection('rotations.rot'):
       fixed_plate_id, moving_plate_id, pole_samples = rotation_feature.get_total_reconstruction_pole()
       pole_times = [sample.get_time() for sample in pole_samples.get_enabled_time_samples()]
       print(moving_plate_id, 'relative to', fixed_plate_id, 'at times', pole_times)

And to interpolate the pole of one of them (the last, here) at 10 Ma:
::

   pole_at_10Ma = pole_samples.get_value(10)
   if pole_at_10Ma:   # None if the time samples do not span 10 Ma.
       print(pole_at_10Ma.get_finite_rotation())

.. note:: To *query* rotations use a :class:`pygplates.RotationModel`, which combines the poles of all plates (see
   :ref:`pygplates_primer_rotations`). Going through the time samples is only needed to inspect, or modify, the
   contents of a rotation file (as in the sample code :ref:`pygplates_modify_reconstruction_pole`).

Support for values that really do change with time is limited to what plate reconstructions need:

* A value is extracted at a *time* only from within the range of times covered by the time samples, or time windows.
  Outside that range the result is ``None``. Only the enabled time samples count, and an irregular sampling with one
  of them covers just the time of that sample: it gives the value there, and ``None`` at any other time.
* Only :class:`pygplates.GpmlFiniteRotation` and :class:`pygplates.XsDouble` values can be interpolated. An irregular
  sampling of any other type of value always extracts as ``None``.
* A geometry is always extracted at present day. :meth:`~pygplates.Feature.get_geometry` looks inside a
  ``GpmlConstantValue``, and inside the time window of a ``GpmlPiecewiseAggregation``
  that contains present day, but not inside a ``GpmlIrregularSampling``. How a geometry changes with
  time is determined by reconstructing it, not by storing it.
* The wrapper must be the one the GPGIM expects. Adding a ``GpmlPiecewiseAggregation`` of plate IDs as
  a ``gpml:reconstructionPlateId``, for example, raises :class:`pygplates.InformationModelError`. And nothing in
  pyGPlates reconstructs a feature using a plate ID that changes with time.


.. _pygplates_primer_present_day_geometry:

Present day geometry and reverse reconstruction
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

**A feature stores its geometry at present day**, in present day coordinates. Reconstructing a feature to a past time
rotates that present day geometry *back* to where it was. This applies even to a feature that does not exist at
present day. An isochron (a line of ocean floor that formed at the same time) that was subducted at 40 Ma still stores
where it *would be* today, had it survived, and its valid time is what stops it appearing after 40 Ma.

This matters as soon as you create features from positions that are *not* present day positions: a ridge digitised
from a reconstruction at 50 Ma, a paleomagnetic sample site, a point generated on a plate at the time it formed. If
such a position is stored as it is, pyGPlates will treat it as a present day position, and reconstruct it to the
wrong place at every time, without any error. The position must first be *reverse reconstructed* from the time it
belongs to, forward to present day, so that reconstructing it back to that time recovers it. In this sense a feature
is not complete until its geometry is present day geometry.

There are two ways to do that. The first is the *reverse_reconstruct* argument, which takes a tuple of a rotation
model and the time that the geometry belongs to (and optionally an anchor plate ID, see
:ref:`pygplates_primer_reconstruction_anchor_plate`). It is accepted by
:meth:`pygplates.Feature.set_geometry` and by the functions that :ref:`create features <pygplates_primer_creating_features>`
with a geometry:
::

   rotation_model = pygplates.RotationModel('rotations.rot')

   # A volcano that is at latitude 10 and longitude 20 at 50 Ma.
   volcano = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_volcano,
       pygplates.PointOnSphere(10, 20),
       valid_time=(100, 0),
       reconstruction_plate_id=801,
       reverse_reconstruct=(rotation_model, 50))

   print(volcano.get_geometry().to_lat_lon())   # The present day position: no longer (10, 20).

The sample code :ref:`pygplates_create_conjugate_isochrons_from_ridge` creates isochrons in this way, from
mid-ocean ridges that it first reconstructs to the time of each isochron.

The second is :func:`pygplates.reverse_reconstruct`, which does the same to features that already exist (any
:ref:`features argument <pygplates_primer_features_function_argument>`, including a filename, in which case the file
is rewritten):
::

   volcano = pygplates.Feature(pygplates.FeatureType.gpml_volcano)
   volcano.set_reconstruction_plate_id(801)
   volcano.set_geometry(pygplates.PointOnSphere(10, 20))

   pygplates.reverse_reconstruct(volcano, rotation_model, 50)

.. warning:: Reverse reconstruction uses the properties of the feature to decide *how* to reconstruct it: the
   reconstruction plate ID, or the left and right plate IDs and reconstruction method of a mid-ocean ridge. So those
   properties must be set **before** the geometry is reverse reconstructed. The following is wrong, and raises no
   error. The geometry is reverse reconstructed using plate ID zero (there is no plate ID yet), which does not
   move it (or moves it as plate zero moves, if the anchor plate is not plate zero):
   ::

      volcano = pygplates.Feature(pygplates.FeatureType.gpml_volcano)
      volcano.set_geometry(pygplates.PointOnSphere(10, 20), reverse_reconstruct=(rotation_model, 50))
      volcano.set_reconstruction_plate_id(801)   # Too late.

   The functions that create features, such as :meth:`~pygplates.Feature.create_reconstructable_feature`, set their
   properties in the right order.

Reverse reconstructing also sets the *geometry import time* of the feature
(:meth:`~pygplates.Feature.get_geometry_import_time`) to the time that the geometry was reverse reconstructed from,
for every type of feature that can have that property.
Rigidly reconstructing a feature by its plate ID does not depend on it. But a mid-ocean ridge that uses the
``HalfStageRotationVersion3`` reconstruction method (see :ref:`pygplates_primer_what_reconstruction_does`) spreads
from its geometry import time, and so does a flowline (see :ref:`pygplates_primer_flowlines`). The geometry of
either is only recovered correctly if that is the time it was digitised at. This is the usual way to create a
mid-ocean ridge, since it is much easier to say where a ridge was when it was active than where it would be today:
::

   time_of_appearance = 55.9
   time_of_disappearance = 48
   mid_ocean_ridge = pygplates.Feature.create_tectonic_section(
       pygplates.FeatureType.gpml_mid_ocean_ridge,
       pygplates.PolylineOnSphere([(-30, -15), (-35, -14), (-40, -16)]),   # At 55.9 Ma.
       name='SOUTH ATLANTIC, SOUTH AMERICA-AFRICA',
       valid_time=(time_of_appearance, time_of_disappearance),
       left_plate=201,
       right_plate=701,
       reconstruction_method='HalfStageRotationVersion3',
       reverse_reconstruct=(rotation_model, time_of_appearance))


.. _pygplates_primer_copying_features:

Copying and comparing features
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A Python variable refers to a feature. It does not contain one. So adding a feature to a second collection, or
creating a collection from another one, shares the features rather than copying them:
::

   shallow_copy = pygplates.FeatureCollection(volcanoes)

   shallow_copy.add(coastline)                         # Does not affect 'volcanoes'.
   shallow_copy[0].set_reconstruction_plate_id(701)    # Also changes the first feature in 'volcanoes'.

:meth:`pygplates.Feature.clone` and :meth:`pygplates.FeatureCollection.clone` make independent copies, with all their
properties. Each cloned feature gets a **new feature ID**, because two features with the same ID confuse anything that
looks features up by ID, which is how a topology finds the features that make up its boundary. So clone a feature to
derive a new one from it, not to make a backup of a feature that a topology refers to. To make a copy that keeps the
feature ID, which is what a backup needs, `pickle <https://docs.python.org/3/library/pickle.html>`_ the feature (or
save it to a GPML file) and load it again. A clone of a topology refers to the same sections as the topology, by their
feature IDs. So a topology that is given clones of its sections, in place of the originals, does not find them, and
cloning a whole collection of topologies and their sections gives a copy that resolves nothing on its own. Because a
feature ID should be unique, there is rarely a need to pass a *feature_id* argument when creating a feature: leave it
out, and a unique ID is generated.

Two features compare equal only if they are the *same* feature. A feature does not equal its clone, even though all
their properties are equal. (So ``==`` is the identity test for features, and ``is`` cannot be used for it: each
time a feature is fetched, from a collection for example, a new Python object refers to it, so
``volcanoes[0] is volcanoes[0]`` is ``False`` while ``volcanoes[0] == volcanoes[0]`` is ``True``.) Properties and
property values, on the other hand, compare by value (and cannot be keys of a ``dict``), while
:class:`pygplates.FeatureType`, :class:`pygplates.PropertyName` and :class:`pygplates.FeatureId` compare by value
*and* can be keys. For example, to count the features of each type in a collection:
::

   num_features_of_type = {}
   for feature in volcanoes:
       feature_type = feature.get_feature_type()
       num_features_of_type[feature_type] = num_features_of_type.get(feature_type, 0) + 1
