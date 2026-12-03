.. _pygplates_gotchas:

Common pitfalls
===============

This document lists the places where pyGPlates does not do what you might expect. Most are code that runs without an
error, and answers a different question from the one you meant to ask. All of them are how pyGPlates itself behaves,
in every installation. For a problem that comes from how pyGPlates was installed, or from the system it runs on (such
as an error when importing it), see :ref:`pygplates_getting_started_troubleshooting`.

Each entry has:

* a heading that states the rule,
* a few sentences on what happens, and what to do about it,
* a short example, where code makes it clearer, and
* a *Read more* link to the section of the :ref:`pygplates_primer` (or the entry of the :ref:`pygplates_reference`)
  that explains it.

An entry says only enough to recognise the trap, and leaves the explanation to the section that it links. The entries
are in the order of the Primer's pages, so most of them need the concepts of the page that they belong to.

The examples leave out the ``import`` lines (``import pygplates``, and ``import math`` where one uses ``math``). They
load the :ref:`example files <pygplates_primer_example_files>` of the Primer, and ``rotation_model`` is always
``pygplates.RotationModel('rotations.rot')``. The result of each ``print()`` is in the comment beside it.

.. contents::
   :local:
   :depth: 2


.. _pygplates_gotchas_features:

Features
--------

.. _pygplates_gotchas_missing_property_default:

A convenience method returns a default when the property is missing
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Most of the ``get_...()`` convenience methods of :class:`pygplates.Feature` return a default value for a property that
the feature does not have: plate ID zero from :meth:`~pygplates.Feature.get_reconstruction_plate_id`, an empty string
from :meth:`~pygplates.Feature.get_name`, all of time from :meth:`~pygplates.Feature.get_valid_time`, and present day
from :meth:`~pygplates.Feature.get_geometry_import_time`. So a missing property reads as a value, and a feature with
no plate ID cannot be told from a feature on plate zero. Pass ``None`` as the default to find out whether the property
is there:
::

   feature = pygplates.Feature(pygplates.FeatureType.gpml_volcano)    # A volcano with no properties yet.

   print(feature.get_reconstruction_plate_id())        # 0
   print(feature.get_valid_time())                     # (inf, -inf)
   print(feature.get_reconstruction_plate_id(None))    # None

*Read more:* :ref:`pygplates_primer_feature_convenience_methods`

.. _pygplates_gotchas_more_than_one:

``None`` can mean more than one
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A query for a property, or for a feature, returns one result by default. It returns ``None`` when there is *more than
one* match, as well as when there is none (see :class:`pygplates.PropertyReturn` and
:class:`pygplates.FeatureReturn`). So :meth:`pygplates.Feature.get_geometry` returns ``None`` for a feature that has
two geometries, which reads as a feature that has no geometry. A feature gets a second geometry more easily than you
might think: plate partitioning gives one to a line that leaves a plate and comes back (see
:ref:`pygplates_primer_partition_methods`). A convenience method that has a default returns its default in the same
way, so :meth:`~pygplates.Feature.get_name` returns an empty string for a feature with two names. Where there can be
more than one, ask for them all:
::

   feature = pygplates.Feature(pygplates.FeatureType.gpml_coastline)
   feature.set_geometry([
       pygplates.PolylineOnSphere([(0, 0), (0, 10)]),
       pygplates.PolylineOnSphere([(10, 0), (10, 10)])])

   print(feature.get_geometry())           # None
   print(len(feature.get_geometries()))    # 2

*Read more:* :ref:`pygplates_primer_feature_properties` and :ref:`pygplates_primer_feature_geometry`

.. _pygplates_gotchas_time_order:

A larger time is an earlier time
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Times are in millions of years before present, so they increase into the past. The begin time of a period is therefore
the *larger* of its two times, and a test that is written in the usual order of numbers is false. A period with no
known beginning also has an infinite begin time: :meth:`pygplates.Feature.get_valid_time` returns ``float('inf')`` for
it (and for a feature with no valid time at all), which ``int()`` does not accept (it raises ``OverflowError``). Test
a time with :meth:`~pygplates.Feature.is_valid_at_time`, and limit an infinite time before counting with it:
::

   feature = pygplates.Feature()
   feature.set_valid_time(100, 40)    # Appears at 100 Ma and disappears at 40 Ma.
   begin_time, end_time = feature.get_valid_time()

   print(begin_time <= 50 <= end_time)    # False: 50 Ma is within the period, but the begin time is the larger.
   print(end_time <= 50 <= begin_time)    # True
   print(feature.is_valid_at_time(50))    # True

   feature.set_valid_time(pygplates.GeoTimeInstant.create_distant_past(), 0)
   begin_time, end_time = feature.get_valid_time()

   print(begin_time)                      # inf
   print(int(min(begin_time, 250)))       # 250

*Read more:* :ref:`pygplates_primer_geological_time`

.. _pygplates_gotchas_present_day_geometry:

The geometry of a feature is its present day geometry
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A feature stores where its geometry is **at present day**, and reconstruction moves it back from there. So a position
that belongs to a past time (a point picked from a reconstruction at 50 Ma, say) is taken to be a present day position
if it is stored as it is. It is then reconstructed to the wrong place at every time, with no error. Give the time that
the position belongs to in the *reverse_reconstruct* argument, when you create the feature or set its geometry. For
features that already exist (loaded from a file, say), use :func:`pygplates.reverse_reconstruct`. The plate ID of the
feature must be set before its geometry is reverse reconstructed, which the ``create_...()`` functions of
:class:`pygplates.Feature` take care of.
::

   def position_at_50Ma(feature):
       snapshot = pygplates.ReconstructSnapshot(feature, rotation_model, 50)
       latitude, longitude = snapshot.get_reconstructed_geometries()[0].get_reconstructed_geometry().to_lat_lon()
       return round(latitude, 2), round(longitude, 2)

   # A volcano that is at latitude 10 and longitude 20 at 50 Ma, stored as if that were where it is today.
   wrong = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_volcano,
       pygplates.PointOnSphere(10, 20),
       reconstruction_plate_id=801)

   right = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_volcano,
       pygplates.PointOnSphere(10, 20),
       reconstruction_plate_id=801,
       reverse_reconstruct=(rotation_model, 50))

   print(position_at_50Ma(wrong))    # (15.42, 13.52)
   print(position_at_50Ma(right))    # (10.0, 20.0)

*Read more:* :ref:`pygplates_primer_present_day_geometry`

.. _pygplates_gotchas_clone_feature_id:

A clone has a new feature ID
^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A :class:`pygplates.FeatureCollection` refers to its features, and does not contain them. A collection that is made
from another one shares its features, so changing a feature through one collection changes it in the other. To get
features that can be changed independently, clone them with :meth:`pygplates.Feature.clone` or
:meth:`pygplates.FeatureCollection.clone`.

Each clone gets a **new feature ID**. That is by design: a clone is a new feature, and two features with the same
feature ID would leave a topology unable to tell which of them is its section (it leaves such a section out, see
:ref:`pygplates_gotchas_resolving_topologies`).

So a clone does not take the place of the original where a feature is found by its feature ID, as a topology finds the
sections along its boundary:

* A topology that is given clones of its sections, in place of the originals, does not find them.
* A clone of a topology still refers to the original sections. So cloning a whole collection of topologies and their
  sections gives a copy that resolves nothing on its own, and changing a cloned section does not change the cloned
  topologies.

See :ref:`pygplates_primer_copying_features` for when to clone a feature.
::

   volcanoes = pygplates.FeatureCollection('volcanoes.gpml')
   same_volcanoes = pygplates.FeatureCollection(volcanoes)    # Shares the features of 'volcanoes'.

   same_volcanoes[0].set_name('Changed')
   print(volcanoes[0].get_name())                                    # Changed

   clone = volcanoes[0].clone()
   print(clone.get_feature_id() == volcanoes[0].get_feature_id())    # False

*Read more:* :ref:`pygplates_primer_copying_features`

.. _pygplates_gotchas_file_formats:

Only GPML keeps everything
^^^^^^^^^^^^^^^^^^^^^^^^^^

The format of a file comes from its filename extension, and every format except GPML (``.gpml``, or ``.gpmlz`` for a
smaller file) stores only part of a feature. Saving features in another format, and loading them again, loses the rest
without an error. A subduction zone that is saved to a Shapefile, for example, comes back without its subduction
polarity, and topological features are not written to one at all. Keep your data in GPML, and write the other formats
for other software.
::

   trench = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_subduction_zone,
       pygplates.PolylineOnSphere([(0, 0), (0, 10)]),
       reconstruction_plate_id=801)
   trench.set_enumeration(pygplates.PropertyName.gpml_subduction_polarity, 'Left')

   pygplates.FeatureCollection(trench).write('trench.shp')
   loaded_trench = pygplates.FeatureCollection('trench.shp')[0]

   print(trench.get_enumeration(pygplates.PropertyName.gpml_subduction_polarity))           # Left
   print(loaded_trench.get_enumeration(pygplates.PropertyName.gpml_subduction_polarity))    # None

*Read more:* :ref:`pygplates_primer_file_formats`

.. _pygplates_gotchas_wrong_kind_of_file:

The wrong file is not an error, and an unreadable one may not be
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Wherever pyGPlates accepts features, it accepts any features. The classes that rotate, reconstruct and resolve each
use the features that they can, and ignore the rest. Rotation features have no geometry to reconstruct, and a file of
volcanoes has no rotations, so a :class:`pygplates.ReconstructSnapshot` that is given its two files the wrong way
around has an empty result, and no error. The same goes for a GPML file, a rotation file or a PLATES4 line file whose
contents cannot be read. Features, or lines, that cannot be read are skipped, so such a file with nothing readable in
it loads as an empty :class:`pygplates.FeatureCollection` (a ``.grot`` file as its metadata feature alone). (A file
that cannot be opened raises :class:`pygplates.OpenFileForReadingError`, and so does a Shapefile, GeoJSON, GeoPackage
or OGR GMT file that cannot be read as one. A ``.gpmlz`` file that is not compressed raises
:class:`pygplates.FileFormatNotSupportedError`.) When a result is empty, or nothing moves, check what was loaded:
::

   # The features and the rotations are the wrong way around.
   snapshot = pygplates.ReconstructSnapshot('rotations.rot', 'volcanoes.gpml', 10)
   print(snapshot.get_reconstructed_geometries())               # []

   # How many features a file loaded.
   print(len(pygplates.FeatureCollection('volcanoes.gpml')))    # 4

*Read more:* :ref:`pygplates_primer_features_function_argument` and :meth:`pygplates.FeatureCollection.read`


.. _pygplates_gotchas_geometries:

Geometries
----------

.. _pygplates_gotchas_latitude_longitude:

Latitude comes before longitude
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

PyGPlates gives a position as (latitude, longitude), in that order, everywhere: in the arguments of
:class:`pygplates.PointOnSphere`, in the tuples that are accepted as points, and in what
:meth:`~pygplates.PointOnSphere.to_lat_lon` and the other ``to_lat_lon_...()`` methods return. GeoJSON, Shapely and
most plotting libraries put the longitude (x) first. A pair in the wrong order raises
:class:`pygplates.InvalidLatLonError` only if its first number is not a valid latitude. Otherwise the point is
somewhere else, without an error:
::

   longitude, latitude = 50, 10

   wrong_point = pygplates.PointOnSphere(longitude, latitude)    # No error, since 50 is a valid latitude.
   right_point = pygplates.PointOnSphere(latitude, longitude)

   print(wrong_point.to_lat_lon())    # (50.0, 10.0)
   print(right_point.to_lat_lon())    # (10.0, 50.0)

*Read more:* :ref:`pygplates_primer_unit_sphere`

.. _pygplates_gotchas_radians:

Angles and distances are in radians
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Latitudes and longitudes are in degrees. Every other angle is in radians, and so is every distance, since a distance
over a sphere of radius one is the angle that it subtends. That includes what
:meth:`pygplates.GeometryOnSphere.distance` returns, its distance threshold, a tessellation spacing, and the angle of
a :class:`pygplates.FiniteRotation`. A number in the wrong unit is accepted. A threshold of 100 that was meant as
kilometres is 100 radians, which is further than any two points can be apart, and an angle of 90 that was meant as
degrees is 90 radians. Convert an angle with ``math.radians()``, and a distance with a radius from
:class:`pygplates.Earth`. (The few arguments that take degrees say so in their names, such as *tessellate_degrees* of
:meth:`pygplates.DateLineWrapper.wrap`. One threshold is not in radians: the *threshold_distance_to_boundary* of
:class:`pygplates.ReconstructedGeometryTimeSpan.DefaultDeactivatePoints`, which is in kilometres per million years,
since it is multiplied by the time step.)
::

   point = pygplates.PointOnSphere(0, 0)
   other_point = pygplates.PointOnSphere(0, 90)    # A quarter of the way around the globe.

   print(point.distance(other_point))                                           # 1.5707963267948966
   print(round(point.distance(other_point) * pygplates.Earth.mean_radius_in_kms))    # 10008 (kilometres)

   # Is the other point within 100 km? The first test asks whether it is within 100 radians, and it always is.
   print(point.distance(other_point, 100) is not None)                                         # True
   print(point.distance(other_point, 100 / pygplates.Earth.mean_radius_in_kms) is not None)    # False

   # A rotation of 90 degrees about the North pole.
   wrong_rotation = pygplates.FiniteRotation(pygplates.PointOnSphere.north_pole, 90)
   right_rotation = pygplates.FiniteRotation(pygplates.PointOnSphere.north_pole, math.radians(90))

   print(round((wrong_rotation * point).to_lat_lon()[1], 2))    # 116.62 (the longitude that the point is rotated to)
   print(round((right_rotation * point).to_lat_lon()[1], 2))    # 90.0

*Read more:* :ref:`pygplates_primer_unit_sphere` and :ref:`pygplates_primer_distances`

.. _pygplates_gotchas_polygon_outline:

``in`` and ``distance()`` do not look inside a polygon
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A :class:`pygplates.PolygonOnSphere` behaves as a sequence of points. So ``point in polygon`` tests whether the point
is one of the *vertices* of the polygon, as it would for a ``list``. And :meth:`pygplates.GeometryOnSphere.distance`
measures to the *outline* of a polygon by default, so a point that is inside a polygon is some distance from it, and
not zero. Use :meth:`~pygplates.PolygonOnSphere.is_point_in_polygon` to test whether a point is inside, and the
*geometry_is_solid* and *other_geometry_is_solid* arguments of ``distance()`` to count the interior as part of the
polygon. A distance of zero is a result, but Python treats it as false, so test a distance that was given a threshold
with ``is not None``.
::

   polygon = pygplates.PolygonOnSphere([(0, 0), (0, 10), (10, 10), (10, 0)])
   inside_point = pygplates.PointOnSphere(5, 5)

   print(inside_point in polygon)                      # False: it is not a vertex.
   print(polygon.is_point_in_polygon(inside_point))    # True

   print(round(inside_point.distance(polygon), 4))                        # 0.0869
   print(inside_point.distance(polygon, other_geometry_is_solid=True))    # 0.0

*Read more:* :ref:`pygplates_primer_polygons` and :ref:`pygplates_primer_distances`

.. _pygplates_gotchas_great_circle_arcs:

The edges of a polygon are great circle arcs
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Each segment of a polyline or polygon is the shortest path over the sphere between its two points, which is not a
straight line in latitude and longitude. So four corners do not make a box of latitudes and longitudes. An edge
between two points at the same latitude (away from the equator) bows towards the pole, and the longer the edge, the
further it bows. A test, an area or a partition that uses such a "box" answers for a different region. Give an edge
that is meant to follow a line of latitude many points along that line.
(:meth:`pygplates.PolygonOnSphere.to_tessellated` is no help here, since the points that it adds are on the great
circle arcs.)
::

   # A "box" from latitude 40 to 60 and from longitude 0 to 90, from its four corners.
   box = pygplates.PolygonOnSphere([(40, 0), (40, 90), (60, 90), (60, 0)])

   print(box.is_point_in_polygon((62, 45)))    # True: inside, although it is north of latitude 60.
   print(box.is_point_in_polygon((42, 45)))    # False: outside, although it is north of latitude 40.

   # The same box, with a point at every degree of longitude along its edges at latitudes 40 and 60.
   longitudes = range(0, 91)
   box = pygplates.PolygonOnSphere(
       [(40, longitude) for longitude in longitudes] + [(60, longitude) for longitude in reversed(longitudes)])

   print(box.is_point_in_polygon((62, 45)))    # False
   print(box.is_point_in_polygon((42, 45)))    # True

*Read more:* :ref:`pygplates_primer_great_circle_arcs`


.. _pygplates_gotchas_rotations:

Rotations
---------

.. _pygplates_gotchas_rotation_order:

Rotations compose from right to left
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

In ``R2 * R1`` the rotation ``R1`` is applied first, and the order matters, since rotations do not commute. Plate
motions are composed by two rules, which run in opposite directions. Along a series of *times*, the rotation that
happens first goes on the right: the rotation to 20 Ma is the stage rotation from 10 Ma to 20 Ma, times the rotation
to 10 Ma. Along a *plate circuit*, the plate that is nearer to the anchor plate goes on the left: the rotation of
plate 801 is the rotation of its fixed plate (802), times the rotation of plate 801 relative to plate 802. And a plate
circuit can only be put together from *total* rotations (from present day), never from stage rotations.
:meth:`pygplates.RotationModel.get_rotation` does all of this, so compose rotations yourself only where it cannot.
::

   # Times: from present day to 20 Ma, by way of 10 Ma.
   print(rotation_model.get_rotation(20, 801) ==
       rotation_model.get_rotation(20, 801, from_time=10) * rotation_model.get_rotation(10, 801))    # True

   # Plates: from the anchor plate to plate 801, by way of plate 802 (at 10 Ma).
   anchor_to_802_rotation = rotation_model.get_rotation(10, 802)
   plate_802_to_801_rotation = rotation_model.get_rotation(10, 801, fixed_plate_id=802)

   print(rotation_model.get_rotation(10, 801) == anchor_to_802_rotation * plate_802_to_801_rotation)    # True
   print(rotation_model.get_rotation(10, 801) == plate_802_to_801_rotation * anchor_to_802_rotation)    # False

*Read more:* :ref:`pygplates_primer_composing_finite_rotations`, :ref:`pygplates_primer_plate_circuit_paths` and
:ref:`pygplates_primer_stage_rotation_plate_circuit`

.. _pygplates_gotchas_get_rotation_arguments:

The third argument of ``get_rotation()`` is a time
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

The arguments of :meth:`pygplates.RotationModel.get_rotation` are the time to rotate *to*, the moving plate, the time
to rotate *from*, and only then the fixed plate. So a fixed plate that is passed third is taken as a time, without an
error: ``get_rotation(10, 801, 802)`` is the stage rotation of plate 801 from 802 Ma to 10 Ma, and with no rotations
at 802 Ma that is the identity rotation. A fixed plate whose ID is also a time within the rotations is harder to spot:
``get_rotation(10, 801, 101)`` is a stage rotation from 101 Ma, and it looks plausible. And since the time to rotate
*to* comes first, a stage rotation with its two times the wrong way around is the reverse of the motion. Pass
*from_time* and *fixed_plate_id* by name:
::

   wrong_rotation = rotation_model.get_rotation(10, 801, 802)
   right_rotation = rotation_model.get_rotation(10, 801, fixed_plate_id=802)

   print(wrong_rotation.represents_identity_rotation())    # True
   print(right_rotation.represents_identity_rotation())    # False

   # The motion from 11 Ma to 10 Ma is the inverse of the motion from 10 Ma to 11 Ma.
   print(rotation_model.get_rotation(10, 801, from_time=11) ==
       rotation_model.get_rotation(11, 801, from_time=10).get_inverse())    # True

*Read more:* :ref:`pygplates_primer_four_kinds_of_rotation`

.. _pygplates_gotchas_fixed_plate_anchor_plate:

A fixed plate is not an anchor plate
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

The *fixed_plate_id* and *anchor_plate_id* arguments of :meth:`pygplates.RotationModel.get_rotation` both ask for the
motion of one plate relative to another, and they usually give the same rotation. They differ in how it is found. The
plate hierarchy is always built from the anchor plate, and a rotation relative to a *fixed* plate is put together from
the rotations of the two plates relative to the anchor plate. Where either plate is not joined to the anchor plate at
that time, the result is the identity rotation, even if the two plates are joined to each other. Anchoring the
hierarchy at the plate that the rotation is relative to avoids that:
::

   # In 'rotations.rot', plates 801 and 291 are joined to each other at 200 Ma, but not to plate zero.
   print(rotation_model.get_rotation(200, 801, fixed_plate_id=291).represents_identity_rotation())     # True
   print(rotation_model.get_rotation(200, 801, anchor_plate_id=291).represents_identity_rotation())    # False

   # At 10 Ma both are joined to plate zero, and the two arguments give the same rotation.
   print(rotation_model.get_rotation(10, 801, fixed_plate_id=291) ==
       rotation_model.get_rotation(10, 801, anchor_plate_id=291))    # True

*Read more:* :ref:`pygplates_primer_plates_missing_from_tree`

.. _pygplates_gotchas_missing_rotation:

A plate with no rotation is not moved
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A :class:`pygplates.RotationModel` returns the identity rotation for a plate that it has no rotation for, and a
reconstruction uses it without an error. That is by design: where there is no rotation to give, and an error is not
wanted, the identity rotation is the most obvious choice. The identity rotation is returned for a plate ID that is not
in the rotation files (one that was mistyped, say), and for any plate at a time when the rotation files do not join it
to the anchor plate: a time in the future, or one older than the oldest pole of the plate, or of a plate that it moves
relative to. A feature on such a plate is reconstructed to exactly where it is at present day, and past the oldest of
those poles its velocity is zero. The jump back to present day is usually easy to see when a reconstruction is viewed
through time (in GPlates, say), although it can be small. So a feature that has not moved, a feature that jumps back
to its present day position at old times, or a band of zero velocities, usually means that the rotations have run out.
Pass ``use_identity_for_missing_plate_ids=False`` to :meth:`~pygplates.RotationModel.get_rotation` to get ``None`` in
place of the identity rotation, and so find out where there is none. To extend the oldest rotation sequence of each
plate back to the distant past, so that no plate jumps back at older times, create the rotation model with
``extend_total_reconstruction_poles_to_distant_past=True`` (see :ref:`pygplates_primer_reconstruction_trees`).
::

   # There is no plate 99999.
   print(rotation_model.get_rotation(10, 99999).represents_identity_rotation())               # True
   print(rotation_model.get_rotation(10, 99999, use_identity_for_missing_plate_ids=False))    # None

   # In 'rotations.rot' the rotations of plate 701 go back to 141 Ma.
   site = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_unclassified_feature,
       pygplates.PointOnSphere(0, 20),
       reconstruction_plate_id=701)

   def position_at(reconstruction_time):
       snapshot = pygplates.ReconstructSnapshot(site, rotation_model, reconstruction_time)
       latitude, longitude = snapshot.get_reconstructed_geometries()[0].get_reconstructed_geometry().to_lat_lon()
       return round(latitude, 2), round(longitude, 2)

   print(position_at(141))    # (-16.65, 12.92)
   print(position_at(142))    # (0.0, 20.0): where it is at present day.

*Read more:* :ref:`pygplates_primer_plates_missing_from_tree`, :ref:`pygplates_primer_what_reconstruction_does` and
:ref:`pygplates_primer_velocity_time_interval`

.. _pygplates_gotchas_models_and_changed_features:

A model does not follow changes to its features
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A :class:`pygplates.RotationModel` reads its rotation features when it is created. Changing a pole afterwards does not
change the rotations that it returns, and nothing says so. A :class:`pygplates.ReconstructModel` and a
:class:`pygplates.TopologicalModel` do not copy their features, but they keep what they have already worked out from
them. So after a feature changes, a snapshot at a time that was asked for before still shows the feature as it was. A
snapshot at a new time shows the change in a ``ReconstructModel``, but may not in a ``TopologicalModel``, and neither
shows a change to its rotation features. In each case, create a new model after changing features.
::

   rotation_features = pygplates.FeatureCollection('rotations.rot')
   old_rotation_model = pygplates.RotationModel(rotation_features)
   old_rotation = old_rotation_model.get_rotation(10, 801)

   # Change every pole of plate 801.
   for rotation_feature in rotation_features:
       fixed_plate_id, moving_plate_id, rotation_sequence = rotation_feature.get_total_reconstruction_pole()
       if moving_plate_id == 801:
           for time_sample in rotation_sequence.get_time_samples():
               time_sample.get_value().set_finite_rotation(pygplates.FiniteRotation((0, 0), math.radians(45)))

   new_rotation_model = pygplates.RotationModel(rotation_features)

   print(old_rotation_model.get_rotation(10, 801) == old_rotation)    # True: it still has the old poles.
   print(new_rotation_model.get_rotation(10, 801) == old_rotation)    # False

*Read more:* :ref:`pygplates_primer_adjusting_a_pole`, :ref:`pygplates_primer_reconstruct_model` and
:ref:`pygplates_primer_topological_model`


.. _pygplates_gotchas_reconstruction:

Reconstruction
--------------

.. _pygplates_gotchas_snapshot_results:

A snapshot does not return one result for each feature
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

The list that :meth:`pygplates.ReconstructSnapshot.get_reconstructed_geometries` returns cannot be matched to the
features by position:

* A feature that does not exist at the reconstruction time has no result. That is intended, and so it is not an error:
  it is what the valid time of a feature is for (see :meth:`pygplates.Feature.get_valid_time`).
* A feature with two geometries has two results.
* A motion path or a flowline has no result unless its type is asked for. So a file of flowlines reconstructs to an
  empty list by default, and exports nothing.

Ask each result for its feature, with :meth:`pygplates.ReconstructedFeatureGeometry.get_feature`, or use
:meth:`~pygplates.ReconstructSnapshot.get_reconstructed_features`, which groups the results by feature. Resolved
topologies are alike in this: a resolved topological *line* is not in the list that
:meth:`pygplates.TopologicalSnapshot.get_resolved_topologies` returns unless it is asked for.
::

   volcanoes = pygplates.FeatureCollection('volcanoes.gpml')    # Four volcanoes, that appear at 40, 30, 20 and 10 Ma.

   snapshot = pygplates.ReconstructSnapshot(volcanoes, rotation_model, 25)
   print(len(volcanoes), len(snapshot.get_reconstructed_geometries()))    # 4 2

   flowline_snapshot = pygplates.ReconstructSnapshot('flowline.gpml', rotation_model, 10)
   print(len(flowline_snapshot.get_reconstructed_geometries()))                                      # 0
   print(len(flowline_snapshot.get_reconstructed_geometries(pygplates.ReconstructType.flowline)))    # 1

*Read more:* :ref:`pygplates_primer_what_reconstruction_does`,
:ref:`pygplates_primer_reconstructed_feature_geometries` and :ref:`pygplates_primer_reconstruct_types`

.. _pygplates_gotchas_reconstruction_method:

Left and right plate IDs do not make a ridge spread
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A mid-ocean ridge is reconstructed with half-stage rotations between its left and right plates only if its
*reconstruction method* says so. Its feature type does not decide that, and neither do its two plate IDs. Without a
reconstruction method the ridge is reconstructed by its reconstruction plate ID, like any other feature. If it has
none either, as a ridge with a left and a right plate usually has not, then it is on plate zero, which stays still
(unless another plate is the anchor plate). Pass a half-stage reconstruction method to
:meth:`pygplates.Feature.create_tectonic_section`, or set one with
:meth:`~pygplates.Feature.set_reconstruction_method`:
::

   def create_ridge(reconstruction_method=None):
       return pygplates.Feature.create_tectonic_section(
           pygplates.FeatureType.gpml_mid_ocean_ridge,
           pygplates.PolylineOnSphere([(-30, -15), (-35, -14), (-40, -16)]),
           left_plate=201,
           right_plate=701,
           reconstruction_method=reconstruction_method)

   def first_point_at_50Ma(feature):
       snapshot = pygplates.ReconstructSnapshot(feature, rotation_model, 50)
       latitude, longitude = snapshot.get_reconstructed_geometries()[0].get_reconstructed_geometry()[0].to_lat_lon()
       return round(latitude, 2), round(longitude, 2)

   print(first_point_at_50Ma(create_ridge()))                               # (-30.0, -15.0): it has not moved.
   print(first_point_at_50Ma(create_ridge('HalfStageRotationVersion3')))    # (-34.33, -12.84)

*Read more:* :ref:`pygplates_primer_what_reconstruction_does`

.. _pygplates_gotchas_exported_files:

An exported file holds reconstructed positions
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A file that is written by :meth:`pygplates.ReconstructSnapshot.export_reconstructed_geometries` holds the geometries
where they were at the reconstruction time, and so does one that is written by :func:`pygplates.reconstruct`, or by an
export of resolved topologies. Such a file is for plotting, and for other software. Loaded back into pyGPlates it
gives features, with their plate IDs, whose geometries are taken to be at present day (see
:ref:`pygplates_gotchas_present_day_geometry`), so reconstructing them moves them a second time. To save features,
write a :class:`pygplates.FeatureCollection`.
::

   volcano = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_volcano,
       pygplates.PointOnSphere(10, 20),
       reconstruction_plate_id=801)

   def positions_at_50Ma(features):
       snapshot = pygplates.ReconstructSnapshot(features, rotation_model, 50)
       return [tuple(round(coordinate, 2) for coordinate in reconstructed.get_reconstructed_geometry().to_lat_lon())
               for reconstructed in snapshot.get_reconstructed_geometries()]

   pygplates.ReconstructSnapshot(volcano, rotation_model, 50).export_reconstructed_geometries('volcano_50Ma.shp')

   print(positions_at_50Ma(volcano))               # [(15.42, 13.52)]
   print(positions_at_50Ma('volcano_50Ma.shp'))    # [(22.78, 9.42)]: moved twice.

*Read more:* :ref:`pygplates_primer_exporting_reconstructed_geometries`


.. _pygplates_gotchas_plate_partitioning:

Plate partitioning
------------------

.. _pygplates_gotchas_partitioned_features:

Partitioning returns new features, and some of them are unpartitioned
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

:meth:`pygplates.PlatePartitioner.partition_features` and :func:`pygplates.partition_into_plates` never modify the
features that they are given. They return new features, with new feature IDs. So a script that ignores what is
returned, and saves the features that it passed in, saves them without their new plate IDs. The list that is returned
also holds the features, and the pieces of features, that are outside every partitioning plate. The properties that
partitioning copies from a plate (those of the *properties_to_copy* argument, which is only the reconstruction plate
ID by default) are not copied to these unpartitioned features. So each **keeps the plate ID that it came with**, and
goes on moving with that plate. Ask for them separately, and decide what plate ID they should have:
::

   plate = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_closed_continental_boundary,
       pygplates.PolygonOnSphere([(-10, 0), (-10, 20), (10, 20), (10, 0)]),
       reconstruction_plate_id=801)
   plate_partitioner = pygplates.PlatePartitioner(plate, rotation_model)

   # Two samples that came with plate ID 999. The first is inside the plate, and the second is outside it.
   samples = [
       pygplates.Feature.create_reconstructable_feature(
           pygplates.FeatureType.gpml_unclassified_feature,
           pygplates.PointOnSphere(0, longitude),
           reconstruction_plate_id=999)
       for longitude in (10, 50)]

   partitioned_samples = plate_partitioner.partition_features(samples)

   print([sample.get_reconstruction_plate_id() for sample in samples])                # [999, 999]
   print([sample.get_reconstruction_plate_id() for sample in partitioned_samples])    # [801, 999]

   partitioned_samples, unpartitioned_samples = plate_partitioner.partition_features(
       samples,
       partition_return=pygplates.PartitionReturn.separate_partitioned_and_unpartitioned)

   print(len(partitioned_samples), len(unpartitioned_samples))                        # 1 1

*Read more:* :ref:`pygplates_primer_partition_features`, :ref:`pygplates_primer_partition_methods` and
:ref:`pygplates_primer_partition_return`

.. _pygplates_gotchas_partition_past_time:

A partitioner at a past time expects positions at that time
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Partitioning at a past time is for geometries that are *at that time*, such as points that were taken from a
reconstruction at that time. A :class:`pygplates.PlatePartitioner` that is created with a past reconstruction time has
its plates where they were at that time, and takes every geometry that it is given to be at that time too. So it does
not reconstruct the geometry first, and it reverse reconstructs each partitioned feature from that time to present
day. Present day data that is partitioned at a past time is therefore tested against plates that have moved away from
it, so it can be assigned the wrong plate. It is also moved, by the reverse reconstruction, and there is no error.
Partition present day data at present day, which is the default.
::

   west = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_closed_continental_boundary,
       pygplates.PolygonOnSphere([(-10, 0), (-10, 20), (10, 20), (10, 0)]),
       reconstruction_plate_id=801)
   east = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_closed_continental_boundary,
       pygplates.PolygonOnSphere([(-10, 20), (-10, 40), (10, 40), (10, 20)]),
       reconstruction_plate_id=701)

   # A sample that is at latitude -8 and longitude 18 at present day, where it is inside 'west'.
   sample = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_unclassified_feature,
       pygplates.PointOnSphere(-8, 18))

   def partition_sample(reconstruction_time):
       plate_partitioner = pygplates.PlatePartitioner([west, east], rotation_model, reconstruction_time)
       partitioned_sample, = plate_partitioner.partition_features(sample)
       latitude, longitude = partitioned_sample.get_geometry().to_lat_lon()
       return partitioned_sample.get_reconstruction_plate_id(), round(latitude, 2), round(longitude, 2)

   print(partition_sample(0))     # (801, -8.0, 18.0)
   print(partition_sample(30))    # (701, -3.62, 22.17): the wrong plate, and no longer where the sample is.

*Read more:* :ref:`pygplates_primer_partition_past_time`


.. _pygplates_gotchas_velocities:

Velocities
----------

.. _pygplates_gotchas_velocity_points:

``calculate_velocities()`` needs reconstructed points
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A velocity belongs to a position, and :func:`pygplates.calculate_velocities` calculates it at whatever positions it is
given. A stage rotation from 101 Ma to 100 Ma describes motion in the positions of 100 Ma, so give it the
*reconstructed* points. Give it the present day points of a feature and there is no error, only the velocity of
another place on the plate: where the point is at present day, and not where it was at 100 Ma. The same goes for
converting a velocity to North and East with :class:`pygplates.LocalCartesian`: use the point that the velocity was
calculated at. A method that finds the stage rotation itself, such as
:meth:`pygplates.ReconstructedFeatureGeometry.get_reconstructed_geometry_point_velocities`, cannot get this wrong.
::

   site = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_unclassified_feature,
       pygplates.PointOnSphere(-25, 135),
       reconstruction_plate_id=801)

   reconstructed_site = pygplates.ReconstructSnapshot(site, rotation_model, 100).get_reconstructed_geometries()[0]
   stage_rotation = rotation_model.get_rotation(100, 801, from_time=101)

   wrong_velocity = pygplates.calculate_velocities(
       [site.get_geometry()], stage_rotation, 1)[0]
   right_velocity = pygplates.calculate_velocities(
       [reconstructed_site.get_reconstructed_geometry()], stage_rotation, 1)[0]
   method_velocity = reconstructed_site.get_reconstructed_geometry_point_velocities()[0]

   print(round(wrong_velocity.get_magnitude(), 2))     # 42.45 (kilometres per million years)
   print(round(right_velocity.get_magnitude(), 2))     # 59.17
   print(round(method_velocity.get_magnitude(), 2))    # 59.17

*Read more:* :ref:`pygplates_primer_reconstructed_feature_velocities` and :ref:`pygplates_primer_reading_a_velocity`


.. _pygplates_gotchas_topologies:

Topologies
----------

.. _pygplates_gotchas_resolving_topologies:

Resolving topologies reports no problems
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A topological feature holds no coordinates. It names the features along its boundary (its sections) by their feature
IDs, and those features must be given to the :class:`pygplates.TopologicalModel`, or the
:class:`pygplates.TopologicalSnapshot`, along with it. A section that cannot be found is left out, and the boundary is
closed with the sections that remain. A section whose feature ID belongs to two of the features is left out too, as it
does when the same file is given twice. If the sections that remain cannot make a polygon, the topology is not
resolved at all. None of this raises an error or prints a warning: the list of resolved topologies is just shorter, or
a plate has another shape. A topology is not resolved outside its valid time either, but that is intended, and not a
problem: it is what a valid time is for. So compare the number of resolved topologies, and their areas, with what you
expect at that time.
::

   features = pygplates.FeatureCollection('topologies.gpml')    # Topologies, and the features of their sections.
   topologies = [feature for feature in features if feature.get_topological_geometry() is not None]

   snapshot = pygplates.TopologicalSnapshot(features, rotation_model, 10)
   print(len(snapshot.get_resolved_topologies()))    # 7

   # The same topologies, without the features of their sections.
   snapshot = pygplates.TopologicalSnapshot(topologies, rotation_model, 10)
   print(len(snapshot.get_resolved_topologies()))    # 0

*Read more:* :ref:`pygplates_primer_topological_features` and :ref:`pygplates_primer_topology_gaps_and_overlaps`

.. _pygplates_gotchas_shared_boundaries:

A shared boundary is listed by both of its plates
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Each resolved plate lists the parts of the sections that make up its own boundary, which are its sub-segments. A
boundary between two plates is therefore listed twice, once by each plate, and adding up the lengths of the trenches
(or the ridges) of every plate counts most of them twice. Add up the *shared* sub-segments instead.
:meth:`pygplates.TopologicalSnapshot.get_resolved_topological_sections` returns each section once, divided into pieces
such that the same plates share the whole of a piece.
::

   snapshot = pygplates.TopologicalSnapshot('topologies.gpml', rotation_model, 10)

   # The length of all the plate boundaries, added up plate by plate...
   length_by_plate = sum(
       sub_segment.get_resolved_geometry().get_arc_length()
       for resolved_topology in snapshot.get_resolved_topologies()
       for sub_segment in resolved_topology.get_boundary_sub_segments())

   # ...and section by section.
   length_by_section = sum(
       shared_sub_segment.get_resolved_geometry().get_arc_length()
       for resolved_section in snapshot.get_resolved_topological_sections()
       for shared_sub_segment in resolved_section.get_shared_sub_segments())

   print(round(length_by_plate * pygplates.Earth.mean_radius_in_kms))      # 76060 (kilometres)
   print(round(length_by_section * pygplates.Earth.mean_radius_in_kms))    # 53547

*Read more:* :ref:`pygplates_primer_shared_sub_segments`


.. _pygplates_gotchas_reconstruction_using_topologies:

Reconstruction using topologies
-------------------------------

.. _pygplates_gotchas_deactivated_points:

The list of points gets shorter as points are deactivated
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

The points that :meth:`pygplates.TopologicalModel.reconstruct_geometry` reconstructs can be deactivated along the way,
by default: a point on oceanic crust when it is subducted, for example. A query of the
:class:`pygplates.ReconstructedGeometryTimeSpan` that it returns, such as
:meth:`~pygplates.ReconstructedGeometryTimeSpan.get_geometry_points`, returns a value for each point that is still
active. So the list gets shorter through time, the index of a point in it changes, and pairing it with the initial
points pairs the wrong points. Once no point is active the query returns ``None``, and not an empty list. Pass
``return_inactive_points=True`` to get an entry for every initial point, in the same order, which is ``None`` for an
inactive point. (The query still returns ``None`` once no point is active.)

In the following, ``points`` and ``reconstructed_geometry_time_span`` are those of the Primer's example in
:ref:`pygplates_primer_using_topological_reconstruction`: six points on a plate that is being subducted, reconstructed
from 20 Ma to present day.
::

   print(len(points))                                                               # 6
   print(len(reconstructed_geometry_time_span.get_geometry_points(10)))             # 4

   reconstructed_points = reconstructed_geometry_time_span.get_geometry_points(10, return_inactive_points=True)
   print([point is not None for point in reconstructed_points])    # [False, False, True, True, True, True]

*Read more:* :ref:`pygplates_primer_reconstructed_geometry_time_span_queries` and
:ref:`pygplates_primer_using_topological_reconstruction_deactivating_points`
