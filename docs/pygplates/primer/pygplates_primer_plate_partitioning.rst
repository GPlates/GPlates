.. _pygplates_primer_plate_partitioning:

Plate partitioning
------------------

This section covers finding which plate a geometry lies within, and using that to assign plate IDs (and other
properties) to features.

.. contents::
   :local:
   :depth: 2

.. note:: The following sample codes partition features or geometries into plates:

   * :ref:`pygplates_import_geometries_and_assign_plate_ids`
   * :ref:`pygplates_partition_features_into_plates`


.. _pygplates_primer_why_partition:

Why partition into plates
^^^^^^^^^^^^^^^^^^^^^^^^^

A feature is reconstructed by the rotation of its plate, so a feature with no reconstruction plate ID does not move
with any plate (it is treated as plate zero, see :ref:`pygplates_primer_what_reconstruction_does`). Data that arrives
from outside a plate model has no plate IDs:
sample sites in a spreadsheet, points in a text file, lines digitised from a map. *Plate partitioning* gives it some.
It lays the data over a set of plate polygons, finds the polygon that each geometry lies within, and copies that
polygon's plate ID to the geometry's feature. This is also known as *cookie cutting*, since a geometry that crosses
a plate boundary can be cut along it.

The polygons are the *partitioning plates*, and a :class:`pygplates.PlatePartitioner` holds a set of them at one
geological time. The two partitioning plates below are rectangles that share an edge along longitude 20. They are
created here, rather than loaded from a plate model, so that the results on this page are easy to follow:
::

   import pygplates

   rotation_model = pygplates.RotationModel('rotations.rot')

   west = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_closed_continental_boundary,
       pygplates.PolygonOnSphere([(-10, 0), (-10, 20), (10, 20), (10, 0)]),
       name='West',
       reconstruction_plate_id=801,
       valid_time=(200, 0))
   east = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_closed_continental_boundary,
       pygplates.PolygonOnSphere([(-10, 20), (-10, 40), (10, 40), (10, 20)]),
       name='East',
       reconstruction_plate_id=701,
       valid_time=(150, 0))

   pygplates.FeatureCollection([west, east]).write('static_polygons.gpml')

The simplest question to ask is which plate contains a point. :meth:`~pygplates.PlatePartitioner.partition_point`
answers with the partitioning plate, or ``None`` if the point is outside them all:
::

   plate_partitioner = pygplates.PlatePartitioner('static_polygons.gpml', rotation_model)

   plate = plate_partitioner.partition_point((0, 30))
   print(plate.get_feature().get_name())                        # East
   print(plate.get_feature().get_reconstruction_plate_id())     # 701

   print(plate_partitioner.partition_point((0, 50)))            # None

The partitioning plate is a :class:`pygplates.ReconstructionGeometry`: here a
:class:`pygplates.ReconstructedFeatureGeometry`, the reconstructed polygon of the *East* feature. Its feature is where
the plate ID, and anything else you want to copy, comes from.


.. _pygplates_primer_partitioning_plates:

The partitioning plates
^^^^^^^^^^^^^^^^^^^^^^^

A plate partitioner can be created in two ways.

The first, used above, gives it *features*, a rotation model and a reconstruction time (which defaults to present
day). It reconstructs the regular features, and resolves the topological features, to that time. The features can be
passed in any of the forms described in :ref:`pygplates_primer_features_function_argument`.

The second gives it plates that have *already* been reconstructed or resolved, which avoids doing that work twice if
you have them anyway. They can come from a :class:`pygplates.ReconstructSnapshot`, a
:class:`pygplates.TopologicalSnapshot`, or both:
::

   topological_snapshot = pygplates.TopologicalSnapshot('topologies.gpml', rotation_model, 10)

   topological_partitioner = pygplates.PlatePartitioner(
       topological_snapshot.get_resolved_topologies(),
       rotation_model)

All the plates must have the same reconstruction time, otherwise
:class:`pygplates.DifferentTimesInPartitioningPlatesError` is raised. That time becomes the reconstruction time of the
partitioner. The rotation model should be the one that the plates were reconstructed or resolved with, because it is
used again when partitioning features at a past time (see :ref:`pygplates_primer_partition_past_time`).

The *anchor_plate_id* argument is the anchor plate of the partitioning plates (see
:ref:`pygplates_primer_reconstruction_anchor_plate`). It defaults to the default anchor plate of the rotation model
(or to zero, if the rotation model is given as files or features). A partitioner that is created from features
reconstructs and resolves them relative to that plate, and partitioned features are later reverse reconstructed with
it, so the two always agree.

A partitioner that is created from plates does not check which anchor plate they were reconstructed or resolved with.
If their snapshot (or its model) was given an *anchor_plate_id* of its own, give the partitioner the same one. Or give
it the rotation model that the snapshot returns (:meth:`~pygplates.TopologicalSnapshot.get_rotation_model`, which both
kinds of snapshot have), since the default anchor plate of that rotation model is the anchor plate of the snapshot.
Otherwise features that are partitioned at a past time are reverse reconstructed with a different anchor plate to the
one that the plates were reconstructed with: their present day geometries come out wrong, and nothing reports it.

Either way, only plates with a *polygon* boundary are used, since only a polygon can contain something:

* a :class:`pygplates.ReconstructedFeatureGeometry` whose geometry is a :class:`pygplates.PolygonOnSphere`,
* a :class:`pygplates.ResolvedTopologicalBoundary`, and
* a :class:`pygplates.ResolvedTopologicalNetwork`.

Anything else is silently ignored. That includes a coastline stored as a *polyline* that happens to form a closed
ring, and a resolved topological *line*. A feature that does not exist at the reconstruction time is not reconstructed
or resolved, so it is not a partitioning plate either. A partitioner that ends up with no plates is not an error: it
just finds everything to be outside.


.. _pygplates_primer_static_polygons_vs_topologies:

Static polygons or topologies
"""""""""""""""""""""""""""""

There are two kinds of plate polygon to partition with, and they answer different questions.

*Static polygons* are regular features with polygon geometries, each with a reconstruction plate ID. A plate model
usually ships with a set that covers the globe at present day, divided so that each polygon is a piece of crust that
has moved as a unit. A static polygon keeps its shape and is simply rotated to a past time, just like the data you
assign its plate ID to. This makes static polygons the usual choice for **assigning plate IDs**: once a geometry has
the plate ID of the static polygon it is inside at present day, it stays inside that polygon at every time.

*Topologies* are plate boundaries (and deforming networks) that are re-assembled at each time from the features along
them (see :ref:`pygplates_primer_topological_features`). They change shape through time, as crust is created at
ridges and consumed at trenches. A global topological model aims to cover the globe at every time, with the networks
usually laid over the plates where the crust deforms (a regional model covers only its region). This makes them the
usual choice
for asking **which plate a location is on at a particular time**, for example to find the plate velocity there. But a
location that is on a topological plate at one time can be on another plate at a later time, so a plate ID assigned
from a topology is a statement about that time only.

The same partitioner works with both kinds. Here a point is found inside a resolved plate boundary, and another inside
a resolved deforming network, at 10 Ma:
::

   plate = topological_partitioner.partition_point((30, -28))
   print(type(plate).__name__, plate.get_feature().get_name())    # ResolvedTopologicalBoundary topology1

   plate = topological_partitioner.partition_point((4, -67))
   print(type(plate).__name__, plate.get_feature().get_name())    # ResolvedTopologicalNetwork topology3

A deforming network is a partitioning plate even though it is not rigid. Depending on the model, the plate polygons
either carry on underneath a network (the usual case) or leave a hole where it is, and in both cases the network is
what a location inside it should be found in. If a network has rigid blocks in its interior (see
:ref:`pygplates_primer_rigid_blocks`) then each block is a partitioning plate in its own right, so a point inside a
block is found to be in the block's reconstructed polygon rather than in the network.


.. _pygplates_primer_partition_features:

Partitioning features
^^^^^^^^^^^^^^^^^^^^^

:meth:`pygplates.PlatePartitioner.partition_features` partitions features, and copies properties from each
partitioning plate's feature to the features found inside it. By default it copies only the reconstruction plate ID.

It always returns **new** features. The features you pass in are never modified, and the returned features are clones
with new feature IDs. So the usual pattern is to partition and then save the result. The three samples below have
no plate IDs to begin with, as if they had just been read from a text file:
::

   samples = [
       pygplates.Feature.create_reconstructable_feature(
           pygplates.FeatureType.gpml_unclassified_feature,
           pygplates.PointOnSphere(latitude, longitude),
           name=name)
       for name, latitude, longitude in [('A', 0, 10), ('B', 0, 30), ('C', 0, 50)]]

   partitioned_samples = plate_partitioner.partition_features(samples)

   for feature in partitioned_samples:
       print(feature.get_name(), feature.get_reconstruction_plate_id())
   # A 801
   # B 701
   # C 0

   pygplates.FeatureCollection(partitioned_samples).write('partitioned_samples.gpml')

Sample *C* is outside both plates, so it was assigned nothing (zero is what
:meth:`pygplates.Feature.get_reconstruction_plate_id` returns for a feature with no plate ID).


.. _pygplates_primer_partition_methods:

Splitting, or choosing the most overlapping plate
"""""""""""""""""""""""""""""""""""""""""""""""""

A geometry can lie across more than one plate. The *partition_method* argument, a :class:`pygplates.PartitionMethod`,
decides what happens then.

:class:`split_into_plates <pygplates.PartitionMethod>`, the default, cuts the geometry along the plate boundaries and
returns one feature per plate, plus one for whatever is outside all plates. The fault below starts in *West*, crosses
*East* and ends beyond both:
::

   fault = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_fault,
       pygplates.PolylineOnSphere([(0, 10), (0, 50)]),
       name='Fault',
       reconstruction_plate_id=999)

   for feature in plate_partitioner.partition_features(fault):
       longitudes = [round(lon) for lat, lon in feature.get_geometry().to_lat_lon_list()]
       print(feature.get_name(), feature.get_reconstruction_plate_id(), longitudes)
   # Fault 801 [10, 20]
   # Fault 701 [20, 40]
   # Fault 999 [40, 50]

Each returned feature is a copy of the fault with a piece of its geometry. The first two have the plate ID of their
partitioning plate.

The third is the *unpartitioned* piece. Nothing is copied to an unpartitioned feature, so it **keeps the plate ID it
came with** (999 here). If the plate IDs of your features cannot be trusted, which is usually why you are partitioning
them, set the plate ID of the unpartitioned features to zero so that they do not move with the wrong plate (plate
zero stays still unless the anchor plate is changed). See :ref:`pygplates_primer_partition_return` for how to get
them separately.

A polygon is cut into polygons in the same way, with interior rings where the pieces need them (see
:ref:`pygplates_primer_polygon_partitioning`). The region below lies across *West* and *East*, and comes back as one
polygon in each:
::

   region = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_unclassified_feature,
       pygplates.PolygonOnSphere([(-5, 10), (-5, 30), (5, 30), (5, 10)]),
       name='Region')

   for feature in plate_partitioner.partition_features(region):
       piece = feature.get_geometry()
       longitudes = [round(lon) for lat, lon in piece.to_lat_lon_list()]
       print(feature.get_reconstruction_plate_id(), type(piece).__name__, min(longitudes), max(longitudes))
   # 801 PolygonOnSphere 10 20
   # 701 PolygonOnSphere 20 30

:class:`most_overlapping_plate <pygplates.PartitionMethod>` does not cut anything. Each feature is returned whole,
with the properties of the plate that contains the most of it:
::

   most_overlapping_features = plate_partitioner.partition_features(
       fault,
       partition_method=pygplates.PartitionMethod.most_overlapping_plate)

   print(len(most_overlapping_features))                                 # 1
   print(most_overlapping_features[0].get_reconstruction_plate_id())     # 701

The fault has 10 degrees of its length in *West* and 20 degrees in *East*, so *East* wins. The measure is the area
inside each plate for polygons, the length for polylines, and the number of points for points and multi-points. If a
feature has several geometries they are measured together, but the measures are not added: the area decides, the
length only breaks a tie in area, and the number of points only breaks a tie in length. So for a feature that mixes a
line with points, the points count for nothing unless no plate contains any of the line. A feature that overlaps no
plate is unpartitioned, as before.

Choose ``split_into_plates`` when each piece should move with its own plate, such as a long coastline or a set of
sample points in one multi-point. Choose ``most_overlapping_plate`` when a feature must stay in one piece, such as a
polygon outline that slightly overhangs a neighbouring plate.

A few details are worth knowing:

* With ``split_into_plates``, the pieces of a geometry that fall in the **same** plate normally stay together in one
  feature. A line that leaves a plate and re-enters it gives that plate's feature two geometries, so
  ``feature.get_geometry()`` returns ``None`` for it and :meth:`pygplates.Feature.get_geometries` should be used
  instead. Only if the feature's type refuses several geometries in that property is an extra feature returned for
  each extra piece. A geometry that has scalar values (a *coverage*, see :ref:`pygplates_primer_feature_geometry`)
  keeps them through the cut, and each of its pieces is returned in a feature of its own.
* A cut can leave *slivers*. Where the outline of a polygon was digitised along a plate boundary it strays a few
  metres across it, and each excursion is a thin piece in the neighbouring plate. A piece of a polygon that is
  narrower than the *sliver_width_threshold_radians* argument of :class:`pygplates.PlatePartitioner` is dropped rather
  than given that plate's ID, and a polygon with nothing but slivers on one side of a boundary is not cut there at
  all. The default is about 90 metres, ten times that of :meth:`pygplates.PolygonOnSphere.partition` (see
  :ref:`pygplates_primer_polygon_partitioning`). Zero keeps every piece, so that the pieces cover the polygon exactly.
* A feature with nothing to partition is returned whole, as unpartitioned: one with no geometry, a topological
  feature, or one whose geometry is stored in time windows (a :class:`pygplates.GpmlPiecewiseAggregation` is
  partitioned only if it has a single time window, and that window contains the reconstruction time).
* A virtual geomagnetic pole feature (:attr:`pygplates.FeatureType.gpml_virtual_geomagnetic_pole`) ignores
  *partition_method*. It is always partitioned, whole, by its average sample site position. Its pole position takes no
  part.
* A *point* on the shared boundary of two plates is inside both, so it goes to whichever is searched first
  (see :ref:`pygplates_primer_partition_sort_order`).


.. _pygplates_primer_partition_properties:

Choosing the properties to copy
"""""""""""""""""""""""""""""""

The *properties_to_copy* argument lists what is copied from a partitioning plate's feature. Each entry is either a
:class:`pygplates.PartitionProperty` or a :class:`pygplates.PropertyName`:
::

   properties_to_copy = [
       pygplates.PartitionProperty.reconstruction_plate_id,
       pygplates.PartitionProperty.valid_time_period,
       pygplates.PropertyName.gml_name]

   for feature in plate_partitioner.partition_features(samples, properties_to_copy):
       print(feature.get_name(), feature.get_reconstruction_plate_id(), feature.get_valid_time())
   # West 801 (200.0, 0.0)
   # East 701 (150.0, 0.0)
   # C 0 (inf, -inf)

Samples *A* and *B* now carry the name and the valid time of their plates. Sample *C* is untouched, and is still valid
for all time.

Bear in mind that the list *replaces* the default. If you leave out
:class:`reconstruction_plate_id <pygplates.PartitionProperty>` then the plate ID is not copied.

Copying the valid time stops a feature appearing before its plate exists.
:class:`valid_time_begin <pygplates.PartitionProperty>` and :class:`valid_time_end <pygplates.PartitionProperty>` copy
just one end of the period, and leave the other end as it is in the feature being partitioned. Since that could leave
a period that ends before it begins, the copied time is clamped to the other end: copying a begin time of 100 Ma into
a feature valid from 300 Ma to 200 Ma gives a period from 200 Ma to 200 Ma.

A property name copies every property of that name, replacing any the feature already has. A property that the
feature's type does not support is silently not copied, so partitioning a mixed bag of feature types does not fail
half way through. The subduction polarity of a partitioning plate's feature can be copied to a subduction zone, for
example, but not to a volcano.

When the plate's feature has no plate ID, or no valid time, the default is copied instead: plate ID zero, or a valid
time of all time. When it has no property of a requested name, nothing is copied for that name.

If you need more control then pass a function instead of a list. It is called with the partitioning plate's feature
and the feature being partitioned (the new copy, which it can modify):
::

   def copy_properties(partitioning_feature, feature):
       feature.set_reconstruction_plate_id(partitioning_feature.get_reconstruction_plate_id())
       feature.set_description('Assigned to ' + partitioning_feature.get_name())

   features = plate_partitioner.partition_features(fault, properties_to_copy=copy_properties)

   print(features[0].get_description())    # Assigned to West

Unlike the list form, errors raised in your function are not suppressed. If the features are of mixed types then
catch :class:`pygplates.InformationModelError` around each property that a type might not support.


.. _pygplates_primer_partition_return:

Separating partitioned from unpartitioned features
""""""""""""""""""""""""""""""""""""""""""""""""""

By default one list is returned, with the partitioned features first and the unpartitioned features after them. The
*partition_return* argument, a :class:`pygplates.PartitionReturn`, selects two other forms. It applies whichever
*partition_method* is used.

:class:`separate_partitioned_and_unpartitioned <pygplates.PartitionReturn>` returns the two lists separately. This is
the way to reset the plate ID of the features that no plate claimed:
::

   partitioned_features, unpartitioned_features = plate_partitioner.partition_features(
       fault,
       partition_return=pygplates.PartitionReturn.separate_partitioned_and_unpartitioned)

   for feature in unpartitioned_features:
       feature.set_reconstruction_plate_id(0)

   print(len(partitioned_features), len(unpartitioned_features))    # 2 1

:class:`partitioned_groups_and_unpartitioned <pygplates.PartitionReturn>` also groups the partitioned features by the
plate that contains them. Each group is a tuple of a partitioning plate and a list of features:
::

   partitioned_groups, unpartitioned_features = plate_partitioner.partition_features(
       fault,
       partition_return=pygplates.PartitionReturn.partitioned_groups_and_unpartitioned)

   for partitioning_plate, features_in_plate in partitioned_groups:
       print(partitioning_plate.get_feature().get_name(), len(features_in_plate))
   # West 1
   # East 1

Only plates that contain something have a group.


.. _pygplates_primer_partition_past_time:

Partitioning at a past time
^^^^^^^^^^^^^^^^^^^^^^^^^^^

A plate partitioner created with a past reconstruction time has its plates where they were at that time, relative to
its anchor plate. The geometries you give it are then taken to be positions **at that time** too, relative to the same
anchor plate. They are *not* reconstructed first, even if their features already have plate IDs.

This suits data whose position is known in the past rather than at present day, such as a point picked from a
palaeogeographic map (the sample code :ref:`pygplates_partition_features_at_a_past_time` partitions features of that
kind). The point below is a position at 30 Ma, where it lies inside the reconstructed *West* polygon:
::

   partitioner_at_30 = pygplates.PlatePartitioner('static_polygons.gpml', rotation_model, 30)

   sample_at_30 = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_unclassified_feature,
       pygplates.PointOnSphere(5, 5))

   sample, = partitioner_at_30.partition_features(sample_at_30)

   print(sample.get_reconstruction_plate_id())                                   # 801
   latitude, longitude = sample.get_geometry().to_lat_lon()
   print(round(latitude, 2), round(longitude, 2))                                # -1.67 12.36

A feature stores its geometry at present day (see :ref:`pygplates_primer_present_day_geometry`). So, having assigned
the plate ID, :meth:`pygplates.PlatePartitioner.partition_features` *reverse reconstructs* each partitioned feature
from the reconstruction time to present day, using the plate ID it now has, and the rotation model and anchor plate of
the partitioner. The returned feature is therefore a normal one: reconstructing it to 30 Ma puts it back at latitude 5
and longitude 5. A feature that is cut into several plates has each piece reverse reconstructed by its own plate. The
reverse reconstruction also sets the *geometry import time* of each partitioned feature to the reconstruction time
(zero included), which matters for a mid-ocean ridge that is reconstructed by half-stage rotations.

Unpartitioned features get no such treatment: only the partitioned features are reverse reconstructed, so the geometry
of an unpartitioned feature is returned exactly as it was given. At a past time that is a trap. The unpartitioned
features then hold positions *at that time* where a feature is expected to hold present day positions, and saving
them with the rest silently mixes the two.

.. warning:: Do not partition *present day* geometries with a partitioner at a past time. Nothing will look wrong,
   but each geometry is tested against plates that have moved away from it, and is then moved again by the reverse
   reconstruction. The point at latitude -8 and longitude 18 is inside *West* at present day, and yet the partitioner
   at 30 Ma finds it inside *East*:
   ::

      print(plate_partitioner.partition_point((-8, 18)).get_feature().get_name())     # West
      print(partitioner_at_30.partition_point((-8, 18)).get_feature().get_name())     # East

   To assign plate IDs to present day data, partition at present day. Plate IDs assigned from static polygons are
   then good for all times.


.. _pygplates_primer_partition_sort_order:

Overlapping plates and the order they are searched
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

The partitioning plates are searched one after the other, and **the first plate found to contain a geometry gets
it**. When a geometry is being split, the first plate takes the part that is inside it, and only what is left over is
offered to the next plate. If no two plates overlap then the order makes no difference to the result. If they do
overlap, the order decides who gets the overlap.

Overlaps are normal for static polygons. They fit together at present day, but at past times continents that have
since rifted apart are closed back up, and their polygons can overlap where the fit is not perfect (or where crust has
since been stretched). Resolved topologies tend not to overlap each other, with one exception: a deforming network
usually lies on top of the plate polygons around it, rather than in a hole between them.

The *sort_partitioning_plates* argument of :class:`pygplates.PlatePartitioner`, a
:class:`pygplates.SortPartitioningPlates`, sets the order. To see its effect, take a small plate drawn on top of a
large one:
::

   large = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_closed_continental_boundary,
       pygplates.PolygonOnSphere([(-20, 0), (-20, 40), (20, 40), (20, 0)]),
       name='Large',
       reconstruction_plate_id=201)
   small = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_closed_continental_boundary,
       pygplates.PolygonOnSphere([(-5, 10), (-5, 20), (5, 20), (5, 10)]),
       name='Small',
       reconstruction_plate_id=802)

   for sort in (pygplates.SortPartitioningPlates.by_partition_type_then_plate_id,
                pygplates.SortPartitioningPlates.by_partition_type_then_plate_area,
                None):
       overlapping_partitioner = pygplates.PlatePartitioner(
           [large, small], rotation_model, sort_partitioning_plates=sort)
       print(overlapping_partitioner.partition_point((0, 15)).get_feature().get_name())
   # Small
   # Large
   # Large

There are three things the order can be based on:

* **Plate ID**, from highest to lowest. *Small* wins above because 802 is higher than 201. This is the default,
  because the result does not depend on the order of the features in your files. Higher plate IDs also tend to belong
  to plates further down the plate hierarchy, which are usually the smaller and more detailed ones, and that is the
  right winner when a small plate is drawn over a large one. But it is only a tendency: had *Small* been plate 101,
  *Large* would have claimed the overlap, and nothing at all would have been found inside *Small*.
* **Plate area**, from largest to smallest. *Large* wins above, and always will. This order is chosen for speed
  rather than for deciding overlaps well: it is still deterministic, but it always hands the overlap to the larger
  plate. When many points are partitioned, a point is more likely to be found in an early plate, and the search stops
  sooner. It suits resolved topological plates, which tend not to overlap.
* **Your own order**, by passing ``None``. The plates are searched in the order of the features (or of the
  reconstructed and resolved plates) you passed in, so *Large* wins above only because it is first in the list. Note
  that ``None`` has to be passed explicitly, since leaving the argument out selects the default.

Separately,
:class:`pygplates.SortPartitioningPlates.by_partition_type_then_plate_id <pygplates.SortPartitioningPlates>` and
:class:`by_partition_type_then_plate_area <pygplates.SortPartitioningPlates>` first
group the plates by kind: resolved networks are searched first, then resolved plate boundaries, then reconstructed
static polygons. This lets a deforming network claim its region before the plate polygon underneath it does. The plate
ID or plate area order is then applied within each group.
:class:`by_partition_type <pygplates.SortPartitioningPlates>` groups in the same way
without sorting, so each group stays in the order that its plates were passed in.
:class:`by_plate_id <pygplates.SortPartitioningPlates>` and
:class:`by_plate_area <pygplates.SortPartitioningPlates>` sort without grouping.


.. _pygplates_primer_partition_geometry:

Partitioning geometries without features
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

:meth:`pygplates.PlatePartitioner.partition_geometry` does the cutting on its own, for one geometry or a sequence of
them, with no features or properties involved. It returns ``True`` if any part of the geometry is inside any plate,
and appends the pieces to the lists you provide:
::

   inside_pieces = []
   outside_pieces = []
   plate_partitioner.partition_geometry(
       pygplates.PolylineOnSphere([(0, 10), (0, 50)]),
       inside_pieces,
       outside_pieces)

   for partitioning_plate, pieces in inside_pieces:
       length_in_kms = sum(piece.get_arc_length() for piece in pieces) * pygplates.Earth.mean_radius_in_kms
       print(partitioning_plate.get_feature().get_name(), round(length_in_kms))
   # West 1112
   # East 2224

   print(len(outside_pieces))    # 1

Each entry of the inside list is a tuple of a partitioning plate and the list of pieces inside it. The outside list
is just pieces. Neither list is cleared first, and both are optional: leave them out to simply test whether any part
of a geometry is inside any plate. Geometries are not reverse reconstructed, so at a past time the pieces are
positions at that time, relative to the anchor plate of the partitioner.

This is the same operation as :meth:`pygplates.PolygonOnSphere.partition`
(see :ref:`pygplates_primer_polygon_partitioning`), applied by each plate in turn to what the plates before it left
outside. So a polygon is cut into polygons here too: the sample code
:ref:`pygplates_partition_a_polygon_into_resolved_plates` finds the area of a polygon that each plate covers.


.. _pygplates_primer_partition_many_points:

Locating many points
^^^^^^^^^^^^^^^^^^^^

:meth:`pygplates.PlatePartitioner.partition_point` takes one point at a time. To locate many points at once, the
snapshots have a method that takes them all in one call, and returns a result for each:

* :meth:`pygplates.ReconstructSnapshot.get_point_locations` returns the reconstructed static polygon containing each
  point (or ``None``).
* :meth:`pygplates.TopologicalSnapshot.get_point_locations` returns a :class:`pygplates.TopologyPointLocation` for each
  point, which says whether the point is in a resolved plate boundary, a resolved network (and which part of it), or
  neither. A point inside an interior rigid block of a network is reported as being in the *network* here (in its
  rigid block), whereas ``partition_point()`` returns the block's reconstructed polygon.

::

   reconstruct_snapshot = pygplates.ReconstructSnapshot('static_polygons.gpml', rotation_model, 0)

   locations = reconstruct_snapshot.get_point_locations([(0, 10), (0, 30), (0, 50)])
   print([location.get_feature().get_name() if location else None for location in locations])
   # ['West', 'East', None]

The first has the same concern with overlapping polygons, and its own *sort_reconstructed_static_polygons* argument
to control the order they are searched. The sample codes :ref:`pygplates_calculate_velocities_in_static_polygons` and
:ref:`pygplates_calculate_velocities_in_dynamic_plates` locate the points of a velocity grid in static polygons and in
topologies. The sample code :ref:`pygplates_find_plates_and_strain_rates_at_static_points` goes further with the
topology locations: at each of a series of times it tells apart the points in a rigid plate, in the deforming
region of a network, and in a rigid block inside a network.


.. _pygplates_primer_partition_into_plates_function:

The partition_into_plates function
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

:func:`pygplates.partition_into_plates` does everything in one call. It takes the arguments of the
:class:`pygplates.PlatePartitioner` constructor and of :meth:`~pygplates.PlatePartitioner.partition_features`
together, creates a partitioner, and partitions with it:
::

   partitioned_samples = pygplates.partition_into_plates(
       'static_polygons.gpml',
       rotation_model,
       samples,
       properties_to_copy=[
           pygplates.PartitionProperty.reconstruction_plate_id,
           pygplates.PartitionProperty.valid_time_period])

It is convenient for a single job. Creating the partitioner is the expensive part, since it reconstructs or resolves
every partitioning plate, so use the class when partitioning more than once with the same plates at the same time.
