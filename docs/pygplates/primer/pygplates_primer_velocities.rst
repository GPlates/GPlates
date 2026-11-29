.. _pygplates_primer_velocities:

Velocities
----------

This section covers how fast, and in which direction, a point on a plate is moving: how a velocity is calculated, which
method returns the velocity you want, and how to read the result.

.. contents::
   :local:
   :depth: 2

.. note:: The following sample codes calculate velocities:

   * :ref:`pygplates_calculate_velocities_by_plate_id`
   * :ref:`pygplates_calculate_velocities_in_dynamic_plates`
   * :ref:`pygplates_find_divergence_at_subduction_zones_and_convergence_at_ridges`


.. _pygplates_primer_what_is_a_velocity:

What a velocity is
^^^^^^^^^^^^^^^^^^

A plate moves over the globe by rotating about an axis through the centre of the globe. Its motion from one time to
a slightly younger time is a *stage rotation* (see :ref:`pygplates_primer_equivalent_stage_rotation`): a pole, and an
angle that the plate turned through in that interval. Dividing the angle by the length of the interval gives an
angular velocity :math:`\omega` about the pole, and the velocity of a point on the plate is then:

.. math::

   \mathbf{v} = R \, \omega \, (\mathbf{p} \times \mathbf{r})

...where :math:`\mathbf{p}` is the pole and :math:`\mathbf{r}` is the position of the point (both unit vectors), and
:math:`R` is the radius of the Earth. That one formula is behind every velocity in pyGPlates: directly, or, where a
velocity is interpolated (as it is inside a deforming network), in the velocities that are interpolated. It has four
consequences that are worth knowing before calling anything:

* **A plate does not have one velocity.** Every point on it has its own. The speed is
  :math:`R \, \omega \sin\theta`, where :math:`\theta` is the angle between the point and the pole: zero at the pole,
  and greatest a quarter of the way around the globe from it. The direction is along the circle around the pole that
  passes through the point. So a velocity always belongs to a position, and the position that matters is where the
  point is *at the reconstruction time*, not where it is at present day.
* **A velocity is tangent to the surface.** It is returned as a :class:`pygplates.Vector3D` in the same geocentric
  (x, y, z) axes as the points, which is good for calculating with and hard to read.
  :ref:`pygplates_primer_reading_a_velocity` converts it to North and East, or to a speed and a direction. The one
  exception is a velocity that is interpolated inside a deforming network, which is very nearly tangent (see
  :ref:`pygplates_primer_point_velocities_topologies`).
* **A velocity is an average over a time interval,** one million years by default, and not an instantaneous rate.
  :ref:`pygplates_primer_velocity_time_interval` covers which interval, and what happens at the ends of a rotation
  model.
* **A velocity is relative to the anchor plate,** because the stage rotation is.
  :ref:`pygplates_primer_velocity_anchor_plate` covers that, and the velocity of one plate relative to another.

The calculation can be done by hand, with :func:`pygplates.calculate_velocities` and a stage rotation from a
:class:`pygplates.RotationModel`:
::

   import math
   import pygplates

   rotation_model = pygplates.RotationModel('rotations.rot')

   # The motion of plate 801 (Australia) from 11 Ma to 10 Ma, relative to the anchor plate.
   stage_rotation = rotation_model.get_rotation(10, 801, 11)
   pole, angle = stage_rotation.get_euler_pole_and_angle()
   print(pole.to_lat_lon(), math.degrees(angle))    # A pole near (26.5, 30.7), and 0.588 degrees (in 1 Myr).

   # A point on plate 801 that, at 10 Ma, is at latitude -30 and longitude 132.61.
   point = pygplates.PointOnSphere(-30, 132.61)

   # The third argument is the time interval of the stage rotation, in millions of years.
   velocity = pygplates.calculate_velocities([point], stage_rotation, 1)[0]
   print(velocity.get_magnitude())                  # 60.4 (kilometres per million years)

   # The same speed, from the pole and the angle.
   angle_from_pole = pygplates.GeometryOnSphere.distance(pole, point)    # in radians
   print(pygplates.Earth.mean_radius_in_kms * abs(angle) * math.sin(angle_from_pole))    # 60.4

There is rarely a need to do it by hand, though. The methods in the next section find the stage rotation themselves.


.. _pygplates_primer_velocity_methods:

Which method to use
^^^^^^^^^^^^^^^^^^^

Every method that returns a velocity does the calculation above. Where they differ is in how they decide *which
rotation moves the point*, so choose by what you have:

* **A feature that is reconstructed by its plate ID.** Its reconstructed geometry returns the velocity of each of its
  points with :meth:`pygplates.ReconstructedFeatureGeometry.get_reconstructed_geometry_point_velocities`. The plate
  is the feature's own reconstruction plate ID. See :ref:`pygplates_primer_reconstructed_feature_velocities`.
* **Arbitrary points, and a set of static polygons.** :meth:`pygplates.ReconstructSnapshot.get_point_velocities`
  finds the reconstructed static polygon that contains each point, and uses its plate ID. See
  :ref:`pygplates_primer_point_velocities_static_polygons`.
* **Arbitrary points, and a topological model.** :meth:`pygplates.TopologicalSnapshot.get_point_velocities` finds
  the resolved plate or deforming network that contains each point. Only topologies can give a velocity inside a
  deforming region, where there is no single rotation. See :ref:`pygplates_primer_point_velocities_topologies`.
* **The points along a resolved topology,** such as a plate boundary. See
  :ref:`pygplates_primer_resolved_topology_velocities`.
* **Points that are tracked through deforming regions over time.** See
  :ref:`pygplates_primer_reconstructed_geometry_time_span_velocities`.
* **A rotation that is not simply a plate's motion relative to the anchor plate,** such as a rotation you have
  composed yourself. Then call :func:`pygplates.calculate_velocities` with it, as above.

All of them except :func:`pygplates.calculate_velocities` take the same four optional arguments
(``velocity_delta_time``, ``velocity_delta_time_type``, ``velocity_units`` and ``earth_radius_in_kms``), which are
covered in :ref:`pygplates_primer_velocity_units` and :ref:`pygplates_primer_velocity_time_interval`.


.. _pygplates_primer_reconstructed_feature_velocities:

The velocity of a reconstructed feature
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A :class:`pygplates.ReconstructedFeatureGeometry` (see :ref:`pygplates_primer_reconstructed_feature_geometries`)
knows its feature's plate ID, the rotation model and the reconstruction time, which is everything a velocity needs:
::

   site = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_unclassified_feature,
       pygplates.PointOnSphere(-25, 135),
       name='Site',
       reconstruction_plate_id=801)

   reconstruct_snapshot = pygplates.ReconstructSnapshot(site, rotation_model, 10)
   reconstructed_site = reconstruct_snapshot.get_reconstructed_geometries()[0]

   site_points = reconstructed_site.get_reconstructed_geometry_points()
   site_velocities = reconstructed_site.get_reconstructed_geometry_point_velocities()
   for site_point, site_velocity in zip(site_points, site_velocities):
       print(site_point.to_lat_lon(), site_velocity.get_magnitude())    # (-30.0, 132.61) and 60.4

There is one velocity for each reconstructed point, in the same order, whatever the type of the geometry. This is the
calculation that was done by hand above: the point used there is where the site is at 10 Ma.

.. warning:: When calculating by hand, give :func:`pygplates.calculate_velocities` the *reconstructed* points. A
   stage rotation from 11 Ma to 10 Ma describes motion in the positions of 10 Ma. Give it the present day points and
   there is no error, only the velocity of some other place on the plate:
   ::

      wrong_velocity = pygplates.calculate_velocities([site.get_geometry()], stage_rotation, 1)[0]
      print(wrong_velocity.get_magnitude())    # 60.27 instead of 60.44

   The difference is small here because the site has not moved far in 10 Myr. It grows with the reconstruction time.

Three kinds of feature need a comment:

* A feature with **no reconstruction plate ID** is reconstructed as plate 0. If the anchor plate is also 0 (the
  default) then it does not move, and its velocity is zero.
* A feature reconstructed by **half-stage rotation**, such as a mid-ocean ridge (see
  :ref:`pygplates_primer_what_reconstruction_does`), has the velocity of that half-stage motion. It moves with neither
  of the plates beside it, but roughly midway between them.
* The seed point of a **flowline** does the same
  (:meth:`pygplates.ReconstructedFlowline.get_reconstructed_seed_point_velocity`). The seed point of a **motion path**
  (:meth:`pygplates.ReconstructedMotionPath.get_reconstructed_seed_point_velocity`) has the velocity of its
  reconstruction plate ID relative to the *anchor* plate, and not relative to the motion path's relative plate.

::

   flowline_snapshot = pygplates.ReconstructSnapshot('flowline.gpml', rotation_model, 10)
   reconstructed_flowline = flowline_snapshot.get_reconstructed_geometries(pygplates.ReconstructType.flowline)[0]

   # The plates to the left and right (201 and 701) both move at 23 km/Myr here, in roughly opposite directions.
   print(reconstructed_flowline.get_reconstructed_seed_point_velocity().get_magnitude())    # 5.15


.. _pygplates_primer_velocity_units:

Units and the radius of the Earth
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Velocities are in kilometres per million years unless ``velocity_units`` asks for centimetres per year. The two values
of :class:`pygplates.VelocityUnits` differ by a factor of ten: 1 cm/yr is 10 km/Myr.
::

   site_velocity = reconstructed_site.get_reconstructed_geometry_point_velocities(
       velocity_units=pygplates.VelocityUnits.cms_per_yr)[0]
   print(site_velocity.get_magnitude())    # 6.04 (centimetres per year)

A rotation gives an *angular* velocity, and it takes a radius to turn that into a speed over the ground. That is
``earth_radius_in_kms``, which defaults to the mean radius ``pygplates.Earth.mean_radius_in_kms`` (6371.009). Every
speed scales with it: the site above moves at 60.50 km/Myr with ``pygplates.Earth.equatorial_radius_in_kms`` instead of
60.44. Use one radius throughout a piece of work, the same one as for any distances it is compared with (see
:ref:`pygplates_primer_distances`).


.. _pygplates_primer_velocity_time_interval:

The time interval
^^^^^^^^^^^^^^^^^

A velocity at reconstruction time :math:`t` comes from the stage rotation over an interval of length
:math:`\delta t` near :math:`t`. The length is ``velocity_delta_time``, in millions of years, and defaults to 1. Where
the interval sits is ``velocity_delta_time_type``, a :class:`pygplates.VelocityDeltaTimeType`:

============================== ============================================== ==========================
Value                          Interval                                       Site speed at 10 Ma
============================== ============================================== ==========================
``t_plus_delta_t_to_t``        From :math:`t + \delta t` to :math:`t`         60.44 (from 11 Ma to 10 Ma)
                               (the default).
``t_to_t_minus_delta_t``       From :math:`t` to :math:`t - \delta t`.        60.24 (from 10 Ma to 9 Ma)
``t_plus_minus_half_delta_t``  From :math:`t + \delta t / 2` to               60.39 (from 10.5 Ma to 9.5 Ma)
                               :math:`t - \delta t / 2`.
============================== ============================================== ==========================

Time increases into the past, so :math:`t + \delta t` is *older* than :math:`t`. The default therefore looks at the
motion that *brought* the point to where it is at :math:`t`.
::

   site_velocity = reconstructed_site.get_reconstructed_geometry_point_velocities(
       velocity_delta_time_type=pygplates.VelocityDeltaTimeType.t_plus_minus_half_delta_t)[0]
   print(site_velocity.get_magnitude())    # 60.39

How long to make the interval
"""""""""""""""""""""""""""""

A rotation file holds a plate's poles at a list of times, often several million years apart, and the motion between
two of those times is interpolated, which makes it steady relative to the plate's fixed plate. So the velocity changes
most where an interval crosses one of those times, and there a longer interval blends more of the motion on either
side. (Relative to the anchor plate the motion is a chain of such rotations, one for each plate along the plate
circuit path, so the times of all of those plates matter, and the velocity drifts a little between them.) In the
:ref:`example rotation file <pygplates_primer_example_files>` (``rotations.rot``) plate 801 has a pole at 10.9 Ma. For
the site at 10.4 Ma:

=================== ===============
velocity_delta_time Speed (km/Myr)
=================== ===============
0.1                 60.80
1 (the default)     59.00
5                   57.53
=================== ===============

The interval of 0.1 Myr (10.5 Ma to 10.4 Ma) lies wholly on the young side of 10.9 Ma. The other two straddle it. None
of them is wrong, they answer different questions. A short interval gives the motion at that time, and a long one
gives a smoother velocity that is less sensitive to exactly when the model changes its poles.

``velocity_delta_time`` must be positive.

.. note:: Only some methods check that. :meth:`pygplates.ReconstructedGeometryTimeSpan.get_velocities`,
   :meth:`pygplates.NetworkTriangulation.Vertex.get_velocity`,
   :meth:`pygplates.TopologicalSnapshot.calculate_plate_boundary_statistics` and the constructors of
   :class:`pygplates.NetRotationModel` and :class:`pygplates.NetRotationSnapshot` raise ``ValueError`` for an
   interval that is zero or negative. The others return a velocity that means nothing, such as zero.

At present day, and at the old end of a rotation model
""""""""""""""""""""""""""""""""""""""""""""""""""""""

An interval can reach a time at which the rotation model has no rotation for the plate. There are two ways for that
to happen, and the methods that find their own stage rotation handle both by moving the interval:

* **The young end of the interval is in the future** (a negative time), as it is at present day with
  ``t_to_t_minus_delta_t``. Most rotation files stop at 0 Ma, so the interval from :math:`\delta t` to 0 is used
  instead. At present day all three interval types then give the same velocity (60.43 km/Myr for the site). This
  only happens when the old end of the interval is not in the future as well.
* **The old end of the interval is older than the plate's oldest rotation.** Then the interval from :math:`t` to
  :math:`t - \delta t` is used instead.

.. note:: The interval is moved for a point that moves with a plate ID, which includes the vertices of a deforming
   network. It is *not* moved for a geometry that is reconstructed by half-stage rotation, such as a mid-ocean ridge or
   a flowline. At present day, with rotations that stop at 0 Ma, ``t_to_t_minus_delta_t`` gives such a geometry a
   velocity of zero and ``t_plus_minus_half_delta_t`` gives it half of its velocity. Use the default interval type
   there. Nor is the interval moved for the rigid plates of a net rotation (see
   :ref:`pygplates_primer_net_rotation_time_interval`).

If that does not help either, because the reconstruction time itself is outside the plate's rotations, then the
velocity is **zero, and there is no error**:
::

   africa_site = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_unclassified_feature,
       pygplates.PointOnSphere(0, 20),
       reconstruction_plate_id=701)

   # In 'rotations.rot' the rotations of plate 701 go back to 141 Ma.
   for time in (140.5, 141, 141.5):
       reconstructed_africa_site = pygplates.ReconstructSnapshot(
           africa_site, rotation_model, time).get_reconstructed_geometries()[0]
       africa_velocity = reconstructed_africa_site.get_reconstructed_geometry_point_velocities()[0]
       print(time, africa_velocity.get_magnitude())    # 6.76 at 140.5 and at 141, then 0.0 at 141.5

So a band of zero velocities in the oldest part of a result usually means that the rotation model has run out, not
that the plates stood still.

.. warning:: None of this happens when calculating by hand. When a :class:`pygplates.RotationModel` cannot find the
   plate at *either* end of a stage rotation, the whole stage rotation is the identity rotation. So every velocity
   from it is zero, nothing moves the interval to rescue it, and again there is no error:
   ::

      # Present day, with the interval from 0 Ma to -1 Ma.
      stage_rotation_into_future = rotation_model.get_rotation(-1, 801, 0)
      print(stage_rotation_into_future.represents_identity_rotation())    # True, so every velocity is zero


.. _pygplates_primer_reading_a_velocity:

Reading a velocity
^^^^^^^^^^^^^^^^^^

A velocity is a geocentric :class:`pygplates.Vector3D`. :class:`pygplates.LocalCartesian` converts it to the North,
East and Down directions at the point, or to a magnitude, an azimuth (clockwise from North) and an inclination. Both
are described in :ref:`pygplates_primer_local_cartesian`. For the velocity of a rigid plate the Down component and
the inclination are zero, since the velocity is tangent to the surface.
::

   site_point = reconstructed_site.get_reconstructed_geometry_points()[0]
   site_velocity = reconstructed_site.get_reconstructed_geometry_point_velocities()[0]
   print(site_velocity.to_xyz())    # (-33.5, 8.1, 49.6), which says little

   north, east, down = pygplates.LocalCartesian.convert_from_geocentric_to_north_east_down(
       site_point, site_velocity).to_xyz()
   print(north, east)               # 57.3 North and 19.2 East

   speed, azimuth, inclination = pygplates.LocalCartesian.convert_from_geocentric_to_magnitude_azimuth_inclination(
       site_point, site_velocity)
   print(speed, math.degrees(azimuth))    # 60.4 km/Myr, towards 18.6 degrees East of North

Both functions also accept a sequence of points and a sequence of velocities, and convert each velocity at its own
point. North and East are different directions at different places, so the point given with a velocity must be the
one that the velocity was calculated at: the reconstructed point, not the present day one.


.. _pygplates_primer_velocity_anchor_plate:

Velocities are relative to the anchor plate
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A velocity is motion relative to whatever is held still, and that is the anchor plate (see
:ref:`pygplates_primer_reconstruction_anchor_plate`). With the default anchor plate 0, a velocity is relative to the
rotation model's absolute reference frame. Change the anchor plate and both the reconstructed position and the
velocity change:
::

   for anchor_plate_id in (0, 802, 801):
       anchored_site = pygplates.ReconstructSnapshot(
           site, rotation_model, 10, anchor_plate_id=anchor_plate_id).get_reconstructed_geometries()[0]
       print(anchor_plate_id,
             anchored_site.get_reconstructed_geometry().to_lat_lon(),
             anchored_site.get_reconstructed_geometry_point_velocities()[0].get_magnitude())

   #   0 (-30.0, 132.61) 60.4
   # 802 (-30.79, 134.09) 64.6     Australia moves faster relative to Antarctica (802) than it does absolutely.
   # 801 (-25.0, 135.0) 0.0        Nothing on plate 801 moves relative to plate 801.

A velocity and a position from one anchor plate belong together. The velocity relative to plate 802 above is a vector
at the position relative to plate 802. It should not be drawn at the position relative to plate 0, where the site is
in every other dataset reconstructed the default way.

To get the velocity of one plate relative to another *in the default reference frame*, calculate the velocity of each
plate at the same point and subtract:
::

   # Where the site is at 10 Ma (relative to the default anchor plate).
   point = pygplates.ReconstructSnapshot(
       site, rotation_model, 10).get_reconstructed_geometries()[0].get_reconstructed_geometry()

   velocity_801 = pygplates.calculate_velocities([point], rotation_model.get_rotation(10, 801, 11), 1)[0]
   velocity_802 = pygplates.calculate_velocities([point], rotation_model.get_rotation(10, 802, 11), 1)[0]

   # The velocity of plate 801 relative to plate 802, at 'point'.
   relative_velocity = velocity_801 - velocity_802
   print(velocity_801.get_magnitude(), velocity_802.get_magnitude(), relative_velocity.get_magnitude())
   # 60.4, 12.1 and 64.6

This is what a plate boundary needs, where the two plates meet at the same point. The convergence velocity of a
:class:`pygplates.PlateBoundaryStatistic` is such a difference, the right plate relative to the left plate (see
:ref:`pygplates_primer_plate_boundary_statistics`).

.. note:: ``rotation_model.get_rotation(10, 801, 11, fixed_plate_id=802)`` is also the motion of plate 801 relative
   to plate 802, but it is expressed in the frame in which plate 802 is held still. It gives the same velocities as
   anchoring plate 802 does, and like them it belongs with positions that are reconstructed relative to plate 802.


.. _pygplates_primer_point_velocities:

Velocities at arbitrary points
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A grid of points has no plate IDs. To get a velocity at each point, something must first say which plate the point is
on *at the reconstruction time*: a set of static polygons, or a topological model. This is a query at a reconstruction
time, so topologies are the better choice where they exist (see :ref:`pygplates_primer_static_polygons_vs_topologies`),
and they are the only choice in a deforming region.

Both snapshots take a sequence of points (:class:`pygplates.PointOnSphere`, or (latitude, longitude) tuples, among
others) and return a list with one entry per point, which is ``None`` for a point that is not inside anything. Test
an entry with ``is None`` and not by its truth, to be clear that a zero velocity is a velocity. Both can also return
where each point was found, and there they differ: for a point that is not inside anything, the static polygon is
``None``, but the :class:`pygplates.TopologyPointLocation` is never ``None`` (ask it instead, as below).

.. _pygplates_primer_point_velocities_static_polygons:

With static polygons
""""""""""""""""""""

:meth:`pygplates.ReconstructSnapshot.get_point_velocities` uses the reconstructed polygons in the snapshot as plates.
The :ref:`example files <pygplates_primer_example_files>` have no static polygons, so this one is made here:
::

   australia = pygplates.Feature.create_reconstructable_feature(
       pygplates.FeatureType.gpml_unclassified_feature,
       pygplates.PolygonOnSphere([(-10, 112), (-40, 112), (-40, 155), (-10, 155)]),
       name='Australia',
       reconstruction_plate_id=801)

   static_polygon_snapshot = pygplates.ReconstructSnapshot(australia, rotation_model, 10)

   points = [(-30, 130), (-60, 130)]
   velocities, static_polygons = static_polygon_snapshot.get_point_velocities(
       points,
       return_point_locations=True)
   for point, velocity, static_polygon in zip(points, velocities, static_polygons):
       if velocity is None:
           print(point, 'is outside every static polygon')                      # (-60, 130)
       else:
           print(point, static_polygon.get_feature().get_name(), velocity.get_magnitude())
           # (-30, 130) Australia 61.3

The points are positions at the reconstruction time (10 Ma here), and they are tested against the polygons as
reconstructed to that time. ``return_point_locations`` also returns the
:class:`pygplates.ReconstructedFeatureGeometry` of the polygon that contains each point. Without it only the list of
velocities is returned.

Static polygons can overlap once they are reconstructed, and then the first one found wins. The
``sort_reconstructed_static_polygons`` argument, a :class:`pygplates.SortReconstructedStaticPolygons`, sets the search
order: from the highest plate ID to the lowest (the default), from the largest area to the smallest, or (with ``None``)
in the order of the features. The consequences are the same as for plate partitioning (see
:ref:`pygplates_primer_partition_sort_order`).

.. _pygplates_primer_point_velocities_topologies:

With topologies
"""""""""""""""

:meth:`pygplates.TopologicalSnapshot.get_point_velocities` uses the resolved plates and deforming networks of a
:class:`pygplates.TopologicalSnapshot` (see :ref:`pygplates_primer_topological_snapshot`). The topologies in the
:ref:`example files <pygplates_primer_example_files>` do not move, so this example builds two small ones that do: a
rigid plate that moves as plate 801, and a deforming zone along its northern side, between a line that moves with
plate 801 and a line that does not move. This is how they are arranged at 10 Ma (not to scale), the time that the
examples resolve them at:
::

                   Zone north (does not move)
             +-------------------------------------+
             |          Zone (deforming)           |
   +---------+ - - - - - - - - - - - - - - - - - - +---------+   Plate north (moves with plate 801)
   |         | inside both the plate and the zone  |         |
   |         +-------------------------------------+         |
   |            Zone south (moves with plate 801)            |
   |                                                         |
   |                      Plate (rigid)                      |
   |                                                         |
   +---------------------------------------------------------+
               Plate south (moves with plate 801)

The zone is laid over the northern part of the plate, so a point between 'Zone south' and 'Plate north' is inside both
topologies. Plate 801 moves north, so 'Zone south' closes on 'Zone north', and the zone between them is shortened.
Each topology has two sections, a southern line and a northern line. The ends of the southern line bend north and the
ends of the northern line bend south, so the two cross at both ends and enclose the topology (the diagram draws those
ends as straight sides):
::

   def create_line(name, plate_id, lat_lon_points):
       return pygplates.Feature.create_reconstructable_feature(
           pygplates.FeatureType.gpml_unclassified_feature,
           pygplates.PolylineOnSphere(lat_lon_points),
           name=name,
           reconstruction_plate_id=plate_id)

   def create_topology(feature_type, topological_geometry_type, name, lines):
       sections = [
           pygplates.GpmlTopologicalSection.create(line, topological_geometry_type=topological_geometry_type)
           for line in lines]
       return pygplates.Feature.create_topological_feature(
           feature_type, topological_geometry_type(sections), name=name)

   plate_south = create_line('Plate south', 801, [(-20, 105), (-50, 120), (-50, 140), (-20, 155)])
   plate_north = create_line('Plate north', 801, [(-55, 105), (-25, 120), (-25, 140), (-55, 155)])
   zone_south = create_line('Zone south', 801, [(-10, 115), (-32, 122), (-32, 138), (-10, 145)])
   zone_north = create_line('Zone north', 0, [(-40, 115), (-22, 122), (-22, 138), (-40, 145)])

   plate = create_topology(
       pygplates.FeatureType.gpml_topological_closed_plate_boundary, pygplates.GpmlTopologicalPolygon,
       'Plate', [plate_south, plate_north])
   plate.set_reconstruction_plate_id(801)
   zone = create_topology(
       pygplates.FeatureType.gpml_topological_network, pygplates.GpmlTopologicalNetwork,
       'Zone', [zone_south, zone_north])

   topological_model = pygplates.TopologicalModel(
       [plate_south, plate_north, zone_south, zone_north, plate, zone],
       rotation_model)
   topological_snapshot = topological_model.topological_snapshot(10)

At 10 Ma the plate covers latitudes -55 to -30 along longitude 130, and the zone covers -37 to -22, so they overlap
from -37 to -30:
::

   points = [(-45, 130), (-33, 130), (-25, 130), (-5, 130)]
   velocities, point_locations = topological_snapshot.get_point_velocities(
       points,
       return_point_locations=True)
   for point, velocity, point_location in zip(points, velocities, point_locations):
       if point_location.located_in_resolved_network():
           where = point_location.located_in_resolved_network().get_feature().get_name()
       elif point_location.located_in_resolved_boundary():
           where = point_location.located_in_resolved_boundary().get_feature().get_name()
       else:
           where = None
       print(point, where, velocity.get_magnitude() if velocity is not None else None)

   # (-45, 130) Plate 59.4
   # (-33, 130) Zone 42.0       Inside both the plate and the zone: the network wins.
   # (-25, 130) Zone 11.7
   # (-5, 130) None None

* A point inside a rigid plate gets the velocity of the plate's reconstruction plate ID (plate 0 if the topology has
  none).
* A point inside a deforming network gets a velocity that is interpolated from the velocities of the network's
  vertices, which each move with their own feature. Across the zone above the speed falls from that of plate 801 on
  the southern side to zero on the northern side. A point inside one of a network's interior rigid blocks (see
  :ref:`pygplates_primer_rigid_blocks`) gets the velocity of that block.
* The interpolated velocity is a weighted sum of the vertex velocities as 3D vectors. Each of those is tangent to the
  surface at its own vertex and not at the point, so the sum has a small Down component, and ``get_magnitude()``
  includes it. It grows with the size of the triangles. In the zone above, whose triangles are far larger than those
  of a real network, it is 1.6 km/Myr of the 42.0 at the second point. Use the North and East components (see
  :ref:`pygplates_primer_reading_a_velocity`) where that matters.
* A network takes priority over a rigid plate, since networks are usually laid over the plates. The second point
  above is inside both.
* ``resolve_topology_types`` restricts the search. With ``pygplates.ResolveTopologyType.boundary`` the networks are
  ignored, the second point gets the rigid velocity of the plate (60.9), and the third point gets ``None``.

Each :class:`pygplates.TopologyPointLocation` says which resolved topology was used, which is how to tell a rigid
velocity from a deforming one afterwards. To ask a single resolved topology rather than the whole snapshot, use
:meth:`pygplates.ResolvedTopologicalBoundary.get_point_velocity` or
:meth:`pygplates.ResolvedTopologicalNetwork.get_point_velocity`. They return ``None`` for a point outside that
topology.

A grid of velocities
""""""""""""""""""""

The usual job is a velocity at every node of a regular grid, as North and East components:
::

   grid_points = [(latitude, longitude) for latitude in range(-50, -19, 10) for longitude in range(120, 141, 10)]
   grid_velocities = topological_snapshot.get_point_velocities(
       grid_points,
       velocity_units=pygplates.VelocityUnits.cms_per_yr)

   # Keep the grid points that are inside a topology.
   located_points = []
   located_velocities = []
   for grid_point, grid_velocity in zip(grid_points, grid_velocities):
       if grid_velocity is not None:
           located_points.append(grid_point)
           located_velocities.append(grid_velocity)

   north_east_down_velocities = pygplates.LocalCartesian.convert_from_geocentric_to_north_east_down(
       located_points, located_velocities)
   for (latitude, longitude), north_east_down in zip(located_points, north_east_down_velocities):
       north, east, down = north_east_down.to_xyz()
       print(latitude, longitude, north, east)    # The first is: -50 120 5.86 cm/yr North and 1.93 cm/yr East

One call with all the points is faster than a call for each point, as it is for point locations (see
:ref:`pygplates_primer_partition_many_points`).


.. _pygplates_primer_resolved_topology_velocities:

Velocities along resolved topologies
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

The boundary of a resolved topology is assembled from pieces of other features, such as ridges and trenches, and
each of those features moves in its own way: a trench with its plate ID, a ridge by half-stage rotation. So the
velocity of a point *on* the boundary is the velocity of the feature that contributed it, and not the velocity of the
plate that the boundary encloses.
``get_resolved_geometry_point_velocities()`` returns them, in the order of ``get_resolved_geometry_points()``, and
``get_resolved_geometry_point_features()`` returns the feature behind each one:
::

   for resolved_topology in topological_snapshot.get_resolved_topologies():
       print(resolved_topology.get_feature().get_name())
       for feature, velocity in zip(
               resolved_topology.get_resolved_geometry_point_features(),
               resolved_topology.get_resolved_geometry_point_velocities()):
           print('  ', feature.get_name(), velocity.get_magnitude())

   # For 'Plate': eight points at 54 to 64 km/Myr, since both of its lines move with plate 801.
   # For 'Zone': four points of 'Zone south' at 58 to 64 km/Myr, then four points of 'Zone north' at 0.0

The point where two sections cross belongs to both of them, so it appears twice, once with the velocity of each.

The same pair of methods is on :class:`pygplates.ResolvedTopologicalLine`,
:class:`pygplates.ResolvedTopologicalBoundary`, :class:`pygplates.ResolvedTopologicalNetwork`,
:class:`pygplates.ResolvedTopologicalSubSegment` and :class:`pygplates.ResolvedTopologicalSharedSubSegment`. Three
related queries are covered elsewhere:

* For the velocities of the two plates on either side of a boundary, and how fast they converge, see
  :ref:`pygplates_primer_plate_boundary_statistics`.
* For the velocity of each vertex of a deforming network's triangulation
  (:meth:`pygplates.NetworkTriangulation.Vertex.get_velocity`), see :ref:`pygplates_primer_network_triangulation`.
* For the velocities of points that are reconstructed through topologies over a span of time
  (:meth:`pygplates.ReconstructedGeometryTimeSpan.get_velocities`), see
  :ref:`pygplates_primer_reconstructed_geometry_time_span_velocities`.
