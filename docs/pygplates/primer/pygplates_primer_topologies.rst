.. _pygplates_primer_topologies:

Topologies
----------

This section covers topologies in pyGPlates: what a topological feature is, resolving topologies at a reconstruction
time, the resolved plates, networks and lines and the sub-segments that they are made of, the boundaries that they
share, plate boundary statistics (with the left and right plate convention), and reconstructing geometries through
topologies over a span of time.

.. contents::
   :local:
   :depth: 4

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

A section can also be a point feature. A point is not intersected with anything. It is joined to its neighbours by
straight lines.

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
* **Resolving does not report problems.** A topology outside its valid time is not resolved. A section that cannot be
  found, or is outside its own valid time, is left out, and the boundary is closed with the sections that remain. So
  is a section whose feature ID belongs to more than one loaded feature, as happens when the same file is given
  twice. If
  they cannot make a polygon then there is no resolved topology at all. None of this raises an error, or prints a
  warning (see :ref:`pygplates_primer_topology_gaps_and_overlaps` for how to look for it).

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
* The rotation model is a :class:`pygplates.RotationModel`, or the rotation files,
  :class:`features <pygplates.Feature>` or :class:`feature collections <pygplates.FeatureCollection>` that one is
  created from.

::

   rotation_model = pygplates.RotationModel('rotations.rot')
   topological_model = pygplates.TopologicalModel('topologies.gpml', rotation_model)

   # Alternatively, pass the rotation filenames (or features) directly into the topological model.
   topological_model = pygplates.TopologicalModel('topologies.gpml', 'rotations.rot')

You can also control *how* topologies are resolved, using a :class:`pygplates.ResolveTopologyParameters`. Currently
these parameters only affect deforming networks (see :ref:`pygplates_primer_strain_rate_clamping`,
:ref:`pygplates_primer_strain_rate_smoothing` and :ref:`pygplates_primer_exponential_rift_stretching_profile`). The
*default_resolve_topology_parameters* argument specifies them for all of the topological features. To override the
default parameters for one topological entry (eg, a file, a feature collection or a feature), specify a 2-tuple of
(topological entry, :class:`pygplates.ResolveTopologyParameters`) instead of just the topological entry.

A topological model can:

* Create a :ref:`pygplates_primer_topological_snapshot` at a reconstruction time.
* :ref:`pygplates_primer_topologically_reconstruct_geometries` over a time range.

.. _pygplates_primer_topological_snapshot:

Topological snapshot
""""""""""""""""""""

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

.. note:: It is more efficient to generate snapshots from a :class:`pygplates.TopologicalModel` than to create each
   one with ``pygplates.TopologicalSnapshot(...)``, for two reasons. A topological model only needs to read and parse
   the input topological and rotation features once, rather than at each time step. And it caches its topological
   snapshots internally, so requesting the same snapshot again (at the same reconstruction time) does not require the
   topologies to be resolved again.

Do not modify the features while a topological model is using them. The model does not copy them, and whether a
snapshot shows a change depends on which snapshots the model created before the change. Create a new topological model
after modifying features.

A topological snapshot can:

* Return its :ref:`resolved topologies <pygplates_primer_resolved_topologies>`, and the
  :ref:`sub-segments <pygplates_primer_boundary_sub_segments>` that each one is made of.
* Return the :ref:`boundaries that they share <pygplates_primer_shared_sub_segments>`, which is also how to find
  :ref:`gaps and overlaps <pygplates_primer_topology_gaps_and_overlaps>`.
* Find the resolved topology that contains each of many points (see :ref:`pygplates_primer_partition_many_points`),
  and the velocity (see :ref:`pygplates_primer_point_velocities_topologies`) and the strain rate (see
  :ref:`pygplates_primer_strain_rate_methods`) at each.
* Generate :ref:`pygplates_primer_plate_boundary_statistics` (such as convergence and divergence) along plate
  boundaries.
* :ref:`Export <pygplates_primer_exporting_resolved_topologies>` its resolved topologies to files.

A single function can be used in place of a snapshot (see :ref:`pygplates_primer_resolve_topologies_function`).

.. _pygplates_primer_resolved_topologies:

Resolved topologies
'''''''''''''''''''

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
* **Which order.** Pass ``same_order_as_topological_features=True`` to get the order of the topological features
  (across all the files). Do not rely on the order otherwise.
* **Which objects are equal.** A snapshot resolves its topologies once, when it is created. Each call of
  ``get_resolved_topologies()`` then returns new Python objects for those same resolved topologies, and so does any
  other method that returns one of them (``get_sharing_resolved_topologies()`` is one that comes up later). Two
  objects for the same resolved topology compare equal (``==``, though not ``is``) and have the same hash, whichever
  calls they came from, so a resolved topology can be a key of a ``dict``. Sub-segments and shared sub-segments
  compare in the same way, with one exception that is described in :ref:`pygplates_primer_shared_sub_segments`.

  Objects from two different snapshots are never equal, even if both snapshots resolved the same features at the same
  time. So whether two calls of ``topological_model.topological_snapshot(10)`` give equal objects depends on whether
  the model returns the same snapshot both times:

  * By default it does, because a topological model keeps every snapshot that it creates.
  * A model created with the *topological_snapshot_cache_size* argument keeps only that number of snapshots: those of
    the times that were asked for most recently (:meth:`pygplates.TopologicalModel.reconstruct_geometry` asks for one
    at each of its time steps). After the snapshot at 10 Ma has been dropped, the next call creates a new one, which
    resolves the topologies again. The new objects have the same geometries, but they are not equal to the objects
    that were returned before, which remain usable.

  Objects from two models are never equal, and nor are those from two snapshots created directly with
  ``pygplates.TopologicalSnapshot(...)``, or from two calls of :func:`pygplates.resolve_topologies`.

The three resolved classes have these methods in common:

* ``get_feature()`` returns the topological feature. Its name, plate ID and feature type come from there.
* ``get_resolved_geometry()`` returns the resolved geometry. It is a polygon for a plate and for a network, where it
  is also called ``get_resolved_boundary()``, and a polyline for a line, where it is also called
  ``get_resolved_line()``.
* ``get_resolved_feature()`` returns a new feature, with a new feature ID. It is like the topological feature, but
  holds the resolved geometry. It is meant to be written to a file. Its geometry is at the reconstruction time and not
  at present day, so it must not be reconstructed again, or reverse reconstructed.
* ``get_resolved_geometry_points()`` and ``get_resolved_geometry_point_velocities()`` are described in
  :ref:`pygplates_primer_resolved_topology_velocities`.

A resolved plate or network can also be asked about a point inside it, with ``get_point_location()``,
``get_point_velocity()``, ``get_point_strain_rate()`` and ``reconstruct_point()``. With more than a few points it is
quicker to ask the snapshot about all of them at once (see :ref:`pygplates_primer_partition_many_points`,
:ref:`pygplates_primer_point_velocities_topologies` and :ref:`pygplates_primer_strain_rate_methods`). A network also
has its rigid blocks and its triangulation (see :ref:`pygplates_primer_deformation`).

.. _pygplates_primer_boundary_sub_segments:

Boundary sub-segments
'''''''''''''''''''''

A resolved topology remembers which part of each section it used. Each part is a
:class:`pygplates.ResolvedTopologicalSubSegment`, returned by ``get_boundary_sub_segments()`` for a plate or a
network, and by ``get_line_sub_segments()`` for a line:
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
  ``was_geometry_reversed_in_topology()`` says whether the boundary runs through the sub-segment the other way. To
  walk around a boundary, reverse the points of each sub-segment that has the flag set, for example with
  ``pygplates.PolylineOnSphere(sub_segment.get_resolved_geometry()[::-1])``.
* **One section, a different sub-segment in each plate.** The trench is a section of both plates, but each plate uses
  its own part of it. A sub-segment is the part of a section between the two places where the neighbouring sections of
  that plate cross it (see :ref:`pygplates_primer_topological_features`), and the trench has a different neighbour in
  each plate: the north edge in the north plate, and the south edge in the south plate. The south edge has moved with
  plate 801, so at 10 Ma it crosses the trench further west than the north edge does. So the sub-segment of the trench
  in the south plate runs from longitude 109.5 to 145.2, and its sub-segment in the north plate runs from 112.9 to
  147.1.
* **Three geometries, one feature.** ``get_resolved_geometry()`` is the part that was used.
  ``get_topological_section_geometry()`` is the whole section, reconstructed. ``get_feature()`` is the feature of the
  section, whose geometry is the whole section at *present day*. Use ``get_resolved_feature()`` for a feature that
  holds only the part that was used, at the reconstruction time.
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
'''''''''''''''''''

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
* ``get_sharing_resolved_topology_on_left_flags()`` has a flag for each sharing topology. It says whether that
  topology is on the left of the piece, when following its points. The north plate is on the left of the trench here,
  since the trench goes from west to east. ``get_sharing_resolved_topology_geometry_reversal_flags()`` has the flags
  that ``was_geometry_reversed_in_topology()`` returns for the sub-segments.
* The *resolve_topological_section_types* argument decides which resolved topologies count as sharing: plates,
  networks or (by default) both. A line has no boundary, so ``pygplates.ResolveTopologyType.line`` raises
  ``ValueError`` there. The sections and their pieces are worked out separately for each of the three choices. So a
  piece that is returned for one choice never compares equal to a piece that is returned for another, even when both
  cover the same part of a section. The ``dict`` in :ref:`pygplates_primer_plate_boundary_left_right` has the pieces
  of the default choice as its keys.

The flags are what is needed to tell the overriding plate from the subducting plate. A subduction zone feature says
which side its overriding plate is on, in its ``gpml:subductionPolarity`` property, and
:meth:`pygplates.ResolvedTopologicalSharedSubSegment.get_overriding_and_subducting_plates` puts the two together:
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
'''''''''''''''''''''''''''''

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
* The subduction polarity is the exception. ``get_overriding_and_subducting_plates()`` reads it from the feature of
  the shared sub-segment, which is the topological line and not a child. (A child can run either way along the line,
  so its left and right are not those of the line.) The trench line above has no polarity, so the method returns
  ``None`` for it.
* The resolved line itself is only in the list from ``get_resolved_topologies()`` when
  ``pygplates.ResolveTopologyType.line`` is asked for.

.. _pygplates_primer_topology_gaps_and_overlaps:

Gaps and overlaps
'''''''''''''''''

.. note:: The following sample code looks for gaps and overlaps:

   * :ref:`pygplates_detect_topology_gaps_and_overlaps`

When the plates of a model cover the globe and fit together, every shared sub-segment is shared by exactly two
resolved topologies, one on each side. A shared sub-segment with one topology has a gap, or another plate lying over
it, on its other side. One with three or more has plates that overlap along it (a network laid over a plate is not
an error, and is avoided by asking for one type with *resolve_topological_section_types*). So counting the sharing
topologies finds the places where a model does not fit together. To
see it, give the north plate its own copy of the trench, half a degree north of the one that the south plate uses:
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
           print(
               resolved_section.get_feature().get_name(),
               len(shared_sub_segment.get_sharing_resolved_topologies()))

   # Trench 1
   # Trench copy 1
   # North edge 1
   # South edge 1

Neither trench is shared by two plates any more, and the sliver between them belongs to no plate.

* **A regional model has an outer edge.** The north edge and the south edge above have one plate each, and that is
  correct. Only in a global model does every count other than two point to a problem.
* **Two identical lines look like a gap.** If each of two neighbouring plates uses its own copy of the same line then
  each copy has one plate, as above, even though nothing is visibly wrong. The numbers are wrong, though. The length
  of the boundary is counted twice, ``get_overriding_and_subducting_plates()`` returns ``None`` along both copies, and
  :ref:`pygplates_primer_plate_boundary_statistics` has points along both copies, each with a plate on both sides
  (since a side that no sharing topology is on is searched for among all the resolved topologies).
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
'''''''''''''''''''''''''

.. note:: The following sample codes use plate boundary statistics:

   * :ref:`pygplates_find_divergence_at_subduction_zones_and_convergence_at_ridges`
   * :ref:`pygplates_sample_intra-plate_strain_rates_at_subduction_zones`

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

There are many other :class:`statistics <pygplates.PlateBoundaryStatistic>`, such as:

* the plate *boundary* velocity, and the plate boundary *normal* direction,
* the left and right plate velocities, and the left and right plate strain rates,
* the left and right plate identifiers (ie, which plate, or deforming network, is left and right of the point), and
* the distance to the ends of the boundary section (containing the point).

.. _pygplates_primer_plate_boundary_left_right:

Left and right plates
*********************

The points are generated along the :ref:`shared sub-segments <pygplates_primer_shared_sub_segments>`, so in a model
that fits together each part of each boundary gets its points once, with a plate on each side. A sub-segment that
only networks share gets no points unless ``include_network_boundaries=True``. *Left* and *right* are the two sides
when following
the points of the shared sub-segment. That is the direction of the geometry of the section's feature or, for a section
that is a topological line, the direction of the resolved line (in which a child sub-segment can run either way).
:attr:`pygplates.PlateBoundaryStatistic.boundary_normal` points to the left. For the trench of
:ref:`pygplates_primer_topological_features`, which goes from west to east:
::

   stats_of_shared_sub_segments = topological_snapshot.calculate_plate_boundary_statistics(
       math.radians(5),
       boundary_section_filter=pygplates.FeatureType.gpml_subduction_zone,
       return_shared_sub_segment_dict=True)

   # Visit the pieces of the trench from its start to its end. A piece too short to get a point is not in the dict.
   trench_stats = []
   for shared_sub_segment in trench_section.get_shared_sub_segments():
       trench_stats.extend(stats_of_shared_sub_segments.get(shared_sub_segment, []))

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

* The result is one list of every point by default. With ``return_shared_sub_segment_dict=True`` it is a ``dict``
  from each shared sub-segment to the list of its points, which run from the start of the piece to its end. That is
  used here to get the points in order along the trench.
* The normal points north (an azimuth near 0 or 360 degrees), towards the north plate on the left.
* :attr:`pygplates.PlateBoundaryStatistic.left_plate` and :attr:`pygplates.PlateBoundaryStatistic.right_plate` are
  each a :class:`pygplates.TopologyPointLocation`. Each is found in one or two steps:

  #. The topologies that share the sub-segment, and are on that side of it, are tested to see whether they contain the
     point. Networks are tested before plates, so a network is preferred to a plate that it lies over.
  #. Only if none of them contains the point are all the resolved topologies of the snapshot tested, again networks
     before plates, with the point moved about 90 metres to that side of the boundary.

  A plate that shares the sub-segment is found in the first step, so the second step is not reached on its side. A
  network is therefore returned in place of that plate only if it shares the sub-segment too, which requires the
  boundary line to be one of the network's own sections. Take a network that lies across the boundary between two
  plates, over a part of each, and has only sections of its own. It contains the points beside the boundary, but it is
  not returned on either side: the two plates are. To find such a network, give points to
  :meth:`pygplates.TopologicalSnapshot.get_point_locations`, which tests all the resolved topologies, networks first
  (see :ref:`pygplates_primer_partition_many_points`).
* The first and last points are on the pieces of the trench that only one plate uses. With no plate on one side,
  ``not_located_in_resolved_topology()`` is ``True`` for that side, its velocity and the convergence velocity are
  ``None``, and the numbers that depend on them are ``float('nan')``. Test those with ``math.isnan()``, since a NaN is
  not equal to anything, itself included.
* Swapping the order of the trench's points swaps left and right, and turns the normal to point south. The convergence
  values stay the same, as the next section explains.

.. _pygplates_primer_plate_boundary_obliquity:

Convergence and obliquity
*************************

:attr:`pygplates.PlateBoundaryStatistic.convergence_velocity` is the velocity of the right plate relative to the left
plate, which is the right plate's velocity minus the left plate's (see :ref:`pygplates_primer_velocity_anchor_plate`).
Every *obliquity* is the angle from the boundary normal (:attr:`pygplates.PlateBoundaryStatistic.boundary_normal`) to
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
  :attr:`pygplates.PlateBoundaryStatistic.convergence_velocity_obliquity`, the obliquity of the convergence velocity,
  that is the right plate closing on the left plate, so the plates are *converging*. Beyond 90 degrees they are
  *diverging*.
* :attr:`pygplates.PlateBoundaryStatistic.convergence_velocity_signed_magnitude` puts that in one number. It is
  positive when converging and negative when diverging.
  :attr:`pygplates.PlateBoundaryStatistic.convergence_velocity_magnitude` is never negative.
* :attr:`pygplates.PlateBoundaryStatistic.convergence_velocity_orthogonal` is the magnitude times the cosine of the
  obliquity, which is the rate of closing across the boundary (negative when opening).
  :attr:`pygplates.PlateBoundaryStatistic.convergence_velocity_parallel` is the magnitude times the sine, which is the
  rate of slip along it.
* Convergence does not depend on the direction of the line. Swapping the two plates negates the convergence velocity,
  and the normal turns around with it, so the angle between them does not change.
* The velocity of one plate is a different matter.
  :attr:`pygplates.PlateBoundaryStatistic.left_plate_velocity_obliquity` within 90 degrees of zero means that the
  left plate is moving away from the boundary. For
  :attr:`pygplates.PlateBoundaryStatistic.right_plate_velocity_obliquity` it means that the right plate is moving
  towards the boundary.
* :attr:`pygplates.PlateBoundaryStatistic.boundary_velocity` is the velocity of the boundary line itself, from the
  feature of the section at that point. It is how fast a trench advances or retreats.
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
'''''''''''''''''''''''''''''

:meth:`pygplates.TopologicalSnapshot.export_resolved_topologies` writes the resolved topologies to a file, and
:meth:`pygplates.TopologicalSnapshot.export_resolved_topological_sections` writes the shared sub-segments. The file
format comes from the filename extension (``.shp``, ``.geojson`` or ``.json``, ``.gmt`` and ``.xy``):
::

   topological_snapshot.export_resolved_topologies('resolved_topologies_10Ma.geojson')
   topological_snapshot.export_resolved_topological_sections('resolved_sections_10Ma.geojson')

* The files hold geometries at the reconstruction time. Like any reconstruction export, they are for plotting, and
  should not be loaded back as features to reconstruct (see
  :ref:`pygplates_primer_exporting_reconstructed_geometries`). GPML is not an export format here. To write resolved
  features to a ``.gpml`` file, put each ``get_resolved_feature()`` in a :class:`pygplates.FeatureCollection` and
  write that, as :ref:`pygplates_detect_topology_gaps_and_overlaps` does.
* Both methods take the types to export, as ``get_resolved_topologies()`` and
  ``get_resolved_topological_sections()`` do, and both write in the order of the topological features.
* A section that came from a topological line is written as its child sub-segments, each with the properties of its
  own feature. Pass ``export_topological_line_sub_segments=False`` to write one geometry, with the properties of the
  topological line.

.. _pygplates_primer_resolve_topologies_function:

The resolve_topologies function
'''''''''''''''''''''''''''''''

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

.. _pygplates_primer_topologically_reconstruct_geometries:

Topologically reconstruct geometries
""""""""""""""""""""""""""""""""""""

.. note:: The following sample codes use topological reconstruction:

   * :ref:`pygplates_reconstruct_strain_and_strain_rate`
   * :ref:`pygplates_reconstruct_crustal_thickness_and_tectonic_subsidence`

Usually features are reconstructed using a :class:`pygplates.ReconstructModel`, which relies only on the properties of
the features (such as their reconstruction plate IDs) to reconstruct them to past geological times (see
:ref:`pygplates_primer_reconstruction`).

An alternative approach is to use topologies (topological closed plate polygons and networks) to reconstruct an
initial geometry. In this case it is the topological plates and networks that determine how the geometry moves over
time. In other words, the geometry rigidly rotates when it is in rigid plates, and deforms when it is in deforming
networks.

.. contents::
   :local:
   :depth: 2

.. _pygplates_primer_what_is_topological_reconstruction:

What is topological reconstruction?
'''''''''''''''''''''''''''''''''''

Topological reconstruction is an incremental process. Each point in an initial geometry is reconstructed over a time
period by dividing that time period into a series of smaller time intervals. Within each time interval, the geometry
at the start of the interval is reconstructed to the end of the interval using the topologies that are resolved at the
start of the interval. Repeating this over the full time period gives a history of *reconstruction snapshots* of the
geometry, with each snapshot occupying a *time slot*.

The resolved topologies can change from one time interval to the next, such as plates splitting or merging, and
deforming networks appearing or disappearing. So at the start of each time interval, each point of the geometry is
tested to see which topological plate or network it lies within. Networks are given a higher priority, since they
typically overlay the rigid plates. Then each point is reconstructed over the time interval using the topological
plate (see :meth:`pygplates.ResolvedTopologicalBoundary.reconstruct_point`) or the topological network (see
:meth:`pygplates.ResolvedTopologicalNetwork.reconstruct_point`) that it lies within.

.. _pygplates_primer_what_is_topological_reconstruction_reconstruction_plate_id:

Reconstruction plate ID
***********************

Since topological reconstruction is performed using topologies, no feature properties are needed (in contrast with
non-topological reconstruction using a :class:`pygplates.ReconstructModel`). However, a geometry point might not
intersect any resolved topologies during a time interval. An optional reconstruction plate ID is then used to
*rigidly* reconstruct it over that time interval. And if a reconstruction plate ID was not provided then the point
does not move over that time interval.

.. note:: Some geometry points can fail to intersect topologies if the topologies are regional (instead of global), or
   if there are cracks between adjacent topologies (due to the way they were built).

.. _pygplates_primer_what_is_topological_reconstruction_deactivating_points:

Deactivating points
*******************

The history of reconstruction snapshots covers a time range, from an oldest time to a youngest time. The initial
geometry is provided at an *initial time*, which can be inside or outside that time range. Hence an initial geometry
can be topologically reconstructed forward in time, or backward in time, or both, depending on where the initial time
is in relation to the oldest and youngest times.

All geometry points are active at the initial time. They can then get progressively deactivated as they are
topologically reconstructed *away* from the initial time. A point that is deactivated becomes inactive, and is no
longer topologically reconstructed for the subsequent time slots (those *further* from the initial time):

* When reconstructed *forward* in time, points on oceanic crust get deactivated as they are subducted.
* When reconstructed *backward* in time, they get deactivated as they reach their time of appearance (at a mid-ocean
  ridge).

.. _pygplates_primer_using_topological_reconstruction:

Using topological reconstruction
''''''''''''''''''''''''''''''''

Topological reconstruction requires a :class:`pygplates.TopologicalModel` and a geometry. Currently the geometry can
only be one or more points. :meth:`pygplates.TopologicalModel.reconstruct_geometry` then generates a reconstructed
history of snapshots of the geometry points, and associated quantities (like velocity), and returns it as a
:class:`pygplates.ReconstructedGeometryTimeSpan`.

The examples in this section use the two plates of :ref:`pygplates_primer_topological_features`, where the south
plate moves north and is subducted at the trench. For example, to topologically reconstruct points from their initial
positions at 20 Ma to present day, in increments of 1 Myr:
::

   topological_model = pygplates.TopologicalModel(topological_features, rotation_model)

   # Six points on the south plate at 20 Ma, in a line that goes south from near the trench.
   points = [pygplates.PointOnSphere(latitude, 130) for latitude in (-27, -30, -33, -36, -40, -45)]

   reconstructed_geometry_time_span = topological_model.reconstruct_geometry(
       points,
       initial_time=20)

The initial points are not modified. The returned :class:`pygplates.ReconstructedGeometryTimeSpan` contains 21
reconstructed snapshots of the initial geometry in its history (at 20, 19, ... and 0 Ma). You can use it to query the
reconstructed geometry at any reconstruction time. For example, to query the reconstructed points at 10 Ma:
::

   reconstructed_points = reconstructed_geometry_time_span.get_geometry_points(10)

   if reconstructed_points:
       # Convert from a list of pygplates.PointOnSphere to a list of (latitude, longitude) tuples.
       reconstructed_lat_lons = [point.to_lat_lon() for point in reconstructed_points]

       print(len(reconstructed_lat_lons))    # 4, since two of the six points have been subducted by 10 Ma

.. seealso:: :ref:`pygplates_primer_reconstructed_geometry_time_span` for more details on querying reconstruction
   snapshots.

.. _pygplates_primer_using_topological_reconstruction_time_spans:

Time spans
**********

The time span of the snapshots is determined by the oldest and youngest times.

In the above example, the points were reconstructed *forward* in time (from 20 Ma to present day). So the oldest time
was 20 Ma and the youngest was 0 Ma.

You can also reconstruct *backward* in time. For example, to reconstruct from present day to 20 Ma, in increments of 1
Myr:
::

   reconstructed_geometry_time_span = topological_model.reconstruct_geometry(
       points,
       initial_time=0,
       oldest_time=20)

...where ``oldest_time`` needed to be specified explicitly, because otherwise it defaults to ``initial_time`` (which
in this example is present day).

.. note:: Even though the reconstruction is *backward* in time, the oldest and youngest times are still 20 Ma and 0
   Ma, respectively.

In the above cases, the youngest time defaults to present day. However you can explicitly set it using the
``youngest_time`` argument. For example, if you only want a history of snapshots from 20 Ma to 10 Ma (instead of 20 Ma
to present day):
::

   reconstructed_geometry_time_span = topological_model.reconstruct_geometry(
       points,
       initial_time=20,
       youngest_time=10)

It's also possible to reconstruct both *forward* and *backward* in time. This happens when the initial time is
*between* the oldest and youngest times. For example, if the initial points are at 10 Ma but you want a time range of
snapshots from 20 Ma to present day:
::

   reconstructed_geometry_time_span = topological_model.reconstruct_geometry(
       points,
       initial_time=10,
       oldest_time=20)

In this case, the initial points are reconstructed both *forward* in time from 10 Ma to present day **and** *backward*
in time from 10 Ma to 20 Ma (in order to generate all snapshots from 20 Ma to present day).

The initial time can also be *outside* the time range of the snapshots (for example, ``initial_time=0`` with
``oldest_time=20`` and ``youngest_time=10``). The points are then rigidly reconstructed, using the reconstruction
plate ID (see the next section), between the initial time and the nearest end of the time range, and topologically
reconstructed from there. Without a reconstruction plate ID they do not move outside the time range.

You can also choose the time interval between reconstruction snapshots using the ``time_increment`` argument (which
defaults to 1 Myr). The time increment, along with the oldest and youngest times, determines the time slots.

.. note:: ``oldest_time - youngest_time`` must be an integer multiple of ``time_increment``, otherwise ``ValueError``
   is raised.

If you choose a large time increment then the snapshots will be spaced farther apart, and the resulting reconstruction
accuracy will suffer. Another source of inaccuracy is that the initial time (of the initial geometry) is internally
snapped to the nearest time slot. For these reasons the time increment defaults to 1 Myr (which is typically the
smallest time resolution used in topological models).

.. _pygplates_primer_using_topological_reconstruction_reconstruction_plate_id:

Reconstruction plate ID
***********************

In the above cases, the geometry is already in the correct position at the initial time. In other words, the geometry
is a snapshot at the initial time. For example, it could be uniform points spread across the entire globe at the
initial time (and we want to see where they end up at other times). So the ``reconstruction_plate_id`` argument was
**not** specified.

However, if the geometry is a *present day* geometry localised to a specific plate (and the initial time is in the
past), then specifying a reconstruction plate ID will first rigidly reconstruct it to the initial time. That becomes
the snapshot at the initial time, before topological reconstruction into the other snapshots proceeds. For example,
if the geometry represents its present day position on plate *801* (and we're reconstructing *forward* in time from 20
Ma to present day) then:
::

   points_at_present_day = [pygplates.PointOnSphere(latitude, 130) for latitude in (-30, -35, -40, -45)]

   reconstructed_geometry_time_span = topological_model.reconstruct_geometry(
       points_at_present_day,
       initial_time=20,
       reconstruction_plate_id=801)

...will first rigidly reconstruct ``points_at_present_day`` from present day to 20 Ma using plate *801*, and then
topologically reconstruct them from 20 Ma to present day (generating snapshots at 1 Myr intervals).

.. note:: ``reconstruction_plate_id`` also has other purposes. For example, when
   :ref:`generating the history of snapshots
   <pygplates_primer_what_is_topological_reconstruction_reconstruction_plate_id>` and when
   :ref:`querying geometry points <pygplates_primer_reconstructed_geometry_time_span_geometry_points>`.

.. _pygplates_primer_using_topological_reconstruction_deactivating_points:

Deactivating points
*******************

By default, geometry points can get progressively deactivated as they are topologically reconstructed away from the
initial time. This is useful for points on *oceanic* crust, because that crust can get subducted, and it is typically
younger than continental crust. So oceanic points get deactivated as they are subducted going *forward* in time, and
as they reach their time of appearance (at mid-ocean ridges) going *backward* in time. This is the default behaviour,
and it works for both oceanic and continental crust.

To disable it, explicitly set the ``deactivate_points`` argument to ``None``. Then the points will always remain
active. This can be used (but is not necessary) when the points are all within the interior of *continents* (where
crust exists at present day and has existed for a long time). For example, to reconstruct *continental* points forward
in time from 20 Ma to present day (without attempting to deactivate any):
::

   reconstructed_geometry_time_span = topological_model.reconstruct_geometry(
       points,
       initial_time=20,
       deactivate_points=None)

You can also change *how* points are deactivated, by either:

* changing the parameters of the *default* deactivation algorithm, or
* implementing your own deactivation algorithm.

The *default* deactivation algorithm is implemented in
:class:`pygplates.ReconstructedGeometryTimeSpan.DefaultDeactivatePoints`. It deactivates a point that moves from one
plate (or network) to another when the velocity of the point changes by more than a threshold, and the point was close
enough to the boundary of the plate (or network) that it left. A smaller change of velocity is assumed to be a plate
that split, or two plates that joined, and the point remains active.

To use the *default* parameters of the *default* deactivation algorithm you don't need to specify the
``deactivate_points`` argument. For example, you can just call:
::

   topological_model.reconstruct_geometry(
       points,
       initial_time=20)

...since that is equivalent to calling:
::

   topological_model.reconstruct_geometry(
       points,
       initial_time=20,
       deactivate_points=pygplates.ReconstructedGeometryTimeSpan.DefaultDeactivatePoints())

However, you can change the parameters of the *default* deactivation algorithm. For example, when reconstructing
*oceanic* points (forward in time from 20 Ma to present day):
::

   reconstructed_geometry_time_span = topological_model.reconstruct_geometry(
       points,
       initial_time=20,
       deactivate_points=pygplates.ReconstructedGeometryTimeSpan.DefaultDeactivatePoints(
           # Choose our own parameters that are different than the defaults...
           threshold_velocity_delta=0.9,          # cms/yr
           threshold_distance_to_boundary=15,     # kms/myr
           deactivate_points_that_fall_outside_a_network=True))

You can also implement your own deactivation algorithm, by implementing your own class that inherits from
:class:`pygplates.ReconstructedGeometryTimeSpan.DeactivatePoints` and overrides its
:meth:`deactivate method <pygplates.ReconstructedGeometryTimeSpan.DeactivatePoints.deactivate>`.

.. note:: This is what the *default* deactivation algorithm does. In other words, the
   :class:`pygplates.ReconstructedGeometryTimeSpan.DefaultDeactivatePoints` class inherits from the
   :class:`pygplates.ReconstructedGeometryTimeSpan.DeactivatePoints` class.

.. seealso:: :class:`pygplates.ReconstructedGeometryTimeSpan.DeactivatePoints` for more details.

.. _pygplates_primer_reconstructed_geometry_time_span:

Reconstructed geometry time span
''''''''''''''''''''''''''''''''

A :class:`pygplates.ReconstructedGeometryTimeSpan` contains a history of reconstruction snapshots generated by
:meth:`pygplates.TopologicalModel.reconstruct_geometry`. The examples in this section use the first time span that was
generated above (the six points on the south plate, reconstructed from 20 Ma to present day):
::

   reconstructed_geometry_time_span = topological_model.reconstruct_geometry(
       points,
       initial_time=20)

Each snapshot stores the following quantities:

* :ref:`pygplates_primer_reconstructed_geometry_time_span_geometry_points`
* :ref:`pygplates_primer_reconstructed_geometry_time_span_velocities`
* :ref:`pygplates_primer_reconstructed_geometry_time_span_topology_locations`
* :ref:`pygplates_primer_reconstructed_geometry_time_span_strain_rates`
* :ref:`pygplates_primer_reconstructed_geometry_time_span_strains`
* :ref:`pygplates_primer_reconstructed_geometry_time_span_scalar_values`

  * :ref:`pygplates_primer_reconstructed_geometry_time_span_crustal_thickness_factors`
  * :ref:`pygplates_primer_reconstructed_geometry_time_span_tectonic_subsidence`

The history of snapshots is stored in time slots. They are defined by
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_time_span`, whose time range is determined by the *oldest_time*
and *youngest_time* arguments of :meth:`pygplates.TopologicalModel.reconstruct_geometry`. For example, to iterate over
the *stored* history of
:ref:`reconstructed geometry points <pygplates_primer_reconstructed_geometry_time_span_geometry_points>` (from oldest
time to youngest time):
::

   oldest_time, youngest_time, time_increment, num_time_slots = reconstructed_geometry_time_span.get_time_span()
   print(oldest_time, youngest_time, time_increment, num_time_slots)    # 20.0 0.0 1.0 21

   for time_slot in range(num_time_slots):
       reconstruction_time = oldest_time - time_slot * time_increment
       reconstructed_points = reconstructed_geometry_time_span.get_geometry_points(reconstruction_time)

However, you can query the snapshots at any *arbitrary* reconstruction time. It does not have to match a time slot.
And it can be outside the :meth:`time range <pygplates.ReconstructedGeometryTimeSpan.get_time_span>` of the snapshots
(although typically you would generate a time range that contains all desired reconstruction times). For times not
matching a time slot, the behaviour is defined separately for each snapshot quantity (see the sections below).

For example, to iterate over the reconstructed geometry points at 1 Myr intervals (from oldest time to youngest time)
*regardless* of the time slot intervals (which could be larger than 1 Myr):
::

   oldest_time, youngest_time, _, _ = reconstructed_geometry_time_span.get_time_span()
   reconstruction_time = oldest_time
   while reconstruction_time >= youngest_time:
       reconstructed_points = reconstructed_geometry_time_span.get_geometry_points(reconstruction_time)
       reconstruction_time -= 1.0

Each query of a quantity in a snapshot (such as the points or their velocities) returns ``None`` if *none* of the
points are active at the reconstruction time. Otherwise it returns a list of values, one for each point. Each query
has a ``return_inactive_points`` argument that decides which points are in the list:

* It defaults to ``False``, so that only quantities associated with *active* points are returned. The list then gets
  shorter as points are deactivated, and the index of a point in the list can change.
* If you set it to ``True`` then quantities associated with both *active* and *inactive* points are returned. Each
  inactive point will have a value of ``None`` (since quantities cannot be calculated at inactive points). The list
  then always has an entry for each point of the initial geometry, in the same order.

So ``return_inactive_points=True`` is useful when you need to keep track of points and their quantities over time,
since you can use point indices (an integer index into the points of the initial geometry), which is not possible
otherwise. For example, to find the maximum
:ref:`velocity <pygplates_primer_reconstructed_geometry_time_span_velocities>` of each point (in a geometry) over the
time range of the snapshots:
::

   import numpy as np

   # A NumPy array of zeros (one for each point, since initially all points are active).
   # This will get updated with the maximum velocity of each point (in the same order as the points).
   max_point_velocities = np.zeros(len(points))

   # Iterate over the time slots (20, 19, ..., 1, 0 Ma).
   oldest_time, youngest_time, time_increment, num_time_slots = reconstructed_geometry_time_span.get_time_span()
   for time_slot in range(num_time_slots):
       reconstruction_time = oldest_time - time_slot * time_increment

       # Get the velocity at each point (for each inactive point it will be 'None').
       reconstructed_velocities = reconstructed_geometry_time_span.get_velocities(
           reconstruction_time,
           return_inactive_points=True)

       # If all points are inactive (in the current time slot) then 'reconstructed_velocities' itself will be 'None'.
       #
       # Note: If it is 'None' then you could potentially finish here (because once all points are deactivated
       #       they can't be reactivated). However this depends on the order you visit the time slots. It's only
       #       possible if you start at the initial time (slot), which in our case happens to be the oldest time
       #       (since we're reconstructing *forward* in time from 20 Ma to present day).
       if reconstructed_velocities:
           # Iterate over all the points (some might be inactive).
           for point_index in range(len(points)):
               velocity = reconstructed_velocities[point_index]
               # If the current point is active (in the current time slot) then it will have a velocity.
               if velocity is not None:
                   # See if the velocity is the maximum for the current point over all time slots visited so far.
                   velocity_magnitude = velocity.get_magnitude()
                   if velocity_magnitude > max_point_velocities[point_index]:
                       max_point_velocities[point_index] = velocity_magnitude

   # Print out the maximum velocity of each geometry point.
   for point_index in range(len(points)):
       lat, lon = points[point_index].to_lat_lon()
       print('Max velocity of point initially at lat/lon ({:.0f}, {:.0f}) is {:.1f} km/Myr'.format(
           lat, lon, max_point_velocities[point_index]))

   # Max velocity of point initially at lat/lon (-27, 130) is 70.3 km/Myr
   # Max velocity of point initially at lat/lon (-30, 130) is 70.0 km/Myr
   # Max velocity of point initially at lat/lon (-33, 130) is 69.7 km/Myr
   # Max velocity of point initially at lat/lon (-36, 130) is 69.5 km/Myr
   # Max velocity of point initially at lat/lon (-40, 130) is 69.1 km/Myr
   # Max velocity of point initially at lat/lon (-45, 130) is 68.8 km/Myr

...where we've associated a (maximum) velocity with each initial geometry point (such that the maximum velocity, and
initial position, of any geometry point can be found using its ``point_index``).

.. _pygplates_primer_reconstructed_geometry_time_span_geometry_points:

Geometry points
***************

The reconstructed geometry points at a reconstruction time can be queried using
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_geometry_points`:
::

   reconstructed_points = reconstructed_geometry_time_span.get_geometry_points(10)

   # If none of the points are active at the reconstruction time then this will be 'None'.
   if reconstructed_points:
       print([round(point.to_lat_lon()[0], 1) for point in reconstructed_points])    # [-28.1, -31.1, -35.1, -40.1]

The points that are returned depend on where the requested reconstruction time is in relation to the time slots of
the :meth:`time span <pygplates.ReconstructedGeometryTimeSpan.get_time_span>`:

* **It matches a time slot.** The geometry points of the snapshot in that time slot are returned.
* **It is within the time range of the snapshots, but does not match a time slot.** The geometry points come from one
  of the two time slots nearest the reconstruction time: the one that is closest to the initial time (specified in
  :meth:`pygplates.TopologicalModel.reconstruct_geometry`). They are incrementally reconstructed (away from the
  initial time) to the requested reconstruction time, using
  :meth:`pygplates.ResolvedTopologicalBoundary.reconstruct_point` or
  :meth:`pygplates.ResolvedTopologicalNetwork.reconstruct_point` (depending on which plate/network in the time slot
  each active point lies within). And those reconstructed points are returned. They have the same active status as in
  the time slot that they are reconstructed *from*. In other words, if a point is active in that time slot then it is
  also active in the returned geometry points.
* **It is outside the time range of the snapshots.** The reconstruction plate ID (specified in
  :meth:`pygplates.TopologicalModel.reconstruct_geometry`) is used to *rigidly* reconstruct the geometry points to the
  requested reconstruction time. They are reconstructed from the oldest time slot (if the requested reconstruction
  time is older), or from the youngest time slot (if it is younger). And those reconstructed points are returned.
  Their active status is the same as in the oldest or youngest time slot, which means there can still be active
  geometry points when the reconstruction time is outside the time range. If no reconstruction plate ID was specified
  then there is no rigid rotation, and so the geometry points of the oldest or youngest time slot are effectively
  returned. However, typically you would generate a time range that contains all desired reconstruction times (so
  this situation would not typically occur).

::

   # The second point is active at 11 Ma and inactive at 10 Ma. Between those two time slots it has the active
   # status of the time slot at 11 Ma, which is the one closer to the initial time (20 Ma).
   print(len(reconstructed_geometry_time_span.get_geometry_points(11)))      # 5
   print(len(reconstructed_geometry_time_span.get_geometry_points(10.5)))    # 5
   print(len(reconstructed_geometry_time_span.get_geometry_points(10)))      # 4

.. note:: The reconstruction plate ID can also be used when the requested reconstruction time is *inside* the time
   range and some geometry points are *outside* all resolved topologies (and hence cannot be reconstructed by the
   topologies). This can happen if the topologies are regional (instead of global) or if there are cracks between
   adjacent topologies (due to the way they were built).

In all cases, if *none* of the geometry points are active at the reconstruction time then ``None`` will be returned.

.. _pygplates_primer_reconstructed_geometry_time_span_topology_locations:

Topology locations
******************

A :class:`topology location <pygplates.TopologyPointLocation>` identifies the resolved topological boundary or network
that contains a reconstructed geometry point, or identifies no resolved topologies if the point does not intersect
any.

The topology location of each reconstructed geometry point at a reconstruction time can be queried using
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_topology_point_locations`:
::

   reconstructed_topology_locations = reconstructed_geometry_time_span.get_topology_point_locations(10)

   # If none of the points are active at the reconstruction time then this will be 'None'.
   if reconstructed_topology_locations:
       print([
           topology_location.located_in_resolved_boundary().get_feature().get_name()
           for topology_location in reconstructed_topology_locations])
       # ['South plate', 'South plate', 'South plate', 'South plate']

A topology location is returned for each geometry point that is *active at the requested reconstruction time*
(see :ref:`pygplates_primer_reconstructed_geometry_time_span_geometry_points`). If *none* of the points are active
then ``None`` will be returned. Otherwise:

* If the requested reconstruction time is *within* the
  :meth:`time range <pygplates.ReconstructedGeometryTimeSpan.get_time_span>` of the snapshots, then the returned
  topology locations are those of the geometry points in the time slot (of the two time slots nearest the
  reconstruction time) that is closest to the initial time (specified in
  :meth:`pygplates.TopologicalModel.reconstruct_geometry`). The topology locations are at the time of the time slot
  (rather than the reconstruction time) because topologies are only resolved at the time slots.
* If the requested reconstruction time is *outside* the time range of the snapshots, then the returned topology
  locations identify no resolved topologies. In other words,
  :meth:`pygplates.TopologyPointLocation.not_located_in_resolved_topology` will return ``True`` for each geometry
  point. This is because topologies are *not* resolved outside the time range.

.. seealso:: :meth:`pygplates.ResolvedTopologicalBoundary.get_point_location` and
   :meth:`pygplates.ResolvedTopologicalNetwork.get_point_location`

.. _pygplates_primer_reconstructed_geometry_time_span_velocities:

Velocities
**********

The velocities of reconstructed geometry points at a reconstruction time can be queried using
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_velocities`:
::

   reconstructed_velocities = reconstructed_geometry_time_span.get_velocities(10)

   # If none of the points are active at the reconstruction time then this will be 'None'.
   if reconstructed_velocities:
       print([round(velocity.get_magnitude(), 1) for velocity in reconstructed_velocities])
       # [60.9, 60.5, 60.0, 59.5]    in kilometres per million years

A velocity is calculated for each geometry point that is *active at the requested reconstruction time*
(see :ref:`pygplates_primer_reconstructed_geometry_time_span_geometry_points`). If *none* of the points are active
then ``None`` will be returned. Otherwise:

* If the requested reconstruction time is *within* the
  :meth:`time range <pygplates.ReconstructedGeometryTimeSpan.get_time_span>` of the snapshots, then the returned
  velocities are calculated at the geometry points in the time slot (of the two time slots nearest the reconstruction
  time) that is closest to the initial time (specified in :meth:`pygplates.TopologicalModel.reconstruct_geometry`).
  They are determined by the topologies (rigid plates and deforming networks) resolved at the time of that time slot,
  using :meth:`pygplates.ResolvedTopologicalBoundary.get_point_velocity` or
  :meth:`pygplates.ResolvedTopologicalNetwork.get_point_velocity` (depending on which plate/network in the time slot
  each active point lies within).
* If the requested reconstruction time is *outside* the time range of the snapshots, then the returned velocities are
  determined by the reconstruction plate ID specified in :meth:`pygplates.TopologicalModel.reconstruct_geometry`. They
  are calculated at the positions of the active geometry points at the reconstruction time (see
  :ref:`pygplates_primer_reconstructed_geometry_time_span_geometry_points`). If no reconstruction plate ID was
  specified then the velocities will be zero.

.. note:: Within the time range, the velocities are calculated at the time of the time slot (rather than the
   reconstruction time), and at the positions of the active geometry points in the time slot (rather than the
   geometry points at the reconstruction time - see
   :ref:`pygplates_primer_reconstructed_geometry_time_span_geometry_points`). So, this is more like a nearest
   neighbour interpolation (rather than a linear interpolation) of the two nearest time slots. This is done since
   velocities are calculated using topologies, which are only resolved at the time slots, and the active status of
   velocities needs to be synchronised with the geometry points.

.. note:: The reconstruction plate ID can also be used when the requested reconstruction time is *inside* the time
   range and some geometry points are *outside* all resolved topologies (and hence their velocities cannot be
   determined by the topologies). This can happen if the topologies are regional (instead of global) or if there are
   cracks between adjacent topologies (due to the way they were built).

.. seealso:: :ref:`pygplates_primer_velocities` for how a velocity is calculated, its units and time interval, and how
   to read it.

.. _pygplates_primer_reconstructed_geometry_time_span_strain_rates:

Strain rates
************

The :class:`strain rates <pygplates.StrainRate>` of reconstructed geometry points at a reconstruction time can be
queried using :meth:`pygplates.ReconstructedGeometryTimeSpan.get_strain_rates`:
::

   reconstructed_strain_rates = reconstructed_geometry_time_span.get_strain_rates(10)

   # If none of the points are active at the reconstruction time then this will be 'None'.
   if reconstructed_strain_rates:
       # The two plates of this example are rigid, so every strain rate is zero.
       print(all(strain_rate == pygplates.StrainRate.zero for strain_rate in reconstructed_strain_rates))    # True

A strain rate is returned for each geometry point that is *active at the requested reconstruction time*
(see :ref:`pygplates_primer_reconstructed_geometry_time_span_geometry_points`). If *none* of the points are active
then ``None`` will be returned. Otherwise:

* If the requested reconstruction time is *within* the
  :meth:`time range <pygplates.ReconstructedGeometryTimeSpan.get_time_span>` of the snapshots, then the returned
  strain rates are interpolated between the two time slots nearest the reconstruction time.
* If the requested reconstruction time is *outside* the time range of the snapshots, then the returned strain rates
  will be zero (no deformation).

.. note:: The time slot *further* from the initial time (specified in
   :meth:`pygplates.TopologicalModel.reconstruct_geometry`) might have deactivated some points from the time slot
   *closer* to the initial time (see :ref:`pygplates_primer_what_is_topological_reconstruction_deactivating_points`).
   For these points the strain rate is not interpolated (instead it's obtained from the time slot *closer* to the
   initial time).

The strain rates in time slots are determined by the topologies (rigid plates and deforming networks) resolved at the
time of the time slot, using :meth:`pygplates.ResolvedTopologicalBoundary.get_point_strain_rate` or
:meth:`pygplates.ResolvedTopologicalNetwork.get_point_strain_rate` (depending on which plate/network in the time slot
each active point lies within). And the strain rate will be zero for each geometry point (in a time slot) that is
*not* within a deforming network.

.. seealso:: :ref:`pygplates_primer_strain` for how a strain rate is calculated in a deforming network, and how to
   read it.

.. _pygplates_primer_reconstructed_geometry_time_span_strains:

Strains
*******

The :class:`strains <pygplates.Strain>` of reconstructed geometry points at a reconstruction time can be queried using
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_strains`:
::

   reconstructed_strains = reconstructed_geometry_time_span.get_strains(10)

   # If none of the points are active at the reconstruction time then this will be 'None'.
   if reconstructed_strains:
       # The two plates of this example are rigid, so every strain is the identity strain.
       print(all(strain == pygplates.Strain.identity for strain in reconstructed_strains))    # True

A strain is returned for each geometry point that is *active at the requested reconstruction time*
(see :ref:`pygplates_primer_reconstructed_geometry_time_span_geometry_points`). If *none* of the points are active
then ``None`` will be returned. Otherwise:

* If the requested reconstruction time is *within* the
  :meth:`time range <pygplates.ReconstructedGeometryTimeSpan.get_time_span>` of the snapshots, then the returned
  strains are interpolated between the two time slots nearest the reconstruction time.
* If the requested reconstruction time is *outside* the time range of the snapshots, then the returned strains will be
  identity strains (no deformation) if the requested reconstruction time is older than the oldest time slot, and will
  be the accumulated strains of the youngest time slot if the requested reconstruction time is younger than the
  youngest time slot (since strains do not accumulate outside the time range of the snapshots, because strain rates
  are zero there).

.. note:: The time slot *further* from the initial time (specified in
   :meth:`pygplates.TopologicalModel.reconstruct_geometry`) might have deactivated some points from the time slot
   *closer* to the initial time (see :ref:`pygplates_primer_what_is_topological_reconstruction_deactivating_points`).
   For these points the strain is not interpolated (instead it's obtained from the time slot *closer* to the initial
   time).

The strain of each geometry point is generated (in the time slots) by accumulating its strain rates *forward* in time,
over the :meth:`time range <pygplates.ReconstructedGeometryTimeSpan.get_time_span>` of the snapshots, using
:meth:`pygplates.Strain.accumulate`. The initial strain of each active geometry point in the oldest time slot will be
the *identity* strain (since deformation has not yet occurred). And the accumulated strain of a geometry point will
only change (going forward in time) if the point undergoes deformation (ie, is in a deforming network in one or more
time slots).

.. seealso:: :ref:`pygplates_primer_strain` for how strain is accumulated from strain rates, and how to read it
   (:ref:`pygplates_primer_reading_a_strain`).

.. _pygplates_primer_reconstructed_geometry_time_span_scalar_values:

Scalar values
*************

Each geometry point can have one or more scalar values. And each scalar value (per point) is associated with a
:class:`scalar type <pygplates.ScalarType>`.

Each scalar *type* belongs to one of two categories:

*  *Built-in scalar types*, whose scalar values *change* over time due to deformation. These are:

   * ``pygplates.ScalarType.gpml_crustal_thickness``, ``pygplates.ScalarType.gpml_crustal_stretching_factor`` and
     ``pygplates.ScalarType.gpml_crustal_thinning_factor`` - see
     :ref:`pygplates_primer_reconstructed_geometry_time_span_crustal_thickness_factors`
   * ``pygplates.ScalarType.gpml_tectonic_subsidence`` - see
     :ref:`pygplates_primer_reconstructed_geometry_time_span_tectonic_subsidence`

   Scalar values for these scalar types are always available. And their initial scalar values have default values (at
   the initial time). Hence the *initial_scalars* argument of :meth:`pygplates.TopologicalModel.reconstruct_geometry`
   does not need to be specified.

*  *User-defined scalar types*, whose scalar values are *constant* over time. These can be any
   :class:`pygplates.ScalarType` that you define. They are simply a way to associate your own data with the
   reconstructed geometry points.

   Scalar values for these scalar types are *only* available if you define them, using the *initial_scalars* argument
   of :meth:`pygplates.TopologicalModel.reconstruct_geometry`. For example:
   ::

      # Define your own scalar types.
      my_scalar_type_0 = pygplates.ScalarType.create_gpml('MyScalarType_0')
      my_scalar_type_1 = pygplates.ScalarType.create_gpml('MyScalarType_1')

      # Define associated scalar values (one per geometry point per scalar type).
      my_scalar_type_0_values = [0, 1, 2, 3, 4, 5]
      my_scalar_type_1_values = [10.5, 11.5, 12.5, 13.5, 14.5, 15.5]

      reconstructed_geometry_time_span = topological_model.reconstruct_geometry(
          points,
          initial_time=20,
          # dict with two entries (each entry mapping a scalar type to its scalar values)...
          initial_scalars={my_scalar_type_0: my_scalar_type_0_values, my_scalar_type_1: my_scalar_type_1_values})

   .. note:: Even though these scalar values are constant (over time) they still get deactivated when their associated
      geometry points get deactivated.

   .. note:: The *built-in scalar types* are still available when *user-defined scalar types* are defined.

The scalar values of each reconstructed geometry point at a reconstruction time can be queried using
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_scalar_values`. By default this will return a ``dict`` mapping
*all* scalar types (built-in and any user-defined) to their scalar values. For example:
::

   # Get all active scalar values (associated with all built-in and user-defined scalar types).
   active_scalar_values = reconstructed_geometry_time_span.get_scalar_values(10)

   # If none of the points are active at the reconstruction time then this will be 'None'.
   if active_scalar_values:

       # Extract the scalar values associated with the built-in scalar types.
       crustal_thicknesses_in_kms = active_scalar_values[pygplates.ScalarType.gpml_crustal_thickness]
       crustal_stretching_factors = active_scalar_values[pygplates.ScalarType.gpml_crustal_stretching_factor]
       crustal_thinning_factors = active_scalar_values[pygplates.ScalarType.gpml_crustal_thinning_factor]
       tectonic_subsidences = active_scalar_values[pygplates.ScalarType.gpml_tectonic_subsidence]

       # Extract the scalar values associated with the user-defined scalar types.
       my_active_scalar_values_0 = active_scalar_values[my_scalar_type_0]
       my_active_scalar_values_1 = active_scalar_values[my_scalar_type_1]

       # The first two points are inactive at 10 Ma, and so are their scalar values.
       print(my_active_scalar_values_0)    # [2.0, 3.0, 4.0, 5.0]
       print(my_active_scalar_values_1)    # [12.5, 13.5, 14.5, 15.5]

.. note:: Alternatively, you can specify a scalar type directly to
   :meth:`pygplates.ReconstructedGeometryTimeSpan.get_scalar_values`. It then returns the ``list`` of scalar values of
   that scalar type (or ``None`` if the time span does not have that scalar type). For example:
   ::

      my_active_scalar_values_0 = reconstructed_geometry_time_span.get_scalar_values(
          10,
          my_scalar_type_0)

A scalar value (per scalar type) is returned for each geometry point that is *active at the requested reconstruction
time* (see :ref:`pygplates_primer_reconstructed_geometry_time_span_geometry_points`). If *none* of the points are
active then ``None`` will be returned. Otherwise:

* If the requested reconstruction time is *within* the
  :meth:`time range <pygplates.ReconstructedGeometryTimeSpan.get_time_span>` of the snapshots, then the returned
  scalar values are those of the geometry points in the time slot (of the two time slots nearest the reconstruction
  time) that is closest to the initial time (specified in :meth:`pygplates.TopologicalModel.reconstruct_geometry`).
* If the requested reconstruction time is *outside* the time range of the snapshots, then the returned scalar values
  will be from the oldest time slot (if the requested reconstruction time is older) or from the youngest time slot (if
  the requested reconstruction time is younger).

.. note:: Within the time range, the scalar values are at the time of the time slot (rather than the reconstruction
   time), so this is more like a nearest neighbour interpolation (rather than a linear interpolation) of the two
   nearest time slots. This only matters for built-in scalar types, since user-defined scalar types are constant over
   time.

.. _pygplates_primer_reconstructed_geometry_time_span_crustal_thickness_factors:

Crustal thickness factors
*************************

The crustal thickness factor :math:`F(t) = \frac{T(t)}{T(t_{initial})}` measures the ratio of the crustal thickness
at a reconstruction time :math:`T(t)` to the initial crustal thickness at the initial time :math:`T(t_{initial})`.
It is only calculated internally, and always has a value of ``1.0`` at the initial time
(:math:`F(t_{initial}) = 1.0`).

Publicly, there are three built-in
:ref:`scalar values <pygplates_primer_reconstructed_geometry_time_span_scalar_values>` that depend on the internal
crustal thickness factor :math:`F(t)`. Each is calculated from :math:`F(t)` and an initial value, which has a default:

* *Crustal thickness* (in kms): :math:`T(t) = F(t) \, T(t_{initial})`

  By default, the initial crustal thickness :math:`T(t_{initial})` is ``40`` kms.

* *Crustal stretching factor*: :math:`\beta(t) = \frac{\beta(t_{initial})}{F(t)}`

  By default, the initial crustal stretching factor :math:`\beta(t_{initial})` is ``1``. And so the crustal stretching
  factor is :math:`\beta(t) = \frac{1}{F(t)} = \frac{T(t_{initial})}{T(t)}`.

* *Crustal thinning factor*: :math:`\gamma(t) = 1 - (1 - \gamma(t_{initial})) \, F(t)`

  By default, the initial crustal thinning factor :math:`\gamma(t_{initial})` is ``0``. And so the crustal thinning
  factor is :math:`\gamma(t) = 1 - F(t) = 1 - \frac{T(t)}{T(t_{initial})}`.

You can specify a different initial value for *each* initial geometry point, using the *initial_scalars* argument of
:meth:`pygplates.TopologicalModel.reconstruct_geometry` with the scalar type of the scalar value
(``pygplates.ScalarType.gpml_crustal_thickness``, ``pygplates.ScalarType.gpml_crustal_stretching_factor`` or
``pygplates.ScalarType.gpml_crustal_thinning_factor``). For example, to specify the initial crustal thicknesses:
::

   # Specify one initial crustal thickness (in kms) per initial point.
   initial_crustal_thicknesses_in_kms = [35.0, 35.0, 35.0, 36.0, 37.0, 38.0]

   reconstructed_geometry_time_span = topological_model.reconstruct_geometry(
       points,
       initial_time=20,
       # dict with a single entry that maps the crustal thickness scalar type to initial values...
       initial_scalars={pygplates.ScalarType.gpml_crustal_thickness: initial_crustal_thicknesses_in_kms})

The three scalar values can be queried at any reconstruction time, using
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_crustal_thicknesses`,
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_crustal_stretching_factors` and
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_crustal_thinning_factors`:
::

   reconstructed_crustal_thicknesses_in_kms = reconstructed_geometry_time_span.get_crustal_thicknesses(10)
   reconstructed_crustal_stretching_factors = reconstructed_geometry_time_span.get_crustal_stretching_factors(10)
   reconstructed_crustal_thinning_factors = reconstructed_geometry_time_span.get_crustal_thinning_factors(10)

   # If none of the points are active at the reconstruction time then each of these will be 'None'.
   if reconstructed_crustal_thicknesses_in_kms:
       # The two plates of this example are rigid, so the four active points have their initial values.
       print(reconstructed_crustal_thicknesses_in_kms)    # [35.0, 36.0, 37.0, 38.0]
       print(reconstructed_crustal_stretching_factors)    # [1.0, 1.0, 1.0, 1.0]
       print(reconstructed_crustal_thinning_factors)      # [0.0, 0.0, 0.0, 0.0]

.. note:: Each of these is the equivalent of calling
   :meth:`pygplates.ReconstructedGeometryTimeSpan.get_scalar_values` with its scalar type. For example:
   ::

      reconstructed_crustal_thicknesses_in_kms = reconstructed_geometry_time_span.get_scalar_values(
          10,
          pygplates.ScalarType.gpml_crustal_thickness)

.. seealso:: :ref:`pygplates_primer_reconstructed_geometry_time_span_scalar_values`, for more details on how scalar
   values are queried when the requested reconstruction time is *inside* or *outside* the
   :meth:`time range <pygplates.ReconstructedGeometryTimeSpan.get_time_span>` of the snapshots.

.. _pygplates_primer_reconstructed_geometry_time_span_tectonic_subsidence:

Tectonic subsidence
*******************

Tectonic subsidence is one of the built-in
:ref:`scalar values <pygplates_primer_reconstructed_geometry_time_span_scalar_values>` that evolves over time due to
deformation. By default, the initial tectonic subsidence (at the initial time) is zero for each geometry point.
However you can optionally specify your own initial tectonic subsidence values (using the *initial_scalars* argument
of :meth:`pygplates.TopologicalModel.reconstruct_geometry`):
::

   # Specify one initial tectonic subsidence value (in kms) per initial point.
   initial_tectonic_subsidences_in_kms = [0.5, 0.5, 0.5, 1.0, 1.0, 1.0]

   reconstructed_geometry_time_span = topological_model.reconstruct_geometry(
       points,
       initial_time=20,
       # dict with a single entry that maps the tectonic subsidence scalar type to initial values...
       initial_scalars={pygplates.ScalarType.gpml_tectonic_subsidence: initial_tectonic_subsidences_in_kms})

.. note:: The default (zero tectonic subsidence at the initial time) does not require the ``initial_scalars`` argument
   to be specified.

The tectonic subsidence of each reconstructed geometry point at any reconstruction time can then be queried using
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_tectonic_subsidences`:
::

   reconstructed_tectonic_subsidences_in_kms = reconstructed_geometry_time_span.get_tectonic_subsidences(10)

   # If none of the points are active at the reconstruction time then this will be 'None'.
   if reconstructed_tectonic_subsidences_in_kms:
       # The two plates of this example are rigid, so the four active points have their initial values.
       print([round(subsidence, 3) for subsidence in reconstructed_tectonic_subsidences_in_kms])
       # [0.5, 1.0, 1.0, 1.0]

.. note:: This is the equivalent of:
   ::

      reconstructed_tectonic_subsidences_in_kms = reconstructed_geometry_time_span.get_scalar_values(
          10,
          pygplates.ScalarType.gpml_tectonic_subsidence)

.. seealso:: :ref:`pygplates_primer_reconstructed_geometry_time_span_scalar_values`, for more details on how scalar
   values are queried when the requested reconstruction time is *inside* or *outside* the
   :meth:`time range <pygplates.ReconstructedGeometryTimeSpan.get_time_span>` of the snapshots.
