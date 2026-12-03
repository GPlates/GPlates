.. _pygplates_primer_reconstruction:

Reconstruction
--------------

This section covers reconstructing features to past geological times: regular features, motion paths and flowlines.

.. contents::
   :local:
   :depth: 2

.. note:: The following sample codes reconstruct features:

   * :ref:`pygplates_reconstruct_regular_features`
   * :ref:`pygplates_reconstruct_motion_path_features`
   * :ref:`pygplates_reconstruct_flowline_features`

.. seealso:: :ref:`pygplates_primer_topologies` for features whose geometry is *topological*: plate boundaries and
   deforming networks that are assembled from other features at each time. They are *resolved* rather than
   reconstructed, and the classes on this page ignore them. And
   :ref:`pygplates_primer_reconstruction_using_topologies` for reconstructing points with those plates and networks,
   in place of plate IDs.


.. _pygplates_primer_what_reconstruction_does:

What reconstruction does
^^^^^^^^^^^^^^^^^^^^^^^^

To reconstruct a feature to a past time is to move its **present day** geometry to where it was at that time. The
geometry is rotated, rigidly, by the rotation of the feature's plate at that time. Reconstructing a volcano on plate
801 to 50 Ma is therefore the same as asking the rotation model where plate 801 was at 50 Ma, and rotating the
volcano's position by the answer:
::

   import pygplates

   rotation_model = pygplates.RotationModel('rotations.rot')

   volcano = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_volcano,
       pygplates.PointOnSphere(10, 20),
       reconstruction_plate_id=801)

   snapshot = pygplates.ReconstructSnapshot(volcano, rotation_model, 50)
   for reconstructed_volcano in snapshot.get_reconstructed_geometries():
       print(reconstructed_volcano.get_reconstructed_geometry().to_lat_lon())    # (15.42..., 13.52...)

   # The same position, from the rotation of plate 801 at 50 Ma.
   rotation = rotation_model.get_rotation(50, 801)
   print((rotation * pygplates.PointOnSphere(10, 20)).to_lat_lon())             # (15.42..., 13.52...)

Reconstruction adds to that the bookkeeping for a whole set of features: which plate each is on, whether each exists
at that time, and how each kind of feature is reconstructed. It reads three things from a feature.

**Its geometry, which must be present day geometry.** See :ref:`pygplates_primer_present_day_geometry`. A feature can
have more than one geometry, and each is reconstructed.

**Its reconstruction plate ID**, which says which plate carries it (:meth:`pygplates.Feature.get_reconstruction_plate_id`).
A feature without one is on plate zero, so it stays still only while the anchor plate is plate zero (see
:ref:`pygplates_primer_reconstruction_anchor_plate`). No error is raised for a plate ID that the rotation model does
not have: the feature is simply not moved, whatever the anchor plate. So a feature that has not moved when you
expected it to usually has a missing, or mistyped, plate ID.

**Its valid time**, the period it exists for (:meth:`~pygplates.Feature.get_valid_time`). A feature is only
reconstructed to times within its valid time, both ends included. At any other time it does not exist, so it produces
**no result**. That is what a valid time is for, and so it is not an error. A feature without a valid time exists for
all time. So the *number* of reconstructed geometries changes with the reconstruction time:
::

   volcanoes = pygplates.FeatureCollection('volcanoes.gpml')    # Four volcanoes, that appear at 40, 30, 20 and 10 Ma.

   for reconstruction_time in (0, 15, 25, 35, 45):
       snapshot = pygplates.ReconstructSnapshot(volcanoes, rotation_model, reconstruction_time)
       print(reconstruction_time, len(snapshot.get_reconstructed_geometries()))
   # 0 4
   # 15 3
   # 25 2
   # 35 1
   # 45 0

Most features are reconstructed by their plate ID, as above. A feature can ask to be reconstructed differently with
its reconstruction method (:meth:`~pygplates.Feature.get_reconstruction_method`). A mid-ocean ridge usually does. It
sits between two plates, so it is given a half-stage reconstruction method, and left and right plate IDs instead of a
reconstruction plate ID, and is then reconstructed using *half* the stage rotation between those two plates. (It is
the reconstruction method that decides this, not the feature type. A mid-ocean ridge that only has a reconstruction
plate ID is reconstructed by that plate ID, like anything else.) :ref:`Motion paths <pygplates_primer_motion_paths>` and
:ref:`flowlines <pygplates_primer_flowlines>` are different again. All of them are reconstructed by the same classes.

.. _pygplates_primer_reconstruction_anchor_plate:

The anchor plate
""""""""""""""""

Every reconstruction is relative to an *anchor plate*, which is the plate that does not move (see
:ref:`pygplates_primer_plate_reconstruction_hierarchy`). It defaults to the default anchor plate of the rotation model,
which is usually plate zero. Reconstructing relative to another plate shows the motion as seen from that plate:
::

   for anchor_plate_id in (0, 801, 701):
       snapshot = pygplates.ReconstructSnapshot(volcano, rotation_model, 50, anchor_plate_id)
       reconstructed_volcano = snapshot.get_reconstructed_geometries()[0]
       print(anchor_plate_id, reconstructed_volcano.get_reconstructed_geometry().to_lat_lon())
   # 0 (15.42..., 13.52...)
   # 801 (10.0, 20.0)          The volcano is on plate 801, so relative to plate 801 it does not move.
   # 701 (23.34..., 18.96...)


.. _pygplates_primer_reconstruct_model:

Reconstruct models and snapshots
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A :class:`pygplates.ReconstructSnapshot` is a set of features reconstructed to **one** time. A
:class:`pygplates.ReconstructModel` is a set of features and a rotation model, from which snapshots are requested at
**any** time:
::

   reconstruct_model = pygplates.ReconstructModel(volcanoes, rotation_model)

   for reconstruction_time in range(0, 41, 10):
       snapshot = reconstruct_model.reconstruct_snapshot(reconstruction_time)
       print(reconstruction_time, len(snapshot.get_reconstructed_geometries()))

Use a model to reconstruct the same features to more than one time. The features, and the rotation model, are
loaded once. The model also keeps the snapshots it has created, so asking for the same time again is free. (It
keeps all of them by default. The *reconstruct_snapshot_cache_size* argument limits that, which saves memory when
stepping through many times.) Create a snapshot directly, as in the previous section, when only one time is needed.

Both accept features, and a rotation model, in any of the forms described in
:ref:`pygplates_primer_features_function_argument`, so filenames work for both:
::

   reconstruct_model = pygplates.ReconstructModel('volcanoes.gpml', 'rotations.rot')

A few things follow from a model being created once and then queried:

* The anchor plate is fixed when the model (or snapshot) is created. To reconstruct relative to another plate, create
  another model. Avoid creating more models than you need, since each holds its features and caches its snapshots.
* Do not modify the features while a model is using them. The model does not copy them. A snapshot that was already
  cached still shows the features as they were, while a snapshot at a time the model has not seen yet shows the
  change. Rather than reason about which is which, create a new model after modifying features.
* Topological features are ignored, so it is safe to pass a whole dataset. Resolve them with a
  :class:`pygplates.TopologicalModel`.

.. _pygplates_primer_reconstructed_feature_geometries:

Reconstructed feature geometries
""""""""""""""""""""""""""""""""

A snapshot returns a list of :class:`pygplates.ReconstructedFeatureGeometry`, each of which ties a reconstructed
geometry back to where it came from. (Use that, rather than the position in the list, to match a result to its
feature, since a feature can produce none, or more than one. The list is in the order of the features. The one
exception is a list of more than one :ref:`type <pygplates_primer_reconstruct_types>`, which gives all of one type
before the next, each in the order of the features, unless *same_order_as_reconstructable_features* is ``True``.)
::

   snapshot = reconstruct_model.reconstruct_snapshot(10)

   for reconstructed_feature_geometry in snapshot.get_reconstructed_geometries():
       feature = reconstructed_feature_geometry.get_feature()
       reconstructed_geometry = reconstructed_feature_geometry.get_reconstructed_geometry()
       present_day_geometry = reconstructed_feature_geometry.get_present_day_geometry()

       print(feature.get_reconstruction_plate_id(), reconstructed_geometry.to_lat_lon())

There is one for each *geometry*, not one for each feature. A feature that has two geometries produces two, each of
which also knows which property of the feature it came from
(:meth:`~pygplates.ReconstructedFeatureGeometry.get_property`). When that matters,
:meth:`pygplates.ReconstructSnapshot.get_reconstructed_features` returns them grouped by feature instead:
::

   for feature, reconstructed_feature_geometries in snapshot.get_reconstructed_features():
       print(feature.get_reconstruction_plate_id(), len(reconstructed_feature_geometries))

A reconstructed feature geometry can also return the velocity of each of its points. For a feature that is
reconstructed by its plate ID, that is the velocity of its plate at that point and time
(:meth:`~pygplates.ReconstructedFeatureGeometry.get_reconstructed_geometry_point_velocities`, see
:ref:`pygplates_primer_reconstructed_feature_velocities`). And a snapshot can find
which reconstructed polygon contains each of a set of points, which is how points are assigned to plates using static
polygons (:meth:`~pygplates.ReconstructSnapshot.get_point_locations`).

.. _pygplates_primer_reconstruct_types:

Types of reconstructed geometry
"""""""""""""""""""""""""""""""

Regular features, motion paths and flowlines produce three different types of result, so a snapshot returns only one
type unless asked for more. :class:`pygplates.ReconstructType` selects them, and the default is regular features:

====================================================== ==========================================
Reconstruct type                                       Returns
====================================================== ==========================================
:class:`feature_geometry <pygplates.ReconstructType>`  :class:`pygplates.ReconstructedFeatureGeometry`
:class:`motion_path <pygplates.ReconstructType>`       :class:`pygplates.ReconstructedMotionPath`
:class:`flowline <pygplates.ReconstructType>`          :class:`pygplates.ReconstructedFlowline`
====================================================== ==========================================

So a motion path or flowline feature is **not** in the list returned by a plain
:meth:`pygplates.ReconstructSnapshot.get_reconstructed_geometries`. That is the usual reason for getting an empty list
from a file of flowlines. The types can be combined with ``|`` when querying a snapshot (but not when exporting, which
writes one type to a file):
::

   reconstructed_motion_paths = snapshot.get_reconstructed_geometries(pygplates.ReconstructType.motion_path)

   everything = snapshot.get_reconstructed_geometries(
       pygplates.ReconstructType.feature_geometry |
       pygplates.ReconstructType.motion_path |
       pygplates.ReconstructType.flowline)


.. _pygplates_primer_motion_paths:

Motion paths
^^^^^^^^^^^^

A motion path traces where a point on one plate has been, *as seen from another plate*. The trail that a hotspot
leaves on a plate, for example, is the motion path of the hotspot (a point that is fixed to the mantle reference
frame) as seen from that plate. A motion path feature
(:meth:`pygplates.Feature.create_motion_path`) has:

* a *seed point* (or several, as a multi-point), in present day coordinates,
* a *reconstruction plate ID*: the plate that the seed point is on,
* a *relative plate ID*: the plate that the motion is seen from, and
* a list of *times* at which the path has a point.

::

   motion_path_feature = pygplates.Feature.create_motion_path(
       pygplates.MultiPointOnSphere([(-20, 120), (-25, 125)]),    # Two seed points.
       [0, 10, 20, 30, 40],
       valid_time=(40, 0),
       relative_plate=701,
       reconstruction_plate_id=801)

   snapshot = pygplates.ReconstructSnapshot(motion_path_feature, rotation_model, 0)

   for reconstructed_motion_path in snapshot.get_reconstructed_geometries(pygplates.ReconstructType.motion_path):
       seed_point = reconstructed_motion_path.get_reconstructed_seed_point()
       motion_path = reconstructed_motion_path.get_motion_path()
       print(seed_point.to_lat_lon(), [point.to_lat_lon() for point in motion_path])

There is **one reconstructed motion path for each seed point**, so the feature above produces two. Each
motion path (:meth:`pygplates.ReconstructedMotionPath.get_motion_path`) is a polyline that starts at the oldest time
and ends at the reconstructed seed point. Its points are those of the feature's times that are *older* than the
reconstruction time, followed by the reconstruction time itself. So the same feature reconstructed to 20 Ma gives a
path of three points (40, 30 and 20 Ma) rather than five, and reconstructed to 15 Ma gives four (40, 30, 20 and
15 Ma). That holds from the youngest of the feature's times onwards, which is why the times above start at 0. At a
reconstruction time *younger* than all of the feature's times, the path has a point for each of those times and none
for the reconstruction time, so it does not reach the reconstructed seed point.
::

   for reconstruction_time in (0, 15, 20, 40):
       snapshot = pygplates.ReconstructSnapshot(motion_path_feature, rotation_model, reconstruction_time)
       reconstructed_motion_paths = snapshot.get_reconstructed_geometries(pygplates.ReconstructType.motion_path)
       print(reconstruction_time, [len(path.get_motion_path()) for path in reconstructed_motion_paths])
   # 0 [5, 5]
   # 15 [4, 4]
   # 20 [3, 3]
   # 40 []

A path needs at least two points, so there is no reconstructed motion path at the oldest of the feature's times (40 Ma
here), or at any older time. And, like any feature, a motion path produces nothing outside its valid time, so its
valid time should begin at the oldest of its times, or earlier.


.. _pygplates_primer_flowlines:

Flowlines
^^^^^^^^^

A flowline traces the ocean floor that has spread from a point on a mid-ocean ridge. Crust created at that point
moves away on both sides, so a flowline has two halves: one on the *left plate* and one on the *right plate*. A
flowline feature (:meth:`pygplates.Feature.create_flowline`) has a seed point (or several) **on the ridge**, the left
and right plate IDs, a list of times, and a *geometry import time*, which is the time at which the seed point is on
the ridge. It has no reconstruction plate ID, because a ridge is not fixed to either plate: it is reconstructed with
half-stage rotations, like a mid-ocean ridge.
::

   flowline_features = pygplates.FeatureCollection('flowline.gpml')

   snapshot = pygplates.ReconstructSnapshot(flowline_features, rotation_model, 0)

   for reconstructed_flowline in snapshot.get_reconstructed_geometries(pygplates.ReconstructType.flowline):
       seed_point = reconstructed_flowline.get_reconstructed_seed_point()
       left_flowline = reconstructed_flowline.get_left_flowline()
       right_flowline = reconstructed_flowline.get_right_flowline()

As with motion paths there is one :class:`pygplates.ReconstructedFlowline` for each seed point. Its two halves run the
other way around to a motion path: each **starts at the reconstructed seed point** and its following points are
progressively older, since the oldest crust is the furthest from the ridge. Its points are the reconstruction time
followed by those of the feature's times that are older, and there is likewise no flowline at the oldest of the
feature's times, or at any older time. At a reconstruction time *younger* than all of the feature's times, each half
has a point for each of those times and none for the reconstruction time, so it starts at the youngest of them and
not at the reconstructed seed point. A flowline drawn over a grid of ocean floor age should follow the fracture
zones, which makes flowlines a check on the rotations between the two plates.

Like a mid-ocean ridge that uses the ``HalfStageRotationVersion3`` reconstruction method, the seed point spreads from
where it is at the geometry import time (:meth:`~pygplates.Feature.get_geometry_import_time`). ``create_flowline``
sets that time to the youngest of the times, which suits a seed point that is on the ridge at present day and times
that start at 0. To give the seed point at a past time instead, pass that time in the *reverse_reconstruct* argument
(see :ref:`pygplates_primer_present_day_geometry`), which sets the geometry import time to it:
::

   flowline_feature = pygplates.Feature.create_flowline(
       pygplates.PointOnSphere(-35, -14),                    # On the ridge at 20 Ma.
       [0, 10, 20, 30, 40],
       valid_time=(40, 0),
       left_plate=201,
       right_plate=701,
       reverse_reconstruct=(rotation_model, 20))

   print(flowline_feature.get_geometry_import_time())        # 20.0

   snapshot = pygplates.ReconstructSnapshot(flowline_feature, rotation_model, 20)
   reconstructed_flowline = snapshot.get_reconstructed_geometries(pygplates.ReconstructType.flowline)[0]
   seed_point = reconstructed_flowline.get_reconstructed_seed_point()
   print(seed_point == pygplates.PointOnSphere(-35, -14))    # True
   print(len(reconstructed_flowline.get_left_flowline()))    # 3 (20, 30 and 40 Ma)

The feature still stores a present day position, as every feature does: the left plate carries the seed point there
from the geometry import time. So here ``flowline_feature.get_geometry()`` is not where the ridge is today.
Reconstruct the flowline to present day for that.

The times decide where each half has a point, and they need not start at present day: the spreading starts at the
geometry import time, whatever the times are. A flowline that has no geometry import time, such as the one in the
:ref:`example file <pygplates_primer_example_files>` ``flowline.gpml``, spreads from the youngest of its times.


.. _pygplates_primer_exporting_reconstructed_geometries:

Exporting reconstructed geometries
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

:meth:`pygplates.ReconstructSnapshot.export_reconstructed_geometries` writes the reconstructed geometries of one
:ref:`type <pygplates_primer_reconstruct_types>` to a file, in the format given by the filename extension:
::

   snapshot = reconstruct_model.reconstruct_snapshot(10)
   snapshot.export_reconstructed_geometries('reconstructed_volcanoes_10Ma.shp')

The export formats are ESRI Shapefile (``.shp``), GeoJSON (``.geojson`` or ``.json``), OGR GMT (``.gmt``) and GMT xy
(``.xy``). This is a shorter list than the :ref:`formats of a feature collection <pygplates_primer_file_formats>`, and
it does not include GPML, for a reason:

.. warning:: An exported file contains **reconstructed** coordinates. It is for plotting, or for other software. Do
   not load it back into pyGPlates as features, because pyGPlates would treat those coordinates as present day
   positions. Each exported file records the reconstruction time and anchor plate it was exported at (as the ``TIME``
   and ``ANCHOR`` attributes of each geometry, or in the header of a GMT xy file).

Five details of exporting are worth knowing:

* **Shapefile attributes.** The original attributes of features that were loaded from a Shapefile are written to the
  exported file only if *all* the reconstructed features came from a **single** feature collection (or file). The
  attributes of two files generally have different names, and cannot be combined into one table. With more than one
  feature collection, the exported attributes are instead generated from the common properties of each feature (its
  name, plate ID, valid time, and so on). Either way, the exported geometries are in the order of their features.
* **More than one type of geometry.** A Shapefile, GeoJSON or OGR GMT file holds one type of geometry. As when
  :ref:`writing features <pygplates_primer_file_formats>`, an export of more than one type (points and polylines, say,
  or points and multi-points) creates a directory instead, named after the file, with a file for each type. A GMT xy
  file holds them all.
* **Nothing to write.** If no geometry of the type is reconstructed (no feature is valid at the reconstruction time,
  say), a Shapefile, GeoJSON or OGR GMT export writes no file, and removes an existing file of the same name. A GMT xy
  export writes a file with only its header.
* **The date line.** Geometries exported to a Shapefile are cut at the date line by default, since most software that
  reads Shapefiles needs that (see :ref:`pygplates_primer_date_line_wrapping`). Pass ``wrap_to_dateline=False`` to keep
  them whole. The other formats are never cut.
* **Polygon orientation.** *force_polygon_orientation* writes all polygons clockwise, or all counter-clockwise, for
  software that uses the :ref:`orientation <pygplates_primer_polygon_orientation>` to decide which side is the inside.
  It is ignored for a Shapefile, which is always clockwise.


.. _pygplates_primer_reconstruct_function:

The reconstruct function
^^^^^^^^^^^^^^^^^^^^^^^^

:func:`pygplates.reconstruct` predates the classes above, and does in one call what takes them two: it reconstructs
features to one time, and either exports the result to a file or appends it to a list.
::

   # Export to a file...
   pygplates.reconstruct('volcanoes.gpml', 'rotations.rot', 'reconstructed_volcanoes_10Ma.shp', 10)

   # ...or append to a list.
   reconstructed_feature_geometries = []
   pygplates.reconstruct('volcanoes.gpml', 'rotations.rot', reconstructed_feature_geometries, 10)

It is convenient for a one-line script, and it remains supported. Prefer :class:`pygplates.ReconstructModel` for
anything that reconstructs to more than one time, because each call to the function starts again. Given filenames, it
reloads the files every time. So load the features and the rotation model once, and pass those, if you do call it in
a loop. Its keyword arguments correspond to the methods of a snapshot: *reconstruct_type* selects one
:ref:`type <pygplates_primer_reconstruct_types>`, ``group_with_feature=True`` returns what
:meth:`pygplates.ReconstructSnapshot.get_reconstructed_features` does, and *export_wrap_to_dateline* and
*export_force_boundary_orientation* are the *wrap_to_dateline* and *force_polygon_orientation* arguments of
:meth:`~pygplates.ReconstructSnapshot.export_reconstructed_geometries`.

:func:`pygplates.reverse_reconstruct` is its opposite, and has no class equivalent. It moves geometries that belong to
a past time forward to present day, modifying the features (see :ref:`pygplates_primer_present_day_geometry`).
