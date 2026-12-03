.. _pygplates_primer_topologies:

Topologies
----------

This section covers topologies in pyGPlates: what a topological feature is, resolving topologies at a reconstruction
time, the resolved plates, networks and lines and the sub-segments that they are made of, the boundaries that they
share, plate boundary statistics (with the left and right plate convention), and exporting resolved topologies.
Reconstructing geometries through topologies over a span of time has a page of its own
(:ref:`pygplates_primer_reconstruction_using_topologies`), and so has the deformation of a topological network
(:ref:`pygplates_primer_deformation`).

.. contents::
   :local:
   :depth: 2

.. _pygplates_primer_topological_features:

Topological features
^^^^^^^^^^^^^^^^^^^^

.. note:: The following sample code creates topological features:

   * :ref:`pygplates_create_topological_features`

The boundary of a plate is not stored as a polygon. A polygon that fits at one time is wrong a million years later,
once the plates beside it have moved. Instead a *topological* feature lists the features whose lines make up the
boundary (ridges, trenches, transforms and so on). These are its *topological sections*. The polygon is put together
again at each reconstruction time, which is called *resolving* the topology:

#. Each section is reconstructed to the reconstruction time, in its own way (by its own plate ID, for example).
#. Each reconstructed section is intersected with the section before it and the section after it in the list. The part
   between the two intersections is kept. It is the *sub-segment* of that section. The list of a polygon or a network
   wraps around, so its last section is intersected with its first. The list of a topological line does not, so the
   outer ends of its first and last sections are kept whole (see the note on *reverse_order* in
   :ref:`pygplates_primer_boundary_sub_segments` for which end that is).
#. The sub-segments are joined, end to end, into the resolved geometry.

A section can also be a polygon feature, whose exterior ring is used as a line, or a point feature. A point is not
intersected with anything. It is joined to its neighbours by straight lines.

There are three kinds of topological geometry, and the kind decides what the feature resolves to:

* A topological *line* (:class:`pygplates.GpmlTopologicalLine`) resolves to a
  :class:`pygplates.ResolvedTopologicalLine`. It is a line that changes shape because its sections move differently,
  such as a long trench. It is mostly used as a section of the other two kinds (see
  :ref:`pygplates_primer_topological_line_sections`).
* A topological *polygon* (:class:`pygplates.GpmlTopologicalPolygon`) resolves to a
  :class:`pygplates.ResolvedTopologicalBoundary`. It is the boundary of a rigid plate.
* A topological *network* (:class:`pygplates.GpmlTopologicalNetwork`) resolves to a
  :class:`pygplates.ResolvedTopologicalNetwork`. It is a region that deforms (see
  :ref:`pygplates_primer_deformation`).

Some things follow from this that are easy to get wrong:

* **A topology holds no coordinates.** It refers to its section features by their feature IDs. So the section features
  must be given to the topological model along with the topologies, in the same file or in another one.
* **The plate ID of a plate topology does not move its boundary.** The sections do that, each with its own plate ID.
  The plate ID of the topology says how the *interior* moves. It is the plate ID behind the velocity of a point inside
  the plate (see :ref:`pygplates_primer_point_velocities_topologies`), and the one assigned to features partitioned by
  the plate (see :ref:`pygplates_primer_static_polygons_vs_topologies`).
* **A topology is resolved only within its valid time.** And a section outside its *own* valid time is left out, with
  the boundary closed by the sections that remain. Both are intended. It is what a valid time is for: a feature has no
  result at a time when it does not exist.
* **Resolving does not report problems.** A section that cannot be found is left out too, and the boundary is closed
  with the sections that remain. So is a section whose feature ID belongs to more than one loaded feature, as happens
  when the same file is given twice. If the sections that remain cannot make a polygon then there is no resolved
  topology at all. None of this raises an error, or prints a warning (see
  :ref:`pygplates_primer_topology_gaps_and_overlaps` for how to look for it).

The topologies in the :ref:`example files <pygplates_primer_example_files>` do not move, so most of the examples in
this section use two small plates that do. They meet along a trench. The north plate and the trench do not move (plate
0), and the south plate moves north towards them (plate 801). This is how they are arranged at 10 Ma (not to scale),
the time that most of the examples resolve them at:
::

                                North edge
                   +-----------------------------------+
                   |            North plate            |
                   |                                   |
   ------+--- 1 ---+------------- 2 -------------+- 3 -+------   Trench, from west to east
         |              South plate              |
         |                                       |
         +---------------------------------------+
                        South edge

The south edge moves with the south plate, and at 10 Ma it crosses the trench further west than the north edge does.
So the two plates use different parts of the trench, and the trench is in three pieces. Piece 1 is part of the
boundary of the south plate only, piece 2 is the boundary between the two plates, and piece 3 is part of the boundary
of the north plate only. The ends of the trench beyond the pieces are not part of any boundary.

Each plate has two sections, the trench and its own edge, which cross at both ends. The features are created as they
are at present day, when the two edges cross the trench at almost the same places:
::

   import math
   import pygplates

   rotation_model = pygplates.RotationModel('rotations.rot')

   def create_line(feature_type, name, plate_id, lat_lon_points):
       return pygplates.Feature.create_reconstructable_feature(
           feature_type,
           pygplates.PolylineOnSphere(lat_lon_points),
           name=name,
           reconstruction_plate_id=plate_id)

   def create_plate(name, plate_id, section_features):
       sections = [
           pygplates.GpmlTopologicalSection.create(
               section_feature,
               topological_geometry_type=pygplates.GpmlTopologicalPolygon)
           for section_feature in section_features]
       plate = pygplates.Feature.create_topological_feature(
           pygplates.FeatureType.gpml_topological_closed_plate_boundary,
           pygplates.GpmlTopologicalPolygon(sections),
           name=name)
       plate.set_reconstruction_plate_id(plate_id)
       return plate

   # The points of the trench go from west to east, and the overriding (north) plate is on the left of that direction.
   trench = create_line(
       pygplates.FeatureType.gpml_subduction_zone, 'Trench', 0,
       [(-25, 105), (-25, 130), (-25, 155)])
   trench.set_enumeration(pygplates.PropertyName.gpml_subduction_polarity, 'Left')
   north_edge = create_line(
       pygplates.FeatureType.gpml_unclassified_feature, 'North edge', 0,
       [(-35, 112), (5, 115), (5, 145), (-35, 148)])
   south_edge = create_line(
       pygplates.FeatureType.gpml_unclassified_feature, 'South edge', 801,
       [(-5, 112), (-50, 115), (-50, 145), (-5, 148)])

   north_plate = create_plate('North plate', 0, [trench, north_edge])
   south_plate = create_plate('South plate', 801, [trench, south_edge])

   topological_features = [trench, north_edge, south_edge, north_plate, south_plate]

.. _pygplates_primer_topological_model:

Topological model
^^^^^^^^^^^^^^^^^

A :class:`pygplates.TopologicalModel` resolves topologies through time. It is created from topological features and a
rotation model:

* The topological features are the topologies and the features of their sections. They can be files,
  :class:`features <pygplates.Feature>` or :class:`feature collections <pygplates.FeatureCollection>` (see
  :ref:`pygplates_primer_features_function_argument`).
* The rotation model is a :class:`pygplates.RotationModel`, or the rotation files, features or feature collections
  that one is created from.

::

   rotation_model = pygplates.RotationModel('rotations.rot')
   topological_model = pygplates.TopologicalModel('topologies.gpml', rotation_model)

   # Alternatively, pass the rotation filenames (or features) directly into the topological model.
   topological_model = pygplates.TopologicalModel('topologies.gpml', 'rotations.rot')

The other arguments are optional:

* *default_resolve_topology_parameters* controls *how* topologies are resolved, using a
  :class:`pygplates.ResolveTopologyParameters`. Currently these parameters only affect deforming networks (see
  :ref:`pygplates_primer_strain_rate_clamping`, :ref:`pygplates_primer_strain_rate_smoothing` and
  :ref:`pygplates_primer_exponential_rift_stretching_profile`). The argument specifies them for all of the topological
  features. To override the default parameters for one topological entry (eg, a file, a feature collection or a
  feature), specify a 2-tuple of (topological entry, ``ResolveTopologyParameters``) instead of just the topological
  entry.
* *anchor_plate_id* is the anchor plate of everything that the model reconstructs: the sections of its topologies, and
  the geometries that are reconstructed through them. It defaults to the default anchor plate of the rotation model
  (or to zero, if the rotation model is given as files or features). A model keeps its anchor plate, so create another
  model to use another anchor plate.
* *topological_snapshot_cache_size* is the number of snapshots that the model keeps. By default it keeps every
  snapshot that it creates (see :ref:`pygplates_primer_resolved_topologies` for what that affects).

Do not modify the features while a topological model is using them. The model does not copy them, and whether a
snapshot shows a change depends on which snapshots the model created before the change. Create a new topological model
after modifying features.

A topological model can:

* Create a :ref:`topological snapshot <pygplates_primer_topological_snapshot>` at a reconstruction time, with
  :meth:`~pygplates.TopologicalModel.topological_snapshot`. The rest of this page is about snapshots, and what they
  hold.
* Reconstruct geometries through its topologies over a time range, with
  :meth:`~pygplates.TopologicalModel.reconstruct_geometry`. That is the subject of
  :ref:`pygplates_primer_reconstruction_using_topologies`.

.. _pygplates_primer_topological_snapshot:

Topological snapshot
^^^^^^^^^^^^^^^^^^^^

A :class:`pygplates.TopologicalSnapshot` holds the topologies that were resolved at one reconstruction time. It is
created by resolving a :class:`pygplates.TopologicalModel` to that time. For example, to create a topological snapshot
for each reconstruction time from 0 to 100 Ma in 1 Myr increments:
::

   for reconstruction_time in range(101):
       topological_snapshot = topological_model.topological_snapshot(reconstruction_time)

Alternatively, a topological snapshot can be created directly from topological features and a rotation model
(similar to :ref:`how a topological model is created <pygplates_primer_topological_model>`) and a reconstruction time:
::

   for reconstruction_time in range(101):
       topological_snapshot = pygplates.TopologicalSnapshot('topologies.gpml', rotation_model, reconstruction_time)

.. note:: It is more efficient to generate snapshots from a topological model than to create each one with
   ``pygplates.TopologicalSnapshot(...)``, for two reasons. A topological model only needs to read and parse the input
   topological and rotation features once, rather than at each time step. And it caches its topological snapshots
   internally, so requesting the same snapshot again (at the same reconstruction time) does not require the topologies
   to be resolved again.

A topological snapshot can:

* Return its :ref:`resolved topologies <pygplates_primer_resolved_topologies>`, and the
  :ref:`sub-segments <pygplates_primer_boundary_sub_segments>` that each one is made of.
* Return the :ref:`boundaries that they share <pygplates_primer_shared_sub_segments>`, which is also how to find
  :ref:`gaps and overlaps <pygplates_primer_topology_gaps_and_overlaps>`.
* Find the resolved topology that contains each of many points (see :ref:`pygplates_primer_partition_many_points`),
  and the velocity (see :ref:`pygplates_primer_point_velocities_topologies`) and the strain rate (see
  :ref:`pygplates_primer_strain_rate_methods`) at each, and reconstruct the points to another time (see
  :ref:`pygplates_primer_using_topological_reconstruction`).
* Generate :ref:`pygplates_primer_plate_boundary_statistics` (such as convergence and divergence) along plate
  boundaries.
* :ref:`Export <pygplates_primer_exporting_resolved_topologies>` its resolved topologies to files.

The first two are covered in the sub-sections below, and the last two in the sections after them. A single function
can be used in place of a snapshot (see :ref:`pygplates_primer_resolve_topologies_function`).

.. _pygplates_primer_resolved_topologies:

Resolved topologies
"""""""""""""""""""

.. note:: The following sample code uses resolved topologies:

   * :ref:`pygplates_find_average_area_and_subducting_boundary_proportion_of_topologies`

The examples from here on use the two plates of :ref:`pygplates_primer_topological_features`, resolved at 10 Ma.
:meth:`pygplates.TopologicalSnapshot.get_resolved_topologies` returns one object for each topology that was resolved:
::

   topological_model = pygplates.TopologicalModel(topological_features, rotation_model)
   topological_snapshot = topological_model.topological_snapshot(10)

   for resolved_topology in topological_snapshot.get_resolved_topologies():
       resolved_boundary = resolved_topology.get_resolved_boundary()    # A pygplates.PolygonOnSphere.
       print(
           resolved_topology.get_feature().get_name(),
           round(resolved_boundary.get_area() * pygplates.Earth.mean_radius_in_kms ** 2), 'square kms')

   # North plate 11754097 square kms
   # South plate 9785969 square kms

* **Which types.** By default the list holds each :class:`pygplates.ResolvedTopologicalBoundary` and
  :class:`pygplates.ResolvedTopologicalNetwork`. A :class:`pygplates.ResolvedTopologicalLine` is left out, since it is
  usually only a section of the others. The *resolve_topology_types* argument changes that. It is a combination of
  :class:`pygplates.ResolveTopologyType` values, such as
  ``pygplates.ResolveTopologyType.line | pygplates.ResolveTopologyType.boundary``.
* **Which order.** By default the list is grouped by type (lines, then plates, then networks), and each group is in
  the order of its topological features (across all the files). Pass ``same_order_as_topological_features=True`` to
  get the order of the topological features, whatever their types. The default order has one exception: in a snapshot
  from a :class:`pygplates.TopologicalModel` whose topological features use different
  :class:`pygplates.ResolveTopologyParameters`, the networks are grouped by those parameters (the groups in no
  defined order), and are in the order of their topological features only within each group.
* **Which objects are equal.** This only matters if you compare resolved topologies, or use them as keys of a
  ``dict``:

  * Compare with ``==``, not ``is``. Each call returns new Python objects, but two objects for the same resolved
    topology are equal, and have the same hash, whichever methods returned them.
  * Objects from different snapshots are never equal, even if both snapshots resolved the same features at the same
    time. Nor are objects from different models, or from separate calls of :func:`pygplates.resolve_topologies`.
  * A topological model returns the same snapshot each time it is asked for the same time, so objects from two such
    calls are equal. The exception is a model created with the *topological_snapshot_cache_size* argument. It keeps
    only that number of snapshots, so asking again for a time can give a new snapshot, whose objects are not equal to
    the earlier ones.

  The same rules apply to sub-segments and shared sub-segments (:ref:`pygplates_primer_shared_sub_segments` has one
  more rule for shared sub-segments).

The three resolved classes have these methods in common (each link goes to the method of one of the three):

* :meth:`~pygplates.ResolvedTopologicalBoundary.get_feature` returns the topological feature. Its name, plate ID and
  feature type come from there.
* :meth:`~pygplates.ResolvedTopologicalBoundary.get_resolved_geometry` returns the resolved geometry. It is a polygon
  for a plate and for a network, where it is also called
  :meth:`~pygplates.ResolvedTopologicalBoundary.get_resolved_boundary`, and a polyline for a line, where it is also
  called :meth:`~pygplates.ResolvedTopologicalLine.get_resolved_line`.
* :meth:`~pygplates.ResolvedTopologicalBoundary.get_resolved_feature` returns a new feature, with a new feature ID. It
  is like the topological feature, but holds the resolved geometry. It is meant to be written to a file. Its geometry
  is at the reconstruction time and not at present day, so it must not be reconstructed again, or reverse
  reconstructed.
* :meth:`~pygplates.ResolvedTopologicalBoundary.get_geometry_sub_segments` returns the parts of the sections that the
  resolved geometry is made of (see :ref:`pygplates_primer_boundary_sub_segments`).
* :meth:`~pygplates.ResolvedTopologicalBoundary.get_resolved_geometry_points` and
  :meth:`~pygplates.ResolvedTopologicalBoundary.get_resolved_geometry_point_velocities` are described in
  :ref:`pygplates_primer_resolved_topology_velocities`.

A resolved plate or network can also be asked about a point inside it, with
:meth:`~pygplates.ResolvedTopologicalBoundary.get_point_location`,
:meth:`~pygplates.ResolvedTopologicalBoundary.get_point_velocity`,
:meth:`~pygplates.ResolvedTopologicalBoundary.get_point_strain_rate` and
:meth:`~pygplates.ResolvedTopologicalBoundary.reconstruct_point`. With more than a few points it is quicker to ask the
snapshot about all of them at once (see :ref:`pygplates_primer_partition_many_points`,
:ref:`pygplates_primer_point_velocities_topologies`, :ref:`pygplates_primer_strain_rate_methods` and
:ref:`pygplates_primer_using_topological_reconstruction`). A network also has its rigid blocks and its triangulation
(see :ref:`pygplates_primer_deformation`).

.. _pygplates_primer_boundary_sub_segments:

Boundary sub-segments
"""""""""""""""""""""

A resolved topology remembers which part of each section it used. Each part is a
:class:`pygplates.ResolvedTopologicalSubSegment`, returned by
:meth:`pygplates.ResolvedTopologicalBoundary.get_boundary_sub_segments` for a plate or a network, and by
:meth:`pygplates.ResolvedTopologicalLine.get_line_sub_segments` for a line.
:meth:`~pygplates.ResolvedTopologicalBoundary.get_geometry_sub_segments` returns the same list for all three, which
saves testing the type in a loop over a mix of them. For the two plates:
::

   for resolved_topology in topological_snapshot.get_resolved_topologies():
       print(resolved_topology.get_feature().get_name())
       for sub_segment in resolved_topology.get_boundary_sub_segments():
           print(
               '  ', sub_segment.get_feature().get_name(),
               sub_segment.was_geometry_reversed_in_topology(),
               [(round(lat, 1), round(lon, 1)) for lat, lon in sub_segment.get_resolved_geometry().to_lat_lon_list()])

   # North plate
   #    Trench True [(-25.5, 112.9), (-25.0, 130.0), (-25.5, 147.1)]
   #    North edge False [(-25.5, 112.9), (5.0, 115.0), (5.0, 145.0), (-25.5, 147.1)]
   # South plate
   #    Trench True [(-25.3, 109.5), (-25.0, 130.0), (-25.5, 145.2)]
   #    South edge False [(-25.3, 109.5), (-54.8, 110.5), (-54.9, 144.1), (-25.5, 145.2)]

* **The points keep the order of the section.** The trench goes from west to east in both plates, as its feature does.
  :meth:`~pygplates.ResolvedTopologicalSubSegment.was_geometry_reversed_in_topology` says whether the boundary runs
  through the sub-segment the other way. To walk around a boundary, reverse the points of each sub-segment that has
  the flag set, for example with ``pygplates.PolylineOnSphere(sub_segment.get_resolved_geometry()[::-1])``.
* **One section, a different sub-segment in each plate.** The trench is a section of both plates, but each plate has
  its own sub-segment of it, for the part of the trench that it uses. The two parts are different (see the diagram in
  :ref:`pygplates_primer_topological_features`), which is why the trench starts and ends at different points in the
  two plates above.
* **Three geometries, one feature.** :meth:`~pygplates.ResolvedTopologicalSubSegment.get_resolved_geometry` is the
  part that was used. :meth:`~pygplates.ResolvedTopologicalSubSegment.get_topological_section_geometry` is the whole
  section, reconstructed. :meth:`~pygplates.ResolvedTopologicalSubSegment.get_feature` is the feature of the section,
  whose geometry is the whole section at *present day*. Use
  :meth:`~pygplates.ResolvedTopologicalSubSegment.get_resolved_feature` for a feature that holds only the part that
  was used, at the reconstruction time.
* **A crossing point is in both sub-segments.** So it appears twice in a row in the resolved boundary, and in the
  lists described in :ref:`pygplates_primer_resolved_topology_velocities`.

.. note:: The *reverse_order* argument of :meth:`pygplates.GpmlTopologicalSection.create` is ignored for a section
   that crosses both of its neighbours, since the two crossings say which way the boundary runs through it. It
   matters for every other section:

   * A section that crosses only one neighbour keeps the part on one side of that crossing, and *reverse_order*
     decides which. That is the case for the first and the last section of every topological line. With the default
     (``False``) the section is followed in the order of its points, so the first section of a line keeps the part
     *before* the crossing, and the last section the part *after* it. The trench line in
     :ref:`pygplates_primer_topological_line_sections` relies on both of its lines going from west to east. Had its
     western line gone from east to west, it would have needed ``reverse_order=True``, and without it all but the
     short stub beyond the crossing is silently lost.
   * Two neighbouring sections that do not cross at all are joined by a straight line from the end of one to the
     start of the other, known as a *rubber band*, and *reverse_order* decides which end is which. A sub-segment's
     geometry then has an extra point at each joined end, halfway along the rubber band. The resolved boundary does
     not have those points.

.. _pygplates_primer_shared_sub_segments:

Shared sub-segments
"""""""""""""""""""

.. note:: The following sample codes use shared sub-segments:

   * :ref:`pygplates_find_total_ridge_and_subduction_zone_lengths`
   * :ref:`pygplates_find_overriding_plate_of_closest_subducting_line`

Each resolved plate lists its own sub-segments, so a boundary between two plates is listed twice, once by each of
them. Adding up the trench lengths of every plate would count most trenches twice. The answer is to look at the
boundaries from the side of the *sections*. :meth:`pygplates.TopologicalSnapshot.get_resolved_topological_sections`
returns a :class:`pygplates.ResolvedTopologicalSection` for each section feature that is part of a boundary. It
divides the part of the section that was used into pieces, such that the same resolved topologies share the whole of a
piece. Each piece is a :class:`pygplates.ResolvedTopologicalSharedSubSegment`:
::

   resolved_sections = topological_snapshot.get_resolved_topological_sections(
       same_order_as_topological_features=True)
   for resolved_section in resolved_sections:
       print(resolved_section.get_feature().get_name())
       for shared_sub_segment in resolved_section.get_shared_sub_segments():
           length_in_kms = (shared_sub_segment.get_resolved_geometry().get_arc_length() *
                            pygplates.Earth.mean_radius_in_kms)
           sharing_names = [
               resolved_topology.get_feature().get_name()
               for resolved_topology in shared_sub_segment.get_sharing_resolved_topologies()]
           print(
               '  ', round(length_in_kms), sharing_names,
               shared_sub_segment.get_sharing_resolved_topology_on_left_flags())

   # Trench
   #    334 ['South plate'] [False]
   #    3258 ['South plate', 'North plate'] [False, True]
   #    191 ['North plate'] [True]
   # North edge
   #    10112 ['North plate'] [False]
   # South edge
   #    8673 ['South plate'] [True]

* The trench has three pieces, because the two plates use different parts of it. They are the pieces numbered 1 to 3
  in the diagram of :ref:`pygplates_primer_topological_features`. Only the middle piece is a boundary between the two
  plates. The pieces go from the start of the section to its end, and each keeps the point order of the section.
* Each part of each section appears once. So the length of trench in this model is the total of the three pieces,
  3783 km. Adding up the trench sub-segments of the two plates gives 7040 km.
* :meth:`~pygplates.ResolvedTopologicalSharedSubSegment.get_sharing_resolved_topology_on_left_flags` has a flag for
  each sharing topology. It says whether that topology is on the left of the piece, when following its points. The
  north plate is on the left of the trench here, since the trench goes from west to east.
  :meth:`~pygplates.ResolvedTopologicalSharedSubSegment.get_sharing_resolved_topology_geometry_reversal_flags` has the
  flags that :meth:`pygplates.ResolvedTopologicalSubSegment.was_geometry_reversed_in_topology` returns for the
  sub-segments.
* The *resolve_topological_section_types* argument decides which resolved topologies count as sharing: plates,
  networks or (by default) both. A line has no boundary, so
  :class:`pygplates.ResolveTopologyType.line <pygplates.ResolveTopologyType>` raises ``ValueError`` there. A piece
  that is returned for one choice never compares equal to a piece that is returned for another, so use pieces of the
  default choice to look up the ``dict`` in :ref:`pygplates_primer_plate_boundary_left_right`.

The flags are what is needed to tell the overriding plate from the subducting plate. A subduction zone feature says
which side its overriding plate is on, in its ``gpml:subductionPolarity`` property, and
:meth:`~pygplates.ResolvedTopologicalSharedSubSegment.get_overriding_and_subducting_plates` puts the two together:
::

   trench_section = resolved_sections[0]
   for shared_sub_segment in trench_section.get_shared_sub_segments():
       plates = shared_sub_segment.get_overriding_and_subducting_plates()
       if plates:
           overriding_plate, subducting_plate = plates
           print(overriding_plate.get_feature().get_name(), subducting_plate.get_feature().get_name())
       else:
           print(None)

   # None                       Only the south plate uses this piece.
   # North plate South plate
   # None                       Only the north plate uses this piece.

It returns ``None`` unless there is exactly one plate on each side (a network laid over a plate counts with it), and
``None`` if the polarity of the feature is not ``'Left'`` or ``'Right'``.

.. _pygplates_primer_topological_line_sections:

Topological lines as sections
"""""""""""""""""""""""""""""

A section of a plate can itself be a topological line. Here the trench is made of two lines that cross, and the two
plates use the topological line in place of the single trench feature:
::

   trench_west = create_line(
       pygplates.FeatureType.gpml_subduction_zone, 'Trench west', 0, [(-24, 105), (-26, 132)])
   trench_east = create_line(
       pygplates.FeatureType.gpml_subduction_zone, 'Trench east', 0, [(-26, 128), (-24, 155)])
   trench_line = pygplates.Feature.create_topological_feature(
       pygplates.FeatureType.gpml_subduction_zone,
       pygplates.GpmlTopologicalLine([
           pygplates.GpmlTopologicalSection.create(line, topological_geometry_type=pygplates.GpmlTopologicalLine)
           for line in (trench_west, trench_east)]),
       name='Trench line')

   line_snapshot = pygplates.TopologicalSnapshot(
       [trench_west, trench_east, trench_line, north_edge, south_edge,
        create_plate('North plate', 0, [trench_line, north_edge]),
        create_plate('South plate', 801, [trench_line, south_edge])],
       rotation_model,
       10)

   for resolved_topology in line_snapshot.get_resolved_topologies():
       for sub_segment in resolved_topology.get_boundary_sub_segments():
           child_sub_segments = sub_segment.get_sub_segments()    # None unless the section is a topological line.
           print(
               resolved_topology.get_feature().get_name(),
               sub_segment.get_feature().get_name(),
               type(sub_segment.get_topological_section()).__name__,
               [child.get_feature().get_name() for child in child_sub_segments] if child_sub_segments else None)

   # North plate Trench line ResolvedTopologicalLine ['Trench west', 'Trench east']
   # North plate North edge ReconstructedFeatureGeometry None
   # South plate Trench line ResolvedTopologicalLine ['Trench west', 'Trench east']
   # South plate South edge ReconstructedFeatureGeometry None

* The line is resolved first, and then it is used as a section like any other. Its sub-segment in a plate has
  *child* sub-segments, one for each part of the line that the plate uses.
  :meth:`pygplates.ResolvedTopologicalSharedSubSegment.get_sub_segments` does the same for a shared sub-segment.
* A plate ID on a topological line feature does not move the line, since each of its sections moves by itself (and
  the line above has none). For the plate ID at some place along the line, ask the feature of the child sub-segment
  there.
  :attr:`pygplates.PlateBoundaryStatistic.boundary_feature` is that feature, at each point of
  :ref:`pygplates_primer_plate_boundary_statistics`.
* A child has its own reversal flag, relative to the line, and the line's sub-segment has one relative to the
  boundary. Both are needed to know which way a child runs in the boundary.
* The subduction polarity is the exception.
  :meth:`~pygplates.ResolvedTopologicalSharedSubSegment.get_overriding_and_subducting_plates` reads it from the
  feature of the shared sub-segment, which is the topological line and not a child. (A child can run either way along
  the line, so its left and right are not those of the line.) The trench line above has no polarity, so the method
  returns ``None`` for it.
* The resolved line itself is only in the list from :meth:`pygplates.TopologicalSnapshot.get_resolved_topologies` when
  :class:`pygplates.ResolveTopologyType.line <pygplates.ResolveTopologyType>` is asked for.

.. _pygplates_primer_topology_gaps_and_overlaps:

Gaps and overlaps
"""""""""""""""""

.. note:: The following sample code looks for gaps and overlaps:

   * :ref:`pygplates_detect_topology_gaps_and_overlaps`

When the plates and networks of a model cover the globe and fit together, each side of every shared sub-segment has
one plate on it, or one network, or one of each (a network usually lies over a plate). So count the plates, and the
networks, on each side of each shared sub-segment, with
:meth:`pygplates.ResolvedTopologicalSharedSubSegment.get_sharing_resolved_topology_on_left_flags` to tell the sides
apart:

* Two or more plates on one side, or two or more networks, *overlap*.
* A side with neither has a *gap* beside it. The exception is a shared sub-segment that only networks share. Where a
  network lies over a plate, the plate is on both sides of the network's edge but does not share it, so one side only
  looks empty. Test a point just off that side with :meth:`pygplates.TopologicalSnapshot.get_point_locations`, which
  searches every plate and network. The sample code above does this, and says how far off the point must be.

Counting the sharing topologies without their sides is not enough. A trench whose overriding plate has a network lying
over it is shared by three topologies, with nothing wrong. And a shared sub-segment with two plates, both on the same
side, has an overlap on that side and a gap on the other.

To see a gap, give the north plate its own copy of the trench, half a degree north of the one that the south plate
uses:
::

   trench_copy = create_line(
       pygplates.FeatureType.gpml_subduction_zone, 'Trench copy', 0,
       [(-24.5, 105), (-24.5, 130), (-24.5, 155)])
   gap_snapshot = pygplates.TopologicalSnapshot(
       [trench, trench_copy, north_edge, south_edge,
        create_plate('North plate', 0, [trench_copy, north_edge]),
        south_plate],
       rotation_model,
       10)

   for resolved_section in gap_snapshot.get_resolved_topological_sections(same_order_as_topological_features=True):
       for shared_sub_segment in resolved_section.get_shared_sub_segments():
           # This model has no networks, so every sharing topology is a plate.
           on_left_flags = shared_sub_segment.get_sharing_resolved_topology_on_left_flags()
           print(
               resolved_section.get_feature().get_name(),
               on_left_flags.count(True), 'on the left,', on_left_flags.count(False), 'on the right')

   # Trench 0 on the left, 1 on the right
   # Trench copy 1 on the left, 0 on the right
   # North edge 0 on the left, 1 on the right
   # South edge 1 on the left, 0 on the right

The trench has no plate on its left (its north side), and the copy has none on its right. The sliver between them
belongs to no plate.

* **A regional model has an outer edge.** The north edge and the south edge above each have a side with no plate, and
  that is correct. Only in a global model is every such side a gap.
* **Two identical lines look like a gap.** If each of two neighbouring plates uses its own copy of the same line then
  each copy has a plate on one side only, as above, even though nothing is visibly wrong. The numbers are wrong,
  though. The length of the boundary is counted twice,
  :meth:`~pygplates.ResolvedTopologicalSharedSubSegment.get_overriding_and_subducting_plates` returns ``None`` along
  both copies, and :ref:`pygplates_primer_plate_boundary_statistics` has points along both copies, each with a plate
  on both sides (since a side that no sharing topology is on is searched for among all the resolved topologies).
* **A missing section is a different problem.** Without the north edge, the north plate above still resolves, from
  the trench alone, as a sliver along it:
  ::

     sliver_snapshot = pygplates.TopologicalSnapshot([trench, north_plate], rotation_model, 10)
     sliver = sliver_snapshot.get_resolved_topologies()[0]
     print(
         len(sliver.get_boundary_sub_segments()),
         round(sliver.get_resolved_boundary().get_area() * pygplates.Earth.mean_radius_in_kms ** 2))

     # 1 628151       One sub-segment, and about a twentieth of the area of the north plate.

  Comparing the sub-segments of a resolved topology with the sections of its feature, or its area with the area at a
  neighbouring time, finds these. A topology that is missing from the resolved topologies altogether, at a time
  inside its valid time, could not make a polygon.

.. _pygplates_primer_plate_boundary_statistics:

Plate boundary statistics
^^^^^^^^^^^^^^^^^^^^^^^^^

.. note:: The following sample codes use plate boundary statistics:

   * :ref:`pygplates_find_divergence_at_subduction_zones_and_convergence_at_ridges`
   * :ref:`pygplates_sample_intra-plate_strain_rates_at_subduction_zones`
   * :ref:`pygplates_find_distance_and_strain_rate_along_subduction_zones`

:meth:`pygplates.TopologicalSnapshot.calculate_plate_boundary_statistics` generates statistics at uniformly spaced
points along the plate boundaries of a topological snapshot. For example, to generate statistics at points spaced 1
degree apart (along all plate boundaries):
::

   uniform_point_spacing_radians = math.radians(1)
   plate_boundary_stats = topological_snapshot.calculate_plate_boundary_statistics(uniform_point_spacing_radians)

You can also restrict which plate boundaries to generate points along, using the *boundary_section_filter* argument.
It can be a feature type, or a list of feature types. For example, to generate points only along subduction zones and
mid-ocean ridges:
::

   plate_boundary_stats = topological_snapshot.calculate_plate_boundary_statistics(
       uniform_point_spacing_radians,
       boundary_section_filter=[
           pygplates.FeatureType.gpml_subduction_zone,
           pygplates.FeatureType.gpml_mid_ocean_ridge])

It can also be a function, to define your own criteria. The function accepts a single argument of type
:class:`pygplates.ResolvedTopologicalSection`, and returns ``True`` if uniform points should be generated along that
boundary section. For example, the equivalent of the above example (generating points only along subduction zones and
mid-ocean ridges) would be:
::

   def boundary_section_filter_function(resolved_topological_section):
       feature_type = resolved_topological_section.get_feature().get_feature_type()
       return (feature_type == pygplates.FeatureType.gpml_subduction_zone or
               feature_type == pygplates.FeatureType.gpml_mid_ocean_ridge)

   plate_boundary_stats = topological_snapshot.calculate_plate_boundary_statistics(
       uniform_point_spacing_radians,
       boundary_section_filter=boundary_section_filter_function)

.. note:: You can also group the uniform points with the
   :class:`shared sub-segment <pygplates.ResolvedTopologicalSharedSubSegment>` that they came from, by setting the
   *return_shared_sub_segment_dict* argument to ``True`` (see :ref:`pygplates_primer_plate_boundary_left_right`).

Each point gets its own statistic, represented by a :class:`pygplates.PlateBoundaryStatistic`. For example, to query
the locations of the uniformly spaced points, and their convergence velocity magnitudes and obliquities:
::

   for stat in plate_boundary_stats:
       boundary_point = stat.boundary_point
       if stat.convergence_velocity is not None:  # make sure the left and right plates exist
           convergence_velocity_magnitude = stat.convergence_velocity_magnitude
           convergence_velocity_obliquity = stat.convergence_velocity_obliquity

There are many other statistics, such as:

* the plate *boundary* velocity, and the plate boundary *normal* direction,
* the left and right plate velocities, and the left and right plate strain rates,
* the left and right plate identifiers (ie, which plate, or deforming network, is left and right of the point), and
* the distance to the ends of the boundary section (containing the point).

.. _pygplates_primer_plate_boundary_left_right:

Left and right plates
"""""""""""""""""""""

The points are generated along the :ref:`shared sub-segments <pygplates_primer_shared_sub_segments>`, so in a model
that fits together each part of each boundary gets its points once, with a plate on each side. A sub-segment that
only networks share gets no points unless ``include_network_boundaries=True``. *Left* and *right* are the two sides
when following
the points of the shared sub-segment. That is the direction of the geometry of the section's feature or, for a section
that is a topological line, the direction of the resolved line (in which a child sub-segment can run either way).
:attr:`pygplates.PlateBoundaryStatistic.boundary_normal` points to the left. For the trench of
:ref:`pygplates_primer_topological_features`, which goes from west to east:
::

   trench_stats = topological_snapshot.calculate_plate_boundary_statistics(
       math.radians(5),
       boundary_section_filter=pygplates.FeatureType.gpml_subduction_zone)

   for stat in trench_stats:
       left_plate = stat.left_plate.located_in_resolved_boundary()
       right_plate = stat.right_plate.located_in_resolved_boundary()
       print('{:.1f} {:.0f} {} {} {:.1f} {:.0f}'.format(
           stat.boundary_point.to_lat_lon()[1],
           math.degrees(stat.boundary_normal_azimuth),
           left_plate.get_feature().get_name() if left_plate else None,
           right_plate.get_feature().get_name() if right_plate else None,
           stat.convergence_velocity_signed_magnitude,
           math.degrees(stat.convergence_velocity_obliquity)))

   # 112.3 2 None South plate nan nan
   # 117.8 360 North plate South plate 64.7 25
   # 123.4 357 North plate South plate 63.7 26
   # 128.9 355 North plate South plate 62.3 26
   # 134.4 3 North plate South plate 60.5 16
   # 139.9 1 North plate South plate 58.2 17
   # 145.5 359 North plate None nan nan

* The result is one list of every point, section by section in the order of the sections' features (across all the
  files), and along each section from its start to its end. So the points above go from west to east along the trench.
  With ``return_shared_sub_segment_dict=True`` the result is a ``dict`` from each shared sub-segment to the list of
  its points, in the same order. A piece that is too short to get a point is not in the ``dict``.
* The normal points north (an azimuth near 0 or 360 degrees), towards the north plate on the left.
* :attr:`~pygplates.PlateBoundaryStatistic.left_plate` and :attr:`~pygplates.PlateBoundaryStatistic.right_plate` are
  each a :class:`pygplates.TopologyPointLocation`. Each comes from the resolved topologies that share the boundary on
  that side of the point: the network if a network shares the boundary there, and otherwise the plate. A network
  shares a boundary only if the boundary line is also one of the sections of the network's own boundary. A network
  that merely overlaps the boundary is not returned (the plate is). To find one, give points to
  :meth:`pygplates.TopologicalSnapshot.get_point_locations`, which returns a network in preference to a plate that it
  lies over (see :ref:`pygplates_primer_partition_many_points`). On a side where no topology shares the boundary, the
  plate or network just beside the boundary is returned, if there is one.
* The first and last points are on the pieces of the trench that only one plate uses. With no plate on one side,
  :meth:`~pygplates.TopologyPointLocation.not_located_in_resolved_topology` is ``True`` for that side, its velocity
  and the convergence velocity are ``None``, and the numbers that depend on them are ``float('nan')``. Test those with
  ``math.isnan()``, since a NaN is not equal to anything, itself included.
* Swapping the order of the trench's points swaps left and right, and turns the normal to point south. The convergence
  values stay the same, as the next section explains.

.. _pygplates_primer_plate_boundary_obliquity:

Convergence and obliquity
"""""""""""""""""""""""""

:attr:`pygplates.PlateBoundaryStatistic.convergence_velocity` is the velocity of the right plate relative to the left
plate, which is the right plate's velocity minus the left plate's (see :ref:`pygplates_primer_velocity_anchor_plate`).
Every *obliquity* is the angle from the boundary normal (:attr:`~pygplates.PlateBoundaryStatistic.boundary_normal`) to
a velocity. It is positive clockwise (looking down on the globe), and in the range :math:`[-\pi, \pi]`:
::

       normal (towards the left plate)
          ^
          |   /  velocity
          |  /
          | /    obliquity = +30 degrees
          |/
   -------+-------> direction of the boundary
      (right plate on this side)

* An obliquity between -90 and 90 degrees means that the velocity points towards the left plate. For
  :attr:`~pygplates.PlateBoundaryStatistic.convergence_velocity_obliquity`, the obliquity of the convergence velocity,
  that is the right plate closing on the left plate, so the plates are *converging*. Beyond 90 degrees they are
  *diverging*.
* :attr:`~pygplates.PlateBoundaryStatistic.convergence_velocity_signed_magnitude` puts that in one number. It is
  positive when converging and negative when diverging.
  :attr:`~pygplates.PlateBoundaryStatistic.convergence_velocity_magnitude` is never negative.
* :attr:`~pygplates.PlateBoundaryStatistic.convergence_velocity_orthogonal` is the magnitude times the cosine of the
  obliquity, which is the rate of closing across the boundary (negative when opening).
  :attr:`~pygplates.PlateBoundaryStatistic.convergence_velocity_parallel` is the magnitude times the sine, which is
  the rate of slip along it.
* Convergence does not depend on the direction of the line. Swapping the two plates negates the convergence velocity,
  and the normal turns around with it, so the angle between them does not change.
* The velocity of one plate is a different matter. When
  :attr:`~pygplates.PlateBoundaryStatistic.left_plate_velocity_obliquity` is within 90 degrees of zero, the left
  plate's velocity points into the left plate. When
  :attr:`~pygplates.PlateBoundaryStatistic.right_plate_velocity_obliquity` is within 90 degrees of zero, the right
  plate's velocity points towards the left plate. Neither says whether a plate moves towards the boundary or away from
  it: both velocities are relative to the anchor plate, and the boundary can move too. For a plate's motion relative
  to the boundary, subtract :attr:`~pygplates.PlateBoundaryStatistic.boundary_velocity` from the plate's velocity.
* ``boundary_velocity`` is the velocity of the boundary line itself, from the feature of the section at that point. It
  is how fast a trench advances or retreats.
* An obliquity is zero when its velocity is zero.

At the fourth point above, the south plate moves at 62.3 km/Myr, 26 degrees clockwise of the normal, and the north
plate and the trench do not move:
::

   stat = trench_stats[3]
   print(stat.left_plate_velocity_magnitude, stat.boundary_velocity_magnitude)    # 0.0 0.0
   print(round(stat.right_plate_velocity_magnitude, 1))                           # 62.3
   print(round(stat.convergence_velocity_orthogonal, 1))                          # 55.8 towards the trench
   print(round(stat.convergence_velocity_parallel, 1))                            # 27.7 along it

.. note:: Velocities are in kilometres per million years, and over the 1 Myr up to the reconstruction time, unless
   the arguments described in :ref:`pygplates_primer_velocity_units` and
   :ref:`pygplates_primer_velocity_time_interval` say otherwise.

.. _pygplates_primer_exporting_resolved_topologies:

Exporting resolved topologies
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

:meth:`pygplates.TopologicalSnapshot.export_resolved_topologies` writes the resolved topologies to a file, and
:meth:`~pygplates.TopologicalSnapshot.export_resolved_topological_sections` writes the shared sub-segments. The file
format comes from the filename extension (``.shp``, ``.geojson`` or ``.json``, ``.gmt`` and ``.xy``):
::

   topological_snapshot.export_resolved_topologies('resolved_topologies_10Ma.geojson')
   topological_snapshot.export_resolved_topological_sections('resolved_sections_10Ma.geojson')

* The files hold geometries at the reconstruction time. Like any reconstruction export, they are for plotting, and
  should not be loaded back as features to reconstruct (see
  :ref:`pygplates_primer_exporting_reconstructed_geometries`). GPML is not an export format here. To write resolved
  features to a ``.gpml`` file, put the feature that each resolved topology returns from
  :meth:`pygplates.ResolvedTopologicalBoundary.get_resolved_feature` in a :class:`pygplates.FeatureCollection` and
  write that. The sample code :ref:`pygplates_detect_topology_gaps_and_overlaps` does so with the features of shared
  sub-segments (:meth:`pygplates.ResolvedTopologicalSharedSubSegment.get_resolved_feature`).
* Both methods take the types to export, as :meth:`~pygplates.TopologicalSnapshot.get_resolved_topologies` and
  :meth:`~pygplates.TopologicalSnapshot.get_resolved_topological_sections` do, and both write in the order of the
  topological features.
* A section that came from a topological line is written as its child sub-segments, each with the properties of its
  own feature. Pass ``export_topological_line_sub_segments=False`` to write one geometry, with the properties of the
  topological line.

.. _pygplates_primer_resolve_topologies_function:

The resolve_topologies function
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

:func:`pygplates.resolve_topologies` resolves at one time in one call. It either writes files or appends to lists,
depending on whether it is given filenames or lists:
::

   resolved_topologies = []
   resolved_sections = []
   pygplates.resolve_topologies(
       topological_features, rotation_model, resolved_topologies, 10, resolved_sections)
   print(len(resolved_topologies), len(resolved_sections))    # 2 3

The lists are appended to, and not cleared first. Both are in the order of the topological features. The function
reads its files, and builds a rotation model if it is not given one, each time it is called. So prefer a
:class:`pygplates.TopologicalModel` when resolving at more than one time: it reads its input once, and it keeps the
snapshots that it has made.
