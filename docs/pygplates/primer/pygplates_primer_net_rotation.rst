.. _pygplates_primer_net_rotation:

Net rotation
------------

This section covers the net rotation of the plates: what it is, how to calculate it from topologies, how to read the
result, and what the result does and does not mean for a single plate or for topologies that do not cover the globe.

.. contents::
   :local:
   :depth: 2

.. note:: The following sample code calculates net rotation:

   * :ref:`pygplates_calculate_net_rotation`


.. _pygplates_primer_what_is_net_rotation:

What is net rotation?
^^^^^^^^^^^^^^^^^^^^^

Each plate rotates about its own pole, at its own rate. The *net rotation* is the single rotation that is left over
when the motion of the whole surface is added up: the rate at which the lithosphere, taken as one shell, rotates
relative to whatever the plate motions are measured against. It is used as a test of absolute plate motion models,
since the lithosphere is not expected to rotate quickly relative to the mantle beneath it.

Net rotation is defined as an integral over the surface of the globe (see
:ref:`pygplates_primer_net_rotation_mathematics`). PyGPlates approximates the integral by sampling at points
distributed across the globe. At each point it finds the resolved topology that contains the point, and adds that
topology's contribution, weighted by the area that the point stands for.


.. _pygplates_primer_calculating_net_rotation:

Calculating net rotation
^^^^^^^^^^^^^^^^^^^^^^^^

Net rotation is calculated from resolved topologies (see :ref:`pygplates_primer_topologies`), so it starts from a
:class:`pygplates.TopologicalModel`, or from one of its :class:`snapshots<pygplates.TopologicalSnapshot>`:

* A :class:`pygplates.NetRotationModel` wraps a topological model, and returns a
  :class:`pygplates.NetRotationSnapshot` for any reconstruction time with
  :meth:`~pygplates.NetRotationModel.net_rotation_snapshot`. Use this for a series of times.
* A net rotation snapshot can also be created directly from a topological snapshot.

The topologies in the :ref:`example files <pygplates_primer_example_files>` do not move, so their net rotation is
zero. The examples on this page use the two small topologies of the
:ref:`Velocities page <pygplates_primer_point_velocities_topologies>` instead: a rigid plate that moves as plate 801,
and a deforming zone that is laid over its northern side. This is how they are arranged at 10 Ma (not to scale), the
time that most of the examples resolve them at:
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

The zone is between a line that moves with plate 801 and a line that does not move. Where the zone lies over the
plate, between 'Zone south' and 'Plate north', a point is inside both topologies. This builds the two topologies (the
two lines of each one cross at both ends), and calculates their net rotation at 10 Ma:
::

   import math
   import pygplates

   rotation_model = pygplates.RotationModel('rotations.rot')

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

   net_rotation_model = pygplates.NetRotationModel(
       topological_model, 1.0, pygplates.VelocityDeltaTimeType.t_plus_delta_t_to_t)
   net_rotation_snapshot = net_rotation_model.net_rotation_snapshot(10)

   total_net_rotation = net_rotation_snapshot.get_total_net_rotation()

A snapshot answers two questions. :meth:`pygplates.NetRotationSnapshot.get_total_net_rotation` is the net rotation of
everything, and :meth:`~pygplates.NetRotationSnapshot.get_net_rotation` is the net rotation of a single resolved
topology (or, with no argument, a ``dict`` of all of them). Each is a :class:`pygplates.NetRotation`.


.. _pygplates_primer_reading_a_net_rotation:

Reading a net rotation
^^^^^^^^^^^^^^^^^^^^^^

A :class:`pygplates.NetRotation` can be read in two ways. :meth:`~pygplates.NetRotation.get_rotation_rate_vector`
returns it as a rotation rate vector (a :class:`pygplates.Vector3D`), whose direction is the pole and whose magnitude
is the rate in radians per million years. :meth:`~pygplates.NetRotation.get_finite_rotation` returns it as the
:class:`finite rotation <pygplates.FiniteRotation>` over one million years:
::

   def describe(net_rotation):
       rotation_rate_vector = net_rotation.get_rotation_rate_vector()
       pole_latitude, pole_longitude = pygplates.PointOnSphere(
           rotation_rate_vector.to_normalised().to_xyz()).to_lat_lon()
       degrees_per_myr = math.degrees(rotation_rate_vector.get_magnitude())
       return pole_latitude, pole_longitude, degrees_per_myr, net_rotation.get_area()

   print(describe(total_net_rotation))    # (12.39, 48.20, 0.6489, 0.19436)

   pole_latitude, pole_longitude, angle_degrees = (
       total_net_rotation.get_finite_rotation().get_lat_lon_euler_pole_and_angle_degrees())
   print(pole_latitude, pole_longitude, angle_degrees)    # 12.39 48.20 0.6489

* ``get_finite_rotation()`` is always over *one* million years, whatever the velocity time interval was.
  :meth:`~pygplates.NetRotation.convert_rotation_rate_vector_to_finite_rotation` makes a finite rotation over another
  interval, and :meth:`~pygplates.NetRotation.convert_finite_rotation_to_rotation_rate_vector` goes the other way.
* A zero net rotation has no pole: the rotation rate vector is the zero vector (so normalising it, as above, raises an
  error), and the finite rotation is the identity rotation.
* :meth:`~pygplates.NetRotation.get_area` is the area that was sampled, in steradians (multiply by the square of
  :class:`pygplates.Earth.mean_radius_in_kms <pygplates.Earth>` for square kilometres). It is the sum of the areas of
  the sample points, so it is only as accurate as the sample points are dense. For an accurate area use
  :meth:`pygplates.PolygonOnSphere.get_area` on the resolved boundary.
* Net rotations can be added, with ``+`` and ``+=``. They cannot be compared: ``==`` and ``!=`` raise ``TypeError``,
  since two net rotations can have the same rotation but cover different areas.

The net rotation of each resolved topology, from :meth:`pygplates.NetRotationSnapshot.get_net_rotation`:
::

   for resolved_topology, net_rotation in net_rotation_snapshot.get_net_rotation().items():
       print(resolved_topology.get_feature().get_name(), describe(net_rotation))

   # Plate (11.18, 47.85, 0.8038, 0.12199)
   # Zone (16.60, 49.44, 0.3893, 0.07237)

Only the topologies that contain at least one sample point are in the ``dict``. Asking for one that is not, with
``net_rotation_snapshot.get_net_rotation(resolved_topology)``, returns ``None``.


.. _pygplates_primer_net_rotation_meaning:

What the numbers mean
^^^^^^^^^^^^^^^^^^^^^

Four rules say what these numbers mean, and what they do not. The first, about which topology a sample point counts
towards, is behind the next two.

.. _pygplates_primer_net_rotation_point_topology:

Each sample point counts towards one topology
"""""""""""""""""""""""""""""""""""""""""""""

A net rotation is a sum over sample points, which by default are spread over the whole globe (see
:ref:`pygplates_primer_net_rotation_point_distribution`). Each sample point counts towards one resolved topology at
most, and gets its rotation from that topology:

* A point inside a rigid plate gets the stage rotation of the plate's reconstruction plate ID (plate 0 if the topology
  has none).
* A point inside a deforming network gets a rotation that varies from point to point. It comes from the stage
  rotations of the three vertices of the triangle that contains the point, interpolated linearly (with barycentric
  weights) across the triangle. That is not quite how a
  :ref:`velocity inside a network <pygplates_primer_point_velocities_topologies>` is interpolated, which uses natural
  neighbour weights. A point inside one of a network's interior rigid blocks (see
  :ref:`pygplates_primer_rigid_blocks`) gets the stage rotation of that block.
* A point inside more than one topology counts towards one of them only. A deforming network takes priority over a
  rigid plate, as it does for velocities. If two rigid plates overlap then the first one found gets the point.
* A point outside every resolved topology counts towards nothing, and neither does its area.

So the net rotation of a topology comes from its own sample points, and its area
(:meth:`pygplates.NetRotation.get_area`) is the sum of their areas. That is why the area sampled for 'Plate' above
(0.122) is less than the area of its polygon (0.155): the zone took the sample points where it lies over the plate
(see the diagram in :ref:`pygplates_primer_calculating_net_rotation`).

.. _pygplates_primer_net_rotation_of_one_plate:

The net rotation of one plate is not the rotation of the plate
""""""""""""""""""""""""""""""""""""""""""""""""""""""""""""""

Plate 801 rotates at 0.588 degrees per million years about a pole at (26.5, 30.7):
::

   stage_rotation = rotation_model.get_rotation(10, 801, 11)
   print(stage_rotation.get_lat_lon_euler_pole_and_angle_degrees())    # (26.48, 30.71, 0.5883)

...but the net rotation of 'Plate', which moves rigidly with plate 801, was 0.804 degrees per million years about a
pole at (11.2, 47.8). That is not an error. A net rotation is made from the velocities of its sample points, and the
rotation of a plate is a different thing from the velocities of its points: a plate that sits on its own rotation pole
turns on the spot, and its points hardly move, while the points of a plate that is far from its rotation pole move
fast (see :ref:`pygplates_primer_what_is_a_velocity`). For a plate that is small compared with the globe, the rule is:

* **The rate** of its net rotation is the rate of the plate, multiplied by the sine of the angle between the plate and
  its rotation pole, and by 1.5. So it is close to zero for a plate on its rotation pole, and 1.5 times the rate of
  the plate for a plate that is 90 degrees from its rotation pole.
* **The pole** of its net rotation is 90 degrees from the plate, in the direction of the plate's rotation pole. So it
  is the plate's rotation pole only when that is 90 degrees from the plate.

The factor of 1.5 is what makes the net rotation of a plate that covers the whole globe equal to its rotation. For
where the factor and the rule come from, see :ref:`pygplates_primer_net_rotation_normalisation` and
:ref:`pygplates_primer_net_rotation_single_topology`. 'Plate' is 112 degrees from the rotation pole of plate 801 and,
although it is not a small plate, the rule comes close:
::

   # The one rigid plate of the topological snapshot, and its net rotation.
   resolved_plate = net_rotation_snapshot.get_topological_snapshot().get_resolved_topologies(
       pygplates.ResolveTopologyType.boundary)[0]
   plate_net_rotation = net_rotation_snapshot.get_net_rotation(resolved_plate)

   plate_position = resolved_plate.get_resolved_boundary().get_boundary_centroid()
   plate_pole, plate_angle = stage_rotation.get_euler_pole_and_angle()
   angle_from_pole = pygplates.GeometryOnSphere.distance(plate_position, plate_pole)    # in radians

   print(math.degrees(angle_from_pole))                                  # 112.2
   print(1.5 * math.sin(angle_from_pole) * math.degrees(plate_angle))    # 0.817, close to the 0.804 above

   net_rotation_pole, net_rotation_angle = plate_net_rotation.get_finite_rotation().get_euler_pole_and_angle()
   print(math.degrees(pygplates.GeometryOnSphere.distance(plate_position, net_rotation_pole)))    # 89.9

So the net rotation of a single topology is its *contribution* to the total, and it is not the way to get the rotation
of a plate (for that, see :ref:`pygplates_primer_equivalent_stage_rotation`). The total is the average of the
contributions, weighted by their areas:
::

   weighted_sum = pygplates.Vector3D(0, 0, 0)
   area_sum = 0
   for net_rotation in net_rotation_snapshot.get_net_rotation().values():
       weighted_sum = weighted_sum + net_rotation.get_area() * net_rotation.get_rotation_rate_vector()
       area_sum += net_rotation.get_area()
   area_weighted_mean = (1 / area_sum) * weighted_sum

   print(area_weighted_mean.to_xyz())                                  # (0.007373, 0.008246, 0.002431)
   print(total_net_rotation.get_rotation_rate_vector().to_xyz())       # (0.007373, 0.008246, 0.002431)

Adding the net rotations with ``+`` gives the same total, since a :class:`pygplates.NetRotation` carries its area with
it.

.. _pygplates_primer_net_rotation_of_area:

The total is the net rotation of the area that the topologies cover
"""""""""""""""""""""""""""""""""""""""""""""""""""""""""""""""""""

The total is the net rotation of the part of the globe that the resolved topologies cover, and of nothing else. A
sample point outside every resolved topology is left out, and its area with it: it is not counted as crust that stays
still. So:

* With topologies that cover the whole globe, the total is the net rotation of the whole lithosphere.
* With topologies that cover part of the globe, the total is the net rotation of that part on its own. The two
  topologies above cover 1.5 % of the globe, and their total of 0.649 degrees per million years is the net rotation of
  that region. It is not what the region adds to a global net rotation, which is 0.010 degrees per million years: the
  total multiplied by the fraction of the globe that the topologies cover (the area of the total, from
  :meth:`pygplates.NetRotation.get_area`, divided by :math:`4\pi`).

Check the coverage of a model that is meant to be global with ``total_net_rotation.get_area()``, which should be close
to :math:`4\pi` (12.566), the area of the whole sphere in steradians. For the formula, see
:ref:`pygplates_primer_net_rotation_sampled_area`.

.. _pygplates_primer_net_rotation_anchor_plate:

A net rotation is relative to the anchor plate
""""""""""""""""""""""""""""""""""""""""""""""

A net rotation is relative to the anchor plate of the topological snapshot, as a velocity is (see
:ref:`pygplates_primer_velocity_anchor_plate`). So its size depends on the reference frame of the rotation model: a
net rotation of the lithosphere relative to the mantle needs a rotation model whose anchor plate is fixed to the
mantle. Anchoring a plate removes that plate's motion altogether:
::

   anchored_topological_model = pygplates.TopologicalModel(
       [plate_south, plate_north, plate],
       rotation_model,
       anchor_plate_id=801)
   anchored_net_rotation_snapshot = pygplates.NetRotationSnapshot(anchored_topological_model.topological_snapshot(10))

   print(anchored_net_rotation_snapshot.get_total_net_rotation().get_rotation_rate_vector().to_xyz())
   # (0.0, 0.0, 0.0)


.. _pygplates_primer_net_rotation_time_interval:

The time interval
^^^^^^^^^^^^^^^^^

The rotation rates are calculated over a time interval, which is chosen with ``velocity_delta_time`` and
``velocity_delta_time_type``, as for velocities (see :ref:`pygplates_primer_velocity_time_interval`). The default is
the 1 Myr from :math:`t + 1` to :math:`t`. An interval that is zero or negative raises ``ValueError``.

.. warning:: Unlike a velocity, the rotation of a *rigid plate* in a net rotation does *not* have its interval moved
   when one end of the interval has no rotation. At present day an interval that reaches into the future, where most
   rotation files have nothing, silently gives each rigid plate a net rotation that is zero
   (``t_to_t_minus_delta_t``) or half of what it should be (``t_plus_minus_half_delta_t``). A deforming network is
   not affected, since the rotations of its vertices are calculated as they are for velocities, with the interval
   moved:

::

   present_day_snapshot = topological_model.topological_snapshot(0)
   for velocity_delta_time_type in (
           pygplates.VelocityDeltaTimeType.t_plus_delta_t_to_t,
           pygplates.VelocityDeltaTimeType.t_to_t_minus_delta_t,
           pygplates.VelocityDeltaTimeType.t_plus_minus_half_delta_t):
       present_day_net_rotation_snapshot = pygplates.NetRotationSnapshot(
           present_day_snapshot, 1.0, velocity_delta_time_type)
       print([
           (resolved_topology.get_feature().get_name(),
            math.degrees(net_rotation.get_rotation_rate_vector().get_magnitude()))
           for resolved_topology, net_rotation in present_day_net_rotation_snapshot.get_net_rotation().items()])

   # [('Plate', 0.7986), ('Zone', 0.3840)]
   # [('Plate', 0.0), ('Zone', 0.3840)]
   # [('Plate', 0.3993), ('Zone', 0.3840)]

So keep the default (``t_plus_delta_t_to_t``) for a series of times that ends at present day.

The old end of a plate's rotations is worse. A plate has no rotation at a time older than its oldest pole, and it is
then treated as not rotated at all. So an interval that reaches past that time counts the *whole* rotation of the
plate, from present day to its oldest pole, as the motion of one interval. A plate with poles from 0 to 100 Ma, turning
steadily, gave a net rotation at 100 Ma that was a hundred times too large with the default interval type (and with
``t_plus_minus_half_delta_t``), and the right value with ``t_to_t_minus_delta_t``. A velocity does not have this
problem, since its interval is moved. So for the rigid plates of a net rotation, make sure that both ends of every
interval are within the rotations of every plate: stop a series of times one interval short of the oldest poles, and
look for a sudden jump in the oldest values of a series.


.. _pygplates_primer_net_rotation_point_distribution:

The sample points
^^^^^^^^^^^^^^^^^

By default the sample points are a uniform latitude-longitude grid with 180 points along each meridian (a spacing of
one degree, so :math:`180 \times 360` points). The ``point_distribution`` argument of
:meth:`pygplates.NetRotationSnapshot() <pygplates.NetRotationSnapshot.__init__>` and of
:meth:`pygplates.NetRotationModel() <pygplates.NetRotationModel.__init__>` changes that, in one of two ways:

* An integer :math:`N` selects a grid of :math:`N \times 2N` points. A coarse grid is faster but less accurate, and it
  can miss a small topology altogether, in which case that topology contributes nothing.
* A sequence of (point, sample area) tuples selects any distribution of points. The sample area is the area of the
  surface that the point stands for, in steradians. For a distribution that is uniform over the sphere, that is
  :math:`4\pi` divided by the number of points. For a latitude-longitude grid it shrinks towards the poles, where the
  meridians converge.

This samples only the region of the two topologies above, four times more densely in each direction than the default:
::

   spacing_in_degrees = 0.25
   point_distribution = []
   for latitude_index in range(int(55 / spacing_in_degrees)):
       latitude = -60 + (latitude_index + 0.5) * spacing_in_degrees
       sample_area = math.cos(math.radians(latitude)) * math.radians(spacing_in_degrees) ** 2
       for longitude_index in range(int(60 / spacing_in_degrees)):
           longitude = 100 + (longitude_index + 0.5) * spacing_in_degrees
           point_distribution.append(((latitude, longitude), sample_area))

   regional_net_rotation_snapshot = pygplates.NetRotationSnapshot(
       topological_model.topological_snapshot(10),
       point_distribution=point_distribution)
   print(describe(regional_net_rotation_snapshot.get_total_net_rotation()))    # (12.36, 48.18, 0.6514, 0.19522)

The default grid gave (12.39, 48.20, 0.6489, 0.19436). The small difference comes from the denser sample points.

.. note:: The areas that the points of a custom distribution stand for should not overlap each other. A point
   outside every resolved topology is ignored, and so is its area. An empty sequence raises an error.


.. _pygplates_primer_net_rotation_by_hand:

Calculating net rotation by hand
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

To decide for yourself which rotation each sample point gets, create the contribution of each sample point with
:meth:`pygplates.NetRotation.create_sample_from_finite_rotation` (or
:meth:`~pygplates.NetRotation.create_sample_from_rotation_rate`) and add them up. This reproduces the net rotation of
'Plate' above, from the sample points of the default grid that are inside the plate and not inside the zone:
::

   # The rotation of plate 801 from 11 Ma to 10 Ma, which is the default time interval at 10 Ma.
   stage_rotation = rotation_model.get_rotation(10, 801, 11)

   resolved_topologies = dict(
       (resolved_topology.get_feature().get_name(), resolved_topology.get_resolved_boundary())
       for resolved_topology in net_rotation_snapshot.get_topological_snapshot().get_resolved_topologies())

   plate_net_rotation = pygplates.NetRotation()    # zero net rotation
   spacing_in_degrees = 1.0
   for latitude_index in range(180):
       latitude = -90 + (latitude_index + 0.5) * spacing_in_degrees
       sample_area = math.cos(math.radians(latitude)) * math.radians(spacing_in_degrees) ** 2
       for longitude_index in range(360):
           longitude = -180 + (longitude_index + 0.5) * spacing_in_degrees
           if (resolved_topologies['Plate'].is_point_in_polygon((latitude, longitude)) and
               not resolved_topologies['Zone'].is_point_in_polygon((latitude, longitude))):
               plate_net_rotation += pygplates.NetRotation.create_sample_from_finite_rotation(
                   (latitude, longitude), sample_area, stage_rotation)

   print(describe(plate_net_rotation))    # (11.18, 47.85, 0.8038, 0.12199)

A sample whose rotation is the identity still adds its area, so a plate that does not move lowers the total.


.. _pygplates_primer_net_rotation_mathematics:

The mathematics of net rotation
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A point at position :math:`\boldsymbol r` on a plate with rotation rate vector :math:`\boldsymbol \omega` has the
velocity :math:`\boldsymbol \omega \times \boldsymbol r` (see :ref:`pygplates_primer_what_is_a_velocity`). The `net
rotation <https://doi.org/10.1016/j.epsl.2009.12.055>`_ is the integral of
:math:`\boldsymbol r \times (\boldsymbol \omega \times \boldsymbol r)` over the surface:

.. math::

   \boldsymbol \omega_{net} = \frac{3}{8\pi} \sum_i \int \boldsymbol r \times (\boldsymbol \omega_i(\boldsymbol r) \times \boldsymbol r) \, dS_i

...where :math:`\sum_i` is the summation over all resolved topologies, :math:`\int ... dS_i` is integration over the
surface area of resolved topology :math:`i`, and :math:`\boldsymbol \omega_i(\boldsymbol r)` is the rotation rate
vector of resolved topology :math:`i` at location :math:`\boldsymbol r`. For a rigid plate this is a constant,
:math:`\boldsymbol \omega_i(\boldsymbol r) = \boldsymbol \omega_i`, but for a deforming network it varies across the
network (hence the dependency on :math:`\boldsymbol r`).

It helps to think of a *single* integral over the entire globe, rather than a separate integral for each topology, and
then to approximate that as a summation over the sample points:

.. math::

   \boldsymbol \omega_{net} &= \frac{3}{8\pi} \int \boldsymbol r \times (\boldsymbol \omega(\boldsymbol r) \times \boldsymbol r) \, dS\\
                            &\approx \frac{3}{8\pi} \sum_p (\boldsymbol r_p \times (\boldsymbol \omega(\boldsymbol r_p) \times \boldsymbol r_p)) \, dS_p

...where the summation is over all locations :math:`\boldsymbol r_p` in the point distribution, :math:`dS_p` is the
sample area at location :math:`\boldsymbol r_p` (where :math:`\sum_p dS_p \approx 4\pi`), and
:math:`\boldsymbol \omega(\boldsymbol r_p)` is the rotation rate vector of whichever resolved topology contains
:math:`\boldsymbol r_p` (with preference given to deforming networks where they overlap rigid plates).

.. _pygplates_primer_net_rotation_normalisation:

The normalisation factor
""""""""""""""""""""""""

The vector triple product expands to :math:`\boldsymbol r \times (\boldsymbol \omega \times \boldsymbol r) =
\boldsymbol \omega - (\boldsymbol \omega \cdot \boldsymbol r) \boldsymbol r`, since :math:`\boldsymbol r` is a unit
vector. That is :math:`\boldsymbol \omega` without its part along :math:`\boldsymbol r`: the part of the rotation that
moves the point. The part along :math:`\boldsymbol r` only turns the surface about the point itself, and gives the
point no velocity. So the integral over a plate always falls short of :math:`\boldsymbol \omega` times the area of
the plate.

The factor :math:`\frac{3}{8\pi}` is what makes a single plate that covers the entire globe, rotating with
:math:`\boldsymbol \omega`, have a net rotation of :math:`\boldsymbol \omega`. With
:math:`\boldsymbol \omega = (0, 0, \omega_z)`, the integral of
:math:`\boldsymbol \omega - (\boldsymbol \omega \cdot \boldsymbol r) \boldsymbol r` over the sphere has only a
:math:`z` component (the others cancel around each parallel of latitude :math:`\lambda`), which is:

.. math::

   \int_0^{2\pi} \int_{-\pi/2}^{\pi/2} \omega_z (1 - \sin^2 \lambda) \cos \lambda \, d\lambda \, d\phi
   = 2\pi \omega_z \int_{-\pi/2}^{\pi/2} \cos^3 \lambda \, d\lambda
   = \frac{8\pi}{3} \omega_z

That is two thirds of :math:`4\pi \omega_z`, the rotation rate times the area of the sphere: over the entire globe, a
third of the rotation is left out. The factor makes up for it, since :math:`\frac{3}{8\pi}` is
:math:`1 / (\frac{2}{3} \times 4\pi)`.

.. _pygplates_primer_net_rotation_single_topology:

The net rotation of a single topology
"""""""""""""""""""""""""""""""""""""

The net rotation of a single resolved topology :math:`i` (a rigid plate or a deforming network) is normalised in the
same way, but by its own area:

.. math::

   \boldsymbol \omega_{i \, net} = \frac{\int \boldsymbol r \times (\boldsymbol \omega_i(\boldsymbol r) \times \boldsymbol r) \, dS_i}{\frac{2}{3} \int \, dS_i}

...where :math:`\int dS_i` is the surface area of resolved topology :math:`i`. Over the entire globe
:math:`\frac{2}{3} \int dS` is :math:`\frac{8\pi}{3}`, which is the total above.

On a rigid plate that is small enough for :math:`\boldsymbol r` to be nearly the same everywhere on it,
:math:`\boldsymbol r \approx \boldsymbol r_0`, the integral is close to
:math:`[\boldsymbol \omega_i - (\boldsymbol \omega_i \cdot \boldsymbol r_0) \boldsymbol r_0] \int dS_i`, and so:

.. math::

   \boldsymbol \omega_{i \, net} \approx
   \frac{3}{2} \left[ \boldsymbol \omega_i - (\boldsymbol \omega_i \cdot \boldsymbol r_0) \boldsymbol r_0 \right]

That is one and a half times the part of :math:`\boldsymbol \omega_i` that is perpendicular to
:math:`\boldsymbol r_0`. Its magnitude is :math:`\frac{3}{2} \lvert \boldsymbol \omega_i \rvert \sin \theta`, where
:math:`\theta` is the angle between the plate and its rotation pole, and its direction is perpendicular to
:math:`\boldsymbol r_0`, in the plane of :math:`\boldsymbol r_0` and :math:`\boldsymbol \omega_i`. These are the two
rules of :ref:`pygplates_primer_net_rotation_of_one_plate`.

.. note:: The net rotations of *individual* topologies can differ from those exported by GPlates 2.4 and older.
   GPlates 2.4 and older calculated a topology's normalisation factor as
   :math:`\frac{1}{\int \cos(latitude)^2 \, dS_i}`, whereas pyGPlates (and GPlates after 2.4) calculate it as
   :math:`\frac{1}{\frac{2}{3} \int \, dS_i}`, to avoid any variation with latitude. Both give the same total
   normalisation of :math:`\frac{3}{8\pi}` when integrated over the *entire* globe, and hence the same total net
   rotation over topologies that cover the globe. But they give different results for an individual topology, since it
   does not cover the entire globe.

.. _pygplates_primer_net_rotation_sampled_area:

The total over the sampled area
"""""""""""""""""""""""""""""""

The two integrals of a net rotation (of :math:`\boldsymbol r \times (\boldsymbol \omega \times \boldsymbol r)` and of
the area) are sums over sample points in practice, so a :class:`pygplates.NetRotation` holds the two sums,
:math:`\sum_p (\boldsymbol r_p \times (\boldsymbol \omega_p \times \boldsymbol r_p)) \, dS_p` and :math:`\sum_p dS_p`.
That is why net rotations can be added, and why the total is normalised by the area that was actually sampled. For the
total, the sums are over every sample point that is inside a resolved topology. If those sample points cover an area
:math:`A` (the second sum) then the total is the first sum divided by :math:`\frac{2}{3} A`. With :math:`A = 4\pi`
that is the definition at the top of :ref:`pygplates_primer_net_rotation_mathematics`. With a smaller :math:`A` it is
:math:`4\pi / A` times the definition: the net rotation of the area on its own, and not what the area adds to a global
net rotation (see :ref:`pygplates_primer_net_rotation_of_area`).

Reference:

* Torsvik, T. H., Steinberger, B., Gurnis, M., & Gaina, C. (2010). `Plate tectonics and net lithosphere rotation over
  the past 150 My <https://doi.org/10.1016/j.epsl.2009.12.055>`_, **Earth and Planetary Science Letters,** 291,
  106-112.
