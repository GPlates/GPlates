..
   This page was the section "Topologically reconstruct geometries" of the Topologies page (and, before that, of
   the single-page Primer), and links to that section's anchor are published. The third target below keeps that
   anchor ('#topologically-reconstruct-geometries') alive on this page. See '_OLD_PRIMER_TITLE_ANCHORS' in
   'conf.py.in'.

.. _pygplates_primer_reconstruction_using_topologies:
.. _pygplates_primer_topologically_reconstruct_geometries:
.. _topologically-reconstruct-geometries:

Reconstruction using topologies
-------------------------------

This section covers reconstructing geometries using topologies: what topological reconstruction is, generating a
history of reconstructed points from a topological model, and querying it for the points and for the velocity, strain
rate, strain and scalar values at each point.

.. contents::
   :local:
   :depth: 2

.. note:: The following sample codes use topological reconstruction:

   * :ref:`pygplates_reconstruct_strain_and_strain_rate`
   * :ref:`pygplates_reconstruct_crustal_thickness_and_tectonic_subsidence`
   * :ref:`pygplates_reconstruct_points_step_by_step_through_topologies`

Usually features are reconstructed using a :class:`pygplates.ReconstructModel`, which relies only on the properties of
the features (such as their reconstruction plate IDs) to reconstruct them to past geological times (see
:ref:`pygplates_primer_reconstruction`).

An alternative approach is to use topologies (topological closed plate polygons and networks) to reconstruct an
initial geometry. In this case it is the topological plates and networks that determine how the geometry moves over
time. In other words, the geometry rigidly rotates when it is in rigid plates, and deforms when it is in deforming
networks.

Topologies, and how they are resolved, are covered in :ref:`pygplates_primer_topologies`. Deforming networks are
covered in :ref:`pygplates_primer_deformation`, and how to read a strain rate or a strain in
:ref:`pygplates_primer_strain`.


.. _pygplates_primer_what_is_topological_reconstruction:

What is topological reconstruction?
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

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
"""""""""""""""""""""""

Since topological reconstruction is performed using topologies, no feature properties are needed (in contrast with
non-topological reconstruction using a :class:`pygplates.ReconstructModel`). However, a geometry point might not
intersect any resolved topologies during a time interval. An optional reconstruction plate ID is then used to
*rigidly* reconstruct it over that time interval. And if a reconstruction plate ID was not provided then the point
does not move over that time interval.

.. note:: Some geometry points can fail to intersect topologies if the topologies are regional (instead of global), or
   if there are cracks between adjacent topologies (due to the way they were built).

.. _pygplates_primer_what_is_topological_reconstruction_deactivating_points:

Deactivating points
"""""""""""""""""""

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
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Topological reconstruction requires a :class:`pygplates.TopologicalModel` and a geometry. Currently the geometry can
only be one or more points (a polyline or a polygon is accepted, but only as a sequence of its points).
:meth:`~pygplates.TopologicalModel.reconstruct_geometry` then generates a reconstructed history of snapshots of the
geometry points, and associated quantities (like velocity), and returns it as a
:class:`pygplates.ReconstructedGeometryTimeSpan`.

To take one time interval at a time instead, use :meth:`pygplates.TopologicalSnapshot.reconstruct_points`. It
reconstructs many points at once from the time of a snapshot to another time, each with the plate or network of that
snapshot that contains it. A script that calls it for each time interval in turn can act between the steps (to add
points along the way, for example), but it gets positions only: no point is deactivated, and no history is kept. The
sample code :ref:`pygplates_reconstruct_points_step_by_step_through_topologies` does this.

Most of the examples on this page use the two plates of :ref:`pygplates_primer_topological_features` (which explains
them). The north plate and the trench do not move (plate 0), and the south plate moves north towards them (plate 801)
and is subducted at the trench. Both plates are rigid, so the examples that need deformation use another model, which
:ref:`pygplates_primer_reconstructed_geometry_time_span_strain_rates` introduces. This is how the two plates are
arranged at 10 Ma (not to scale):
::

                                North edge
                   +-----------------------------------+
                   |            North plate            |
                   |                                   |
   ------+---------+-----------------------------+-----+------   Trench
         |              South plate              |
         |                                       |
         +---------------------------------------+
                        South edge

This builds the same features in a shorter form:
::

   import pygplates

   rotation_model = pygplates.RotationModel('rotations.rot')

   def create_line(feature_type, name, plate_id, lat_lon_points):
       return pygplates.Feature.create_reconstructable_feature(
           feature_type, pygplates.PolylineOnSphere(lat_lon_points), name=name, reconstruction_plate_id=plate_id)

   def create_plate(name, plate_id, section_features):
       plate = pygplates.Feature.create_topological_feature(
           pygplates.FeatureType.gpml_topological_closed_plate_boundary,
           pygplates.GpmlTopologicalPolygon([
               pygplates.GpmlTopologicalSection.create(
                   section_feature, topological_geometry_type=pygplates.GpmlTopologicalPolygon)
               for section_feature in section_features]),
           name=name)
       plate.set_reconstruction_plate_id(plate_id)
       return plate

   trench = create_line(
       pygplates.FeatureType.gpml_subduction_zone, 'Trench', 0, [(-25, 105), (-25, 130), (-25, 155)])
   trench.set_enumeration(pygplates.PropertyName.gpml_subduction_polarity, 'Left')
   north_edge = create_line(
       pygplates.FeatureType.gpml_unclassified_feature, 'North edge', 0,
       [(-35, 112), (5, 115), (5, 145), (-35, 148)])
   south_edge = create_line(
       pygplates.FeatureType.gpml_unclassified_feature, 'South edge', 801,
       [(-5, 112), (-50, 115), (-50, 145), (-5, 148)])

   topological_features = [
       trench, north_edge, south_edge,
       create_plate('North plate', 0, [trench, north_edge]),
       create_plate('South plate', 801, [trench, south_edge])]

For example, to topologically reconstruct points from their initial positions at 20 Ma to present day, in increments
of 1 Myr:
::

   topological_model = pygplates.TopologicalModel(topological_features, rotation_model)

   # Six points on the south plate at 20 Ma, in a line that goes south from near the trench.
   points = [pygplates.PointOnSphere(latitude, 130) for latitude in (-27, -30, -33, -36, -40, -45)]

   reconstructed_geometry_time_span = topological_model.reconstruct_geometry(
       points,
       initial_time=20)

The initial points are not modified. The returned time span contains 21 reconstructed snapshots of the initial
geometry in its history (at 20, 19, ... and 0 Ma). You can use it to query the reconstructed geometry at any
reconstruction time. For example, to query the reconstructed points at 10 Ma:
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
""""""""""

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

.. note:: ``oldest_time - youngest_time`` must be an integer multiple of ``time_increment``, and there can be at most
   100,000 time slots, otherwise ``ValueError`` is raised.

If you choose a large time increment then the snapshots will be spaced farther apart, and the resulting reconstruction
accuracy will suffer. Another source of inaccuracy is that the initial time (of the initial geometry) is internally
snapped to the nearest time slot. For these reasons the time increment defaults to 1 Myr (which is typically the
smallest time resolution used in topological models). A much smaller one is expensive, since the run time grows with
the square of the number of time slots.

.. _pygplates_primer_using_topological_reconstruction_reconstruction_plate_id:

Reconstruction plate ID
"""""""""""""""""""""""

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
   :ref:`querying the snapshots <pygplates_primer_reconstructed_geometry_time_span_queries>`.

.. _pygplates_primer_using_topological_reconstruction_deactivating_points:

Deactivating points
"""""""""""""""""""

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
:meth:`~pygplates.ReconstructedGeometryTimeSpan.DeactivatePoints.deactivate` method (see that class for more details).

.. note:: This is what the *default* deactivation algorithm does. In other words, the ``DefaultDeactivatePoints``
   class inherits from the ``DeactivatePoints`` class.


.. _pygplates_primer_reconstructed_geometry_time_span:

Reconstructed geometry time span
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A :class:`pygplates.ReconstructedGeometryTimeSpan` contains a history of reconstruction snapshots generated by
:meth:`pygplates.TopologicalModel.reconstruct_geometry`. Most of the examples in this section use the first time span
that was generated above (the six points on the south plate, reconstructed from 20 Ma to present day):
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
:meth:`~pygplates.ReconstructedGeometryTimeSpan.get_time_span`, whose time range is determined by the *oldest_time*
and *youngest_time* arguments of ``reconstruct_geometry()``. For example, to iterate over the *stored* history of
:ref:`reconstructed geometry points <pygplates_primer_reconstructed_geometry_time_span_geometry_points>` (from oldest
time to youngest time):
::

   oldest_time, youngest_time, time_increment, num_time_slots = reconstructed_geometry_time_span.get_time_span()
   print(oldest_time, youngest_time, time_increment, num_time_slots)    # 20.0 0.0 1.0 21

   for time_slot in range(num_time_slots):
       reconstruction_time = oldest_time - time_slot * time_increment
       reconstructed_points = reconstructed_geometry_time_span.get_geometry_points(reconstruction_time)

However, you can query the snapshots at any *arbitrary* reconstruction time. It does not have to match a time slot.
And it can be outside the time range of the snapshots (although typically you would generate a time range that
contains all desired reconstruction times). What a query returns at such a time is set out in
:ref:`pygplates_primer_reconstructed_geometry_time_span_queries`.

For example, to iterate over the reconstructed geometry points at 1 Myr intervals (from oldest time to youngest time)
*regardless* of the time slot intervals (which could be larger than 1 Myr):
::

   oldest_time, youngest_time, _, _ = reconstructed_geometry_time_span.get_time_span()
   reconstruction_time = oldest_time
   while reconstruction_time >= youngest_time:
       reconstructed_points = reconstructed_geometry_time_span.get_geometry_points(reconstruction_time)
       reconstruction_time -= 1.0

.. _pygplates_primer_reconstructed_geometry_time_span_queries:

What a query returns
""""""""""""""""""""

Each query takes a reconstruction time, and what it returns depends on where that time is in relation to the time
slots: at a time slot, between two time slots, or outside the time range.

A reconstruction time between two time slots has a time slot on each side of it. Of those two, the one towards the
initial time is called the *nearer slot* here. It is the nearer of the two to the initial time, and not necessarily to
the reconstruction time.

The diagrams below show this for three of the examples in
:ref:`pygplates_primer_using_topological_reconstruction_time_spans`, each with a time slot every 1 Myr from 20 Ma to
present day. In each diagram:

* A ``+`` is a time slot.
* The arrows point away from the initial time, which is the direction that the points were reconstructed in.
* An ``x`` is a reconstruction time. There is one outside the time range (at 25 Ma), and one or two between two time
  slots.

With the points reconstructed *forward* in time (``initial_time=20``), the nearer slot is the older of the two:
::

            initial time           nearer slot
                 |                      |
      25        20      19     ...     11   10.5   10     ...      1       0   Ma
       x         +------>+---> ... ---->+-----x---->+---> ... ---->+------>+
       |                                      |
   outside the time range           between two time slots

With the points reconstructed *backward* in time (``initial_time=0`` and ``oldest_time=20``), the nearer slot is the
younger of the two:
::

                                               nearer slot            initial time
                                                    |                      |
      25        20      19     ...     11   10.5   10     ...      1       0   Ma
       x         +<------+<--- ... <----+<----x-----+<--- ... <----+<------+
       |                                      |
   outside the time range           between two time slots

With the points reconstructed both *forward* and *backward* in time (``initial_time=10`` and ``oldest_time=20``), it
depends on which side of the initial time the reconstruction time is on:
::

                                       nearer slot    initial time   nearer slot
                                            |              |              |
      25        20     ...     16   15.5   15     ...     10     ...      5    4.5    4     ...      0   Ma
       x         +<--- ... <----+<----x-----+<--- ... <----+---> ... ---->+-----x---->+---> ... ---->+
       |                              |                                         |
   outside the time range   between two time slots                    between two time slots

A reconstruction time outside the time range has no nearer slot. In all three diagrams a query at 25 Ma starts from
the oldest time slot (at 20 Ma), whichever way the points were reconstructed. Likewise a query at a time younger than
the youngest time slot, which can be a future (negative) time, starts from the youngest time slot.

The table sets out what each query returns in each case. The initial time and the reconstruction plate ID are the ones
that were given to :meth:`pygplates.TopologicalModel.reconstruct_geometry`:

.. list-table::
   :header-rows: 1
   :widths: 14 24 32 30

   * - Quantity
     - At a time slot
     - Between two time slots
     - Outside the time range
   * - :ref:`Geometry points <pygplates_primer_reconstructed_geometry_time_span_geometry_points>`
     - Those of that time slot.
     - Those of the nearer slot, incrementally reconstructed (away from the initial time) to the reconstruction time.
     - Those of the oldest time slot (if the reconstruction time is older) or the youngest time slot (if it is
       younger), *rigidly* reconstructed to the reconstruction time using the reconstruction plate ID. Without one
       there is no rigid rotation, so the points of that time slot are effectively returned. To a future time,
       where a rotation file usually has no rotations, the plate's motion is extrapolated: the rigid rotation is
       then the plate's motion over a period of the same length that ends at present day.
   * - :ref:`Topology locations <pygplates_primer_reconstructed_geometry_time_span_topology_locations>`
     - The plate or network that contains each point (if any).
     - Those of the nearer slot.
     - No resolved topologies.
   * - :ref:`Velocities <pygplates_primer_reconstructed_geometry_time_span_velocities>`
     - Determined by the plate or network that contains each point.
     - Those of the nearer slot.
     - Determined by the reconstruction plate ID, at the positions of the points at the reconstruction time. Zero
       without one. Also zero where the time interval of the velocity cannot be moved to where the plate has
       rotations (see :ref:`pygplates_primer_velocity_time_interval`), as happens at a future time once that whole
       interval is in the future.
   * - :ref:`Strain rates <pygplates_primer_reconstructed_geometry_time_span_strain_rates>`
     - Determined by the network that contains each point. Zero for a point that is not in a deforming network.
     - Interpolated between the two time slots.
     - Zero (no deformation).
   * - :ref:`Strains <pygplates_primer_reconstructed_geometry_time_span_strains>`
     - Accumulated forward in time from the oldest time slot.
     - Interpolated between the two time slots.
     - Identity strains (no deformation) if the reconstruction time is older than the oldest time slot. The
       accumulated strains of the youngest time slot if it is younger than the youngest time slot.
   * - :ref:`Scalar values <pygplates_primer_reconstructed_geometry_time_span_scalar_values>`
     - Those of that time slot.
     - Those of the nearer slot.
     - Those of the oldest time slot or the youngest time slot (as for geometry points).

* A value is returned for each point that is active in the time slot that the geometry points come from (the nearer
  slot, or the oldest or youngest time slot). So there can still be active points when the reconstruction time is
  outside the time range.
* Topologies are only resolved at the time slots. So a quantity of the nearer slot is at the time of that time slot
  (rather than the reconstruction time), and at the positions of its geometry points. This is more like a nearest
  neighbour interpolation (rather than a linear interpolation) of the two nearest time slots. It also keeps the active
  status of each quantity synchronised with the geometry points.
* The time slot *further* from the initial time might have deactivated some points of the nearer slot (see
  :ref:`pygplates_primer_what_is_topological_reconstruction_deactivating_points`). For these points the strain rate
  and the strain are not interpolated (instead they are obtained from the nearer slot).
* The reconstruction plate ID is also used when the reconstruction time is *inside* the time range, for geometry
  points that are *outside* all resolved topologies (see
  :ref:`pygplates_primer_what_is_topological_reconstruction_reconstruction_plate_id`). They are rigidly reconstructed
  with it, and their velocities are determined by it.

Each query of a quantity in a snapshot (such as the points or their velocities) returns ``None`` if *none* of the
points are active at the reconstruction time. Otherwise it returns a list of values, one for each point.

.. note:: If the time slot further from the initial time has deactivated *every* point that is active in the nearer
   slot, then a query at any time between those two time slots also returns ``None``, although the nearer slot has
   active points. This always happens when the point of a single-point geometry is deactivated. Query at the nearer
   time slot instead.

Each query has a ``return_inactive_points`` argument that decides which points are in the list:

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
"""""""""""""""

The reconstructed geometry points at a reconstruction time can be queried using
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_geometry_points`:
::

   reconstructed_points = reconstructed_geometry_time_span.get_geometry_points(10)

   # If none of the points are active at the reconstruction time then this will be 'None'.
   if reconstructed_points:
       print([round(point.to_lat_lon()[0], 1) for point in reconstructed_points])    # [-28.1, -31.1, -35.1, -40.1]

Between two time slots, each active point of the nearer slot (see the table in
:ref:`pygplates_primer_reconstructed_geometry_time_span_queries`) is reconstructed using
:meth:`pygplates.ResolvedTopologicalBoundary.reconstruct_point` or
:meth:`pygplates.ResolvedTopologicalNetwork.reconstruct_point` (depending on which plate/network in that time slot it
lies within). It has the same active status as in the time slot that it is reconstructed *from*:
::

   # The second point is active at 11 Ma and inactive at 10 Ma. Between those two time slots it has the active
   # status of the time slot at 11 Ma, which is the one closer to the initial time (20 Ma).
   print(len(reconstructed_geometry_time_span.get_geometry_points(11)))      # 5
   print(len(reconstructed_geometry_time_span.get_geometry_points(10.5)))    # 5
   print(len(reconstructed_geometry_time_span.get_geometry_points(10)))      # 4

.. _pygplates_primer_reconstructed_geometry_time_span_topology_locations:

Topology locations
""""""""""""""""""

A :class:`topology location <pygplates.TopologyPointLocation>` identifies the resolved topological boundary or network
that contains a reconstructed geometry point, or identifies no resolved topologies if the point does not intersect
any.

The topology location of each reconstructed geometry point at a reconstruction time can be queried using
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_topology_point_locations`:
::

   reconstructed_topology_locations = reconstructed_geometry_time_span.get_topology_point_locations(10)

   # If none of the points are active at the reconstruction time then this will be 'None'.
   if reconstructed_topology_locations:
       # The plate that contains each point. It is 'None' for a point that is in a network, or is outside all the
       # resolved topologies, so check it before using it. (Every point of this example is in a plate.)
       plates = [location.located_in_resolved_boundary() for location in reconstructed_topology_locations]
       print([plate.get_feature().get_name() if plate else None for plate in plates])
       # ['South plate', 'South plate', 'South plate', 'South plate']

Outside the time range (see the table in :ref:`pygplates_primer_reconstructed_geometry_time_span_queries`),
:meth:`~pygplates.TopologyPointLocation.not_located_in_resolved_topology` will return ``True`` for each geometry point
(topologies are *not* resolved there).

.. seealso:: :meth:`pygplates.ResolvedTopologicalBoundary.get_point_location` and
   :meth:`pygplates.ResolvedTopologicalNetwork.get_point_location`

.. _pygplates_primer_reconstructed_geometry_time_span_velocities:

Velocities
""""""""""

The velocities of reconstructed geometry points at a reconstruction time can be queried using
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_velocities`:
::

   reconstructed_velocities = reconstructed_geometry_time_span.get_velocities(10)

   # If none of the points are active at the reconstruction time then this will be 'None'.
   if reconstructed_velocities:
       print([round(velocity.get_magnitude(), 1) for velocity in reconstructed_velocities])
       # [60.9, 60.5, 60.0, 59.5]    in kilometres per million years

In a time slot, the velocities are determined by the topologies (rigid plates and deforming networks) resolved at the
time of that time slot, using :meth:`pygplates.ResolvedTopologicalBoundary.get_point_velocity` or
:meth:`pygplates.ResolvedTopologicalNetwork.get_point_velocity` (depending on which plate/network in the time slot
each active point lies within). The table in :ref:`pygplates_primer_reconstructed_geometry_time_span_queries` has the
other cases.

.. seealso:: :ref:`pygplates_primer_velocities` for how a velocity is calculated, its units and time interval, and how
   to read it.

.. _pygplates_primer_reconstructed_geometry_time_span_strain_rates:

Strain rates
""""""""""""

The :class:`strain rates <pygplates.StrainRate>` of reconstructed geometry points at a reconstruction time can be
queried using :meth:`pygplates.ReconstructedGeometryTimeSpan.get_strain_rates`.

The two plates of the examples above are rigid, so every strain rate in them is zero. This example, and those of
:ref:`pygplates_primer_reconstructed_geometry_time_span_strains`,
:ref:`pygplates_primer_reconstructed_geometry_time_span_crustal_thickness_factors` and
:ref:`pygplates_primer_reconstructed_geometry_time_span_tectonic_subsidence`, reconstruct points through the deforming
network of ``sample-code/topologies.gpml`` instead (see the :ref:`example files <pygplates_primer_example_files>`). It
is a zone that has a trench as one side, and a rigid block inside it. The trench does not move. From 30.5 Ma the
opposite side (the leading edge of the zone) and the rigid block move with plate 201, away from the trench, so the
zone is stretched. This is how it is arranged (not to scale, with north at the top), with the three points that the
examples reconstruct:
::

        Leading edge                                   Trench
   (moves with plate 201)                          (does not move)
              +-------------------------------------------+
              |                                           |
              |  +-------------+                          |
              |  | Rigid block |                          |
              |  |      3      |            2             |
              |  +-------------+                          |
              |                                           |
              |              Deforming zone               |
              |           1                               |
              |                                           |
              +-------------------------------------------+

The points are given at 30 Ma, just after the zone begins to stretch, and are reconstructed to present day:
::

   deforming_model = pygplates.TopologicalModel('sample-code/topologies.gpml', 'rotations.rot')

   # Three points in the zone at 30 Ma: (1) away from the rigid block, (2) between the rigid block and the trench,
   # and (3) in the rigid block.
   zone_points = [
       pygplates.PointOnSphere(0, 151), pygplates.PointOnSphere(20, 161), pygplates.PointOnSphere(18, 155.5)]

   zone_time_span = deforming_model.reconstruct_geometry(
       zone_points,
       initial_time=30)

For example, to query the strain rates of those points at 10 Ma:
::

   reconstructed_strain_rates = zone_time_span.get_strain_rates(10)

   # If none of the points are active at the reconstruction time then this will be 'None'.
   if reconstructed_strain_rates:
       # The dilatation rate of each strain rate (per second), which is positive where the crust is extending.
       print(['{:.2e}'.format(strain_rate.get_dilatation_rate()) for strain_rate in reconstructed_strain_rates])
       # ['3.20e-16', '6.00e-16', '0.00e+00']

The crust is extending at the first two points, and faster between the rigid block and the trench. The third point is
in the rigid block, which does not deform, so its strain rate is zero.

The strain rates in time slots are determined by the topologies (rigid plates and deforming networks) resolved at the
time of the time slot, using :meth:`pygplates.ResolvedTopologicalBoundary.get_point_strain_rate` or
:meth:`pygplates.ResolvedTopologicalNetwork.get_point_strain_rate` (depending on which plate/network in the time slot
each active point lies within). And the strain rate will be zero for each geometry point (in a time slot) that is
*not* within a deforming network. The table in :ref:`pygplates_primer_reconstructed_geometry_time_span_queries` has
the other cases.

.. seealso:: :ref:`pygplates_primer_strain` for how a strain rate is calculated in a deforming network, and how to
   read it.

.. _pygplates_primer_reconstructed_geometry_time_span_strains:

Strains
"""""""

The :class:`strains <pygplates.Strain>` of reconstructed geometry points at a reconstruction time can be queried using
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_strains`. For example, for the three points in the deforming zone
(see :ref:`pygplates_primer_reconstructed_geometry_time_span_strain_rates`):
::

   reconstructed_strains = zone_time_span.get_strains(10)

   # If none of the points are active at the reconstruction time then this will be 'None'.
   if reconstructed_strains:
       # The dilatation of each strain is the area that the crust has gained since the oldest time (30 Ma), as a
       # fraction of its area then: 28 % at the first point, 67 % at the second, and none in the rigid block.
       print([round(strain.get_dilatation(), 2) for strain in reconstructed_strains])    # [0.28, 0.67, 0.0]

The strain of each geometry point is generated (in the time slots) by accumulating its strain rates *forward* in time,
over the time range of the snapshots, using :meth:`~pygplates.Strain.accumulate`. The initial strain of each active
geometry point in the oldest time slot will be the *identity* strain (since deformation has not yet occurred). And the
accumulated strain of a geometry point will only change (going forward in time) if the point undergoes deformation
(ie, is in a deforming network in one or more time slots). Strains do not accumulate outside the time range of the
snapshots, because strain rates are zero there (see the table in
:ref:`pygplates_primer_reconstructed_geometry_time_span_queries`).

For example, the three points above have the identity strain in the oldest time slot (at 30 Ma). At present day the
strains of the first two are larger than at 10 Ma, and the third point still has the identity strain:
::

   print(all(strain == pygplates.Strain.identity for strain in zone_time_span.get_strains(30)))    # True

   strains_at_present_day = zone_time_span.get_strains(0)
   print([round(strain.get_dilatation(), 2) for strain in strains_at_present_day])                 # [0.37, 0.91, 0.0]
   print(strains_at_present_day[2] == pygplates.Strain.identity)                                   # True

.. seealso:: :ref:`pygplates_primer_strain` for how strain is accumulated from strain rates, and how to read it
   (:ref:`pygplates_primer_reading_a_strain`).

.. _pygplates_primer_reconstructed_geometry_time_span_scalar_values:

Scalar values
"""""""""""""

Each geometry point can have one or more scalar values. And each scalar value (per point) is associated with a
:class:`scalar type <pygplates.ScalarType>`.

Each scalar *type* belongs to one of two categories:

*  *Built-in scalar types*, whose scalar values *change* over time due to deformation. These are:

   * :attr:`pygplates.ScalarType.gpml_crustal_thickness`,
     :attr:`~pygplates.ScalarType.gpml_crustal_stretching_factor` and
     :attr:`~pygplates.ScalarType.gpml_crustal_thinning_factor` - see
     :ref:`pygplates_primer_reconstructed_geometry_time_span_crustal_thickness_factors`
   * :attr:`~pygplates.ScalarType.gpml_tectonic_subsidence` - see
     :ref:`pygplates_primer_reconstructed_geometry_time_span_tectonic_subsidence`

   Scalar values for these scalar types are always available. And their initial scalar values have default values (at
   the initial time). Hence the *initial_scalars* argument of :meth:`pygplates.TopologicalModel.reconstruct_geometry`
   does not need to be specified.

*  *User-defined scalar types*, whose scalar values are *constant* over time. These can be any scalar type that you
   define. They are simply a way to associate your own data with the reconstructed geometry points.

   Scalar values for these scalar types are *only* available if you define them, using the *initial_scalars* argument
   of ``reconstruct_geometry()``. For example:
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

.. note:: Alternatively, you can specify a scalar type directly to ``get_scalar_values()``. It then returns the
   ``list`` of scalar values of that scalar type (or ``None`` if the time span does not have that scalar type). For
   example:
   ::

      my_active_scalar_values_0 = reconstructed_geometry_time_span.get_scalar_values(
          10,
          my_scalar_type_0)

Between two time slots, taking the scalar values of the nearer slot (see the table in
:ref:`pygplates_primer_reconstructed_geometry_time_span_queries`) only matters for built-in scalar types, since
user-defined scalar types are constant over time.

The two sections that follow cover the built-in scalar types. They show how to give their initial values, and they
query them with methods of their own, such as
:meth:`~pygplates.ReconstructedGeometryTimeSpan.get_tectonic_subsidences`. Those methods are convenient alternatives
to calling ``get_scalar_values()`` with the scalar type.

.. _pygplates_primer_reconstructed_geometry_time_span_crustal_thickness_factors:

Crustal thickness factors
"""""""""""""""""""""""""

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
(:attr:`pygplates.ScalarType.gpml_crustal_thickness`,
:attr:`~pygplates.ScalarType.gpml_crustal_stretching_factor` or
:attr:`~pygplates.ScalarType.gpml_crustal_thinning_factor`). For example, to specify the initial crustal
thicknesses of the three points in the deforming zone (see
:ref:`pygplates_primer_reconstructed_geometry_time_span_strain_rates`):
::

   # Specify one initial crustal thickness (in kms) per initial point.
   initial_crustal_thicknesses_in_kms = [35.0, 35.0, 38.0]

   zone_time_span = deforming_model.reconstruct_geometry(
       zone_points,
       initial_time=30,
       # dict with a single entry that maps the crustal thickness scalar type to initial values...
       initial_scalars={pygplates.ScalarType.gpml_crustal_thickness: initial_crustal_thicknesses_in_kms})

The three scalar values can be queried at any reconstruction time, using
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_crustal_thicknesses`,
:meth:`~pygplates.ReconstructedGeometryTimeSpan.get_crustal_stretching_factors` and
:meth:`~pygplates.ReconstructedGeometryTimeSpan.get_crustal_thinning_factors`:
::

   reconstructed_crustal_thicknesses_in_kms = zone_time_span.get_crustal_thicknesses(10)
   reconstructed_crustal_stretching_factors = zone_time_span.get_crustal_stretching_factors(10)
   reconstructed_crustal_thinning_factors = zone_time_span.get_crustal_thinning_factors(10)

   # If none of the points are active at the reconstruction time then each of these will be 'None'.
   if reconstructed_crustal_thicknesses_in_kms:
       # The crust at the first two points has been stretched since 30 Ma, and so it is thinner. The third point is
       # in the rigid block, and has its initial values.
       print([round(thickness, 1) for thickness in reconstructed_crustal_thicknesses_in_kms])    # [27.3, 21.0, 38.0]
       print([round(factor, 2) for factor in reconstructed_crustal_stretching_factors])          # [1.28, 1.67, 1.0]
       print([round(factor, 2) for factor in reconstructed_crustal_thinning_factors])            # [0.22, 0.4, 0.0]

.. note:: Each of these is the equivalent of calling
   :meth:`~pygplates.ReconstructedGeometryTimeSpan.get_scalar_values` with its scalar type. For example:
   ::

      reconstructed_crustal_thicknesses_in_kms = zone_time_span.get_scalar_values(
          10,
          pygplates.ScalarType.gpml_crustal_thickness)

.. seealso:: :ref:`pygplates_primer_reconstructed_geometry_time_span_queries`, for how scalar values are queried when
   the requested reconstruction time is *inside* or *outside* the time range of the snapshots.

.. _pygplates_primer_reconstructed_geometry_time_span_tectonic_subsidence:

Tectonic subsidence
"""""""""""""""""""

Tectonic subsidence is one of the built-in
:ref:`scalar values <pygplates_primer_reconstructed_geometry_time_span_scalar_values>` that evolves over time due to
deformation. By default, the initial tectonic subsidence (at the initial time) is zero for each geometry point.
However you can optionally specify your own initial tectonic subsidence values (using the *initial_scalars* argument
of :meth:`pygplates.TopologicalModel.reconstruct_geometry`). For example, for the three points in the deforming zone
(see :ref:`pygplates_primer_reconstructed_geometry_time_span_strain_rates`):
::

   # Specify one initial tectonic subsidence value (in kms) per initial point.
   initial_tectonic_subsidences_in_kms = [0.5, 0.5, 1.0]

   zone_time_span = deforming_model.reconstruct_geometry(
       zone_points,
       initial_time=30,
       # dict with a single entry that maps the tectonic subsidence scalar type to initial values...
       initial_scalars={pygplates.ScalarType.gpml_tectonic_subsidence: initial_tectonic_subsidences_in_kms})

The tectonic subsidence of each reconstructed geometry point at any reconstruction time can then be queried using
:meth:`pygplates.ReconstructedGeometryTimeSpan.get_tectonic_subsidences`:
::

   reconstructed_tectonic_subsidences_in_kms = zone_time_span.get_tectonic_subsidences(10)

   # If none of the points are active at the reconstruction time then this will be 'None'.
   if reconstructed_tectonic_subsidences_in_kms:
       # The crust at the first two points has been stretched since 30 Ma, so they have subsided (by 1.4 and 2.5
       # kms). The third point is in the rigid block, and has its initial value.
       print([round(subsidence, 1) for subsidence in reconstructed_tectonic_subsidences_in_kms])
       # [1.9, 3.0, 1.0]

.. note:: This is the equivalent of:
   ::

      reconstructed_tectonic_subsidences_in_kms = zone_time_span.get_scalar_values(
          10,
          pygplates.ScalarType.gpml_tectonic_subsidence)

.. seealso:: :ref:`pygplates_primer_reconstructed_geometry_time_span_queries`, for how scalar values are queried when
   the requested reconstruction time is *inside* or *outside* the time range of the snapshots.
