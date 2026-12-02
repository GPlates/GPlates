.. _pygplates_primer_strain:

Strain and strain rate
----------------------

This section covers how much, and how fast, the crust inside a deforming network is stretching, shortening and
shearing: which method returns the strain rate or strain you want, how to read the result, and the continuum
mechanics behind it.

.. contents::
   :local:
   :depth: 2

.. note:: The following sample codes use strain rates and strains:

   * :ref:`pygplates_find_plates_and_strain_rates_at_static_points`
   * :ref:`pygplates_reconstruct_strain_and_strain_rate`
   * :ref:`pygplates_sample_intra-plate_strain_rates_at_subduction_zones`
   * :ref:`pygplates_find_distance_and_strain_rate_along_subduction_zones`
   * :ref:`pygplates_clamp_and_smooth_strain_rates_and_set_rift_parameters`
   * :ref:`pygplates_query_network_triangulation_and_rigid_blocks`
   * :ref:`pygplates_reconstruct_crustal_thickness_and_tectonic_subsidence`


.. _pygplates_primer_strain_rate_versus_strain:

Strain rate versus strain
^^^^^^^^^^^^^^^^^^^^^^^^^

A rigid plate moves without changing shape, so every point on it has a velocity (see
:ref:`pygplates_primer_velocities`) but nothing on it is deformed. A deforming network (see
:ref:`pygplates_primer_topological_network`) is different: its velocity varies from place to place, so a parcel of
crust inside it is stretched, shortened or sheared as it moves. Two quantities describe that:

* A :class:`pygplates.StrainRate` is how fast a parcel of crust is deforming *at one time*. It comes from how the
  velocity varies across a network that was resolved at that time, so it belongs to a position and a reconstruction
  time, as a velocity does. It is in units of :math:`second^{-1}`.
* A :class:`pygplates.Strain` is the deformation that a parcel of crust has *accumulated* since some initial time. It
  comes from adding up the strain rates that the parcel met along its path, so it belongs to a point that was
  :ref:`reconstructed through the topologies <pygplates_primer_topologically_reconstruct_geometries>`. It has no
  units.

Both are zero inside a rigid plate: the strain rate is :attr:`pygplates.StrainRate.zero`, and a parcel that has only
ever been inside rigid plates has the strain :attr:`pygplates.Strain.identity`.

.. note:: Neither of them describes a change in the thickness of the crust. A strain is a stretch along the surface.
   Crustal thinning is derived from it (ask
   :meth:`pygplates.ReconstructedGeometryTimeSpan.get_crustal_stretching_factors`), as is tectonic subsidence. See
   :ref:`pygplates_primer_reconstructed_geometry_time_span_crustal_thickness_factors` and
   :ref:`pygplates_primer_reconstructed_geometry_time_span_tectonic_subsidence`.


.. _pygplates_primer_strain_rate_methods:

Getting a strain rate
^^^^^^^^^^^^^^^^^^^^^

Which method to use depends on where the positions come from:

* **Arbitrary points, at one time.** :meth:`pygplates.TopologicalSnapshot.get_point_strain_rates` finds the resolved
  topology that contains each point. To ask a single resolved topology instead, use
  :meth:`pygplates.ResolvedTopologicalNetwork.get_point_strain_rate` (or
  :meth:`pygplates.ResolvedTopologicalBoundary.get_point_strain_rate`, which exists for symmetry and can only return
  zero or ``None``).
* **Points that are reconstructed through the topologies.**
  :meth:`pygplates.ReconstructedGeometryTimeSpan.get_strain_rates` returns the strain rate at each point, at the
  position it has reached at the requested time. See
  :ref:`pygplates_primer_reconstructed_geometry_time_span_strain_rates`.
* **The triangulation of a network.** Each :class:`pygplates.NetworkTriangulation.Triangle` and
  :class:`pygplates.NetworkTriangulation.Vertex` has a :attr:`~pygplates.NetworkTriangulation.Triangle.strain_rate`.
  These are what the first two interpolate. See :ref:`pygplates_primer_strain_rates_in_triangulation`.
* **Points along plate boundaries.** :attr:`pygplates.PlateBoundaryStatistic.left_plate_strain_rate` and
  :attr:`~pygplates.PlateBoundaryStatistic.right_plate_strain_rate` are the strain rates on each side of a boundary
  point. See :ref:`pygplates_primer_plate_boundary_statistics`.

The topologies in the :ref:`example files <pygplates_primer_example_files>` do not move, so nothing in them deforms.
This example builds the two small topologies of the
:ref:`Velocities page <pygplates_primer_point_velocities_topologies>`: a rigid plate that moves as plate 801, and a
deforming zone along its northern side, between a line that moves with plate 801 and a line that does not move. This
is how they are arranged at 10 Ma (not to scale), the time that most of the examples resolve them at:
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

Plate 801 moves North, towards the line that does not move, so the zone is being shortened from South to North. Where
the zone lies over the plate, between 'Zone south' and 'Plate north', a point is inside both topologies. This builds
them:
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
   topological_features = [plate_south, plate_north, zone_south, zone_north, plate, zone]

   topological_model = pygplates.TopologicalModel(topological_features, rotation_model)
   topological_snapshot = topological_model.topological_snapshot(10)

At 10 Ma the first point below is inside the plate only, the second is inside both the plate and the zone, the third
is inside the zone only, and the fourth is outside both:
::

   points = [(-45, 130), (-33, 130), (-25, 130), (-5, 130)]
   strain_rates = topological_snapshot.get_point_strain_rates(points)
   for point, strain_rate in zip(points, strain_rates):
       if strain_rate is None:
           print(point, None)
       else:
           print(point, strain_rate.get_dilatation_rate())

   # (-45, 130) 0.0
   # (-33, 130) -1.161e-15     Inside both the plate and the zone: the network wins.
   # (-25, 130) -1.145e-15
   # (-5, 130) None

* A point inside a rigid plate gets :attr:`pygplates.StrainRate.zero`. A point inside one of a network's interior
  rigid blocks (see :ref:`pygplates_primer_rigid_blocks`) does too.
* A point that is not inside any resolved topology gets ``None``. So ``None`` means *unknown* and zero means *rigid*.
  Test with ``is None`` and not by truth (every strain rate is true, the zero one included). This is true of a
  snapshot. In a :class:`pygplates.ReconstructedGeometryTimeSpan` a point outside every topology gets a zero strain
  rate, and ``None`` means that the point is no longer active (see
  :ref:`pygplates_primer_reconstructed_geometry_time_span_strain_rates`).
* A network takes priority over a rigid plate, as it does for velocities.
* As for velocities, pass ``return_point_locations=True`` to also get the :class:`pygplates.TopologyPointLocation` of
  each point, and ``resolve_topology_types`` to restrict the search.

Unlike a velocity, a strain rate has no time interval or Earth radius to choose. The velocities behind it are
always calculated over the 1 Myr from :math:`t + 1` to :math:`t`
(:class:`pygplates.VelocityDeltaTimeType.t_plus_delta_t_to_t <pygplates.VelocityDeltaTimeType>` in
:ref:`pygplates_primer_velocity_time_interval`). They are calculated with the equatorial radius of the Earth, and the
distances that their gradients are taken over use the mean radius, which makes every strain rate about 0.1 % larger
than it would be with one radius throughout. They are converted to metres per second with a year of 365.25 days.


.. _pygplates_primer_reading_a_strain_rate:

Reading a strain rate
^^^^^^^^^^^^^^^^^^^^^

A strain rate holds four numbers: the gradient of the velocity in each direction along the surface (see
:ref:`pygplates_primer_strain_rate_mathematics`). Three methods reduce them to a single number that does not depend on
the direction of the coordinate axes, and these are what is usually mapped:
::

   strain_rate = strain_rates[2]

   print(strain_rate.get_dilatation_rate())        # -1.145e-15
   print(strain_rate.get_total_strain_rate())      # 1.241e-15
   print(strain_rate.get_strain_rate_style())      # -0.925

   seconds_per_myr = 1e6 * 365.25 * 24 * 60 * 60
   print(strain_rate.get_dilatation_rate() * seconds_per_myr)     # -0.036

* The dilatation rate, :meth:`pygplates.StrainRate.get_dilatation_rate`, is the rate of change of area, per unit
  area. It is positive where the crust is extending and negative where it is shortening. The parcel above is losing
  3.6 % of its area per million years.
* The total strain rate, :meth:`~pygplates.StrainRate.get_total_strain_rate`, is the magnitude of the deformation,
  with shear included. It is never negative. It is the quantity that is
  :ref:`clamped <pygplates_primer_strain_rate_clamping>`.
* The strain rate style, :meth:`~pygplates.StrainRate.get_strain_rate_style`, says what kind of deformation it is:
  -1 is shortening (pure reverse faulting), 0 is pure strike-slip, and 1 is extension (pure normal faulting). It is
  ``NaN`` for a zero strain rate (zero divided by zero), so filter the rigid points out first. And it goes beyond -1 or
  1 when both principal values have the same sign (as far as -2 or 2, when they are equal).

The tensors themselves are returned as tuples in the order :math:`(\theta\theta, \theta\phi, \phi\theta, \phi\phi)`,
where :math:`\theta` is **co**-latitude. So the first axis points *South* and the second points East:
::

   velocity_gradient = strain_rate.get_velocity_spatial_gradient()
   rate_of_deformation = strain_rate.get_rate_of_deformation()

   print(velocity_gradient)      # (-1.229e-15, -1.644e-16, 3.761e-16, 8.413e-17)
   print(rate_of_deformation)    # (-1.229e-15, 1.058e-16, 1.058e-16, 8.413e-17)

The first element of the rate of deformation is the rate of stretching from North to South, and it is negative: the
zone is shortening in that direction. The last element is the rate of stretching from West to East, which is small.
The two equal elements between them are the shear rate. The dilatation rate is the sum of the first and last.

.. note:: A strain rate, or a strain, can be compared with ``==`` and ``!=``, but it cannot be used as a key in a
   ``dict``.


.. _pygplates_primer_strain_rates_in_triangulation:

Strain rates in triangulation
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A strain rate inside a network comes from the :ref:`triangulation <pygplates_primer_network_triangulation>` of the
network, in three steps:

#. Each :class:`triangle <pygplates.NetworkTriangulation.Triangle>` is assigned a strain rate that is *constant*
   across the triangle. It is calculated from the velocities at the three vertices of the triangle. It is zero if the
   triangle is not deforming (:attr:`~pygplates.NetworkTriangulation.Triangle.is_in_deforming_region`). The strain
   rate of each triangle can optionally be :ref:`clamped to a maximum <pygplates_primer_strain_rate_clamping>`.
#. Each :class:`vertex <pygplates.NetworkTriangulation.Vertex>` is assigned a strain rate that is the area-weighted
   average of the (clamped) strain rates of the deforming triangles that meet at the vertex.
#. The strain rate at an arbitrary position is either that of the triangle containing the position, or is
   interpolated from the strain rates of nearby vertices. That depends on
   :ref:`how strain rates are smoothed <pygplates_primer_strain_rate_smoothing>`.

The triangles and vertices can be visited directly. With smoothing turned off, a position gets exactly the strain rate
of its triangle:
::

   unsmoothed_topological_model = pygplates.TopologicalModel(
       topological_features,
       rotation_model,
       default_resolve_topology_parameters=pygplates.ResolveTopologyParameters(
           strain_rate_smoothing=pygplates.StrainRateSmoothing.none))
   resolved_network = unsmoothed_topological_model.topological_snapshot(10).get_resolved_topologies(
       pygplates.ResolveTopologyType.network)[0]

   for triangle in resolved_network.get_network_triangulation().get_triangles():
       if triangle.is_in_deforming_region:
           triangle_centroid = pygplates.MultiPointOnSphere(
               [triangle.get_vertex(index).position for index in range(3)]).get_centroid()
           print(
               triangle.strain_rate.get_dilatation_rate(),
               resolved_network.get_point_strain_rate(triangle_centroid) == triangle.strain_rate)

   # -2.755e-15 True
   # -7.623e-16 True
   # -1.781e-15 True
   # -6.659e-16 True

.. note:: Both :ref:`clamping <pygplates_primer_strain_rate_clamping>` and
   :ref:`smoothing <pygplates_primer_strain_rate_smoothing>` affect strain *rate* queries. They also affect *strain*
   queries (such as :meth:`pygplates.ReconstructedGeometryTimeSpan.get_strains`), since strain is
   :ref:`accumulated from strain rate <pygplates_primer_strain_accumulation>`. And they affect the quantities derived
   from strain rate, such as crustal thinning and tectonic subsidence.

.. _pygplates_primer_strain_rate_clamping:

Strain rate clamping
""""""""""""""""""""

Strain rates can optionally be clamped to a maximum strain rate, to avoid excessive or spurious extension or
compression in some triangles of a deforming triangulation. This can happen in some topological networks, depending on
how they were built.

It is the total strain rate, :meth:`pygplates.StrainRate.get_total_strain_rate`, that is clamped, since it includes
both the normal and shear components of deformation. When a strain rate is clamped, all the components of its tensor
(its spatial gradients of velocity, :meth:`~pygplates.StrainRate.get_velocity_spatial_gradient`) are scaled equally,
so that its total strain rate equals the maximum total strain rate.

Strain rate clamping is determined by :attr:`pygplates.ResolveTopologyParameters.enable_strain_rate_clamping` when
topological networks are resolved at a reconstruction time (using :class:`pygplates.TopologicalModel`,
:class:`pygplates.TopologicalSnapshot` or :func:`pygplates.resolve_topologies`). And the maximum strain rate is
:attr:`~pygplates.ResolveTopologyParameters.max_clamped_strain_rate`. For example, to enable strain rate clamping
(which is disabled by default) for a topological model, but keep the default maximum strain rate
(:math:`5 \times 10^{-15}` per second):
::

   topological_model = pygplates.TopologicalModel(
      'topologies.gpml',
      'rotations.rot',
      default_resolve_topology_parameters = pygplates.ResolveTopologyParameters(
         enable_strain_rate_clamping = True))

.. _pygplates_primer_strain_rate_smoothing:

Strain rate smoothing
"""""""""""""""""""""

Strain rates can optionally be smoothed, to help reduce the faceted (piecewise constant) strain rate across a deforming
triangulation (due to each triangle having a *constant* strain rate across its face).

The strain rate at an arbitrary location within a deforming triangulation is affected by the smoothing value (see
:class:`pygplates.StrainRateSmoothing`):

* :class:`none <pygplates.StrainRateSmoothing>` - No smoothing. The strain rate is equal to the (constant) strain rate
  of the :class:`triangle <pygplates.NetworkTriangulation.Triangle>` containing the query location.
* :class:`barycentric <pygplates.StrainRateSmoothing>` - Use linear interpolation of the strain rates of the 3
  :class:`vertices <pygplates.NetworkTriangulation.Vertex>` of the
  triangle containing the query location.
* :class:`natural_neighbour <pygplates.StrainRateSmoothing>` - Use natural neighbour interpolation of the strain rates
  of triangulation vertices near the query location.

Strain rate smoothing is determined by :attr:`pygplates.ResolveTopologyParameters.strain_rate_smoothing` when
topological networks are resolved at a reconstruction time (using :class:`pygplates.TopologicalModel`,
:class:`pygplates.TopologicalSnapshot` or :func:`pygplates.resolve_topologies`). For example, to disable strain rate
smoothing (which is natural neighbour smoothing by default) for a topological model:
::

   topological_model = pygplates.TopologicalModel(
      'topologies.gpml',
      'rotations.rot',
      default_resolve_topology_parameters = pygplates.ResolveTopologyParameters(
         strain_rate_smoothing = pygplates.StrainRateSmoothing.none))

Smoothing can change a value a lot where the triangles are large. The zone above has only four, and the dilatation
rate at (-25, 130) is :math:`-6.7 \times 10^{-16}` with no smoothing, :math:`-9.2 \times 10^{-16}` with barycentric
smoothing, and :math:`-11.5 \times 10^{-16}` with natural neighbour smoothing. That is because a vertex averages all
the triangles that meet at it, including ones with a much higher strain rate than the triangle containing the
position.


.. _pygplates_primer_strain_methods:

Getting a strain
^^^^^^^^^^^^^^^^

A strain belongs to a parcel of crust that has been followed through time, so it comes from reconstructing points
through the topologies with :meth:`pygplates.TopologicalModel.reconstruct_geometry` (see
:ref:`pygplates_primer_topologically_reconstruct_geometries`), and then asking the resulting
:class:`pygplates.ReconstructedGeometryTimeSpan` with
:meth:`~pygplates.ReconstructedGeometryTimeSpan.get_strains`. Here the first point starts inside the
zone at 20 Ma, and the second starts inside the rigid plate:
::

   topological_model = pygplates.TopologicalModel(topological_features, rotation_model)

   reconstructed_time_span = topological_model.reconstruct_geometry(
       pygplates.MultiPointOnSphere([(-27, 130), (-45, 130)]),
       initial_time=20,
       oldest_time=20,
       youngest_time=0,
       time_increment=1)

   for time in (20, 10, 0):
       strains = reconstructed_time_span.get_strains(time)
       print(time, [strain.get_dilatation() for strain in strains])

   # 20 [0.0, 0.0]
   # 10 [-0.251, 0.0]
   # 0 [-0.504, 0.0]

Each point starts with the identity strain at the oldest time of the time span, and accumulates strain going *forward*
in time. By present day the parcel of crust that started in the zone has lost half of its area, and the one on the
rigid plate is unchanged. How the time span interpolates between its time slots, and what it returns outside its time
range, is covered in :ref:`pygplates_primer_reconstructed_geometry_time_span_queries`.

.. note:: The result depends on the time increment of the time span, since it sets the time step that strain is
   accumulated over. With ``time_increment=5`` the first dilatation above is -0.516 at present day, not -0.504.
   A time increment that is too large for the strain rates gives a strain that means nothing (see
   :ref:`pygplates_primer_strain_integration`).


.. _pygplates_primer_reading_a_strain:

Reading a strain
^^^^^^^^^^^^^^^^

Dilatation, :meth:`pygplates.Strain.get_dilatation`, is the change in area, as a fraction of the initial area: -0.504
above is a loss of 50.4 %. For the directions of the deformation, ask for the *principal strains*
(:meth:`pygplates.Strain.get_principal_strain`):
::

   strain = reconstructed_time_span.get_strains(0)[0]

   max_strain, min_strain, major_azimuth = strain.get_principal_strain(
       principal_angle_type=pygplates.PrincipalAngleType.major_azimuth)

   print(max_strain, min_strain, math.degrees(major_azimuth))    # 0.058 -0.531 91.8

   max_stretch = 1 + max_strain
   min_stretch = 1 + min_strain

The principal axes are the two perpendicular directions, at the parcel's current position, along which there is no
shear. The strain along one of them is the largest of any direction, and along the other it is the smallest. A strain
is a change in length per unit of initial length, so it is a *stretch* factor minus one: positive is extension, and
negative is shortening. Here the crust has been extended by 5.8 % along an azimuth of 91.8 degrees (roughly East-West),
and shortened by 53.1 % at right angles to that (roughly North-South), which is the direction that plate 801 moves in.

The angle is that of the *major* principal axis (the one with the larger strain). A
:class:`pygplates.PrincipalAngleType` selects how it is measured: clockwise from North
(:class:`major_azimuth <pygplates.PrincipalAngleType>`, as above), or anti-clockwise from South
(:class:`major_south <pygplates.PrincipalAngleType>`, the default) or from East
(:class:`major_east <pygplates.PrincipalAngleType>`). In every case the minor principal axis is 90 degrees
anti-clockwise from the major one, when observed from above the globe.

The deformation gradient itself is returned by :meth:`~pygplates.Strain.get_deformation_gradient`, in the same order,
and with the same South and East axes, as the tensors of a strain rate.


.. _pygplates_primer_strain_accumulation:

Accumulating strain yourself
""""""""""""""""""""""""""""

:meth:`pygplates.Strain.accumulate` is the single step that a time span takes: from the previous strain, and the
strain rates at the previous and current times, to the current strain. Use it to accumulate strain rates that were
obtained some other way. The time increment is in *seconds*, to match the strain rates, and is positive going forward
in time (a time span uses a year of 365.25 days):
::

   seconds_per_myr = 1e6 * 365.25 * 24 * 60 * 60

   # Shortening from North to South, and a little extension from West to East, for 10 Myr.
   constant_strain_rate = pygplates.StrainRate(-1.2e-15, 0, 0, 1e-16)

   strain = pygplates.Strain.identity
   previous_strain_rate = constant_strain_rate
   for time in range(9, -1, -1):
       current_strain_rate = constant_strain_rate
       strain = pygplates.Strain.accumulate(strain, previous_strain_rate, current_strain_rate, seconds_per_myr)
       previous_strain_rate = current_strain_rate

   print(strain.get_deformation_gradient())    # (0.68473, 0.0, 0.0, 1.03206)
   print(strain.get_dilatation())              # -0.2933

For a constant strain rate with no shear the exact answer is known, which shows the size of the error. It is the exact
solution of the equation that is being integrated, :math:`\dot{\boldsymbol F} = \boldsymbol L \cdot \boldsymbol F`
(see :ref:`pygplates_primer_strain_integration`). For a constant :math:`\boldsymbol L` the solution is
:math:`\boldsymbol F = e^{\boldsymbol L t}`, and with no shear that makes the stretch from North to South
:math:`e^{L_{\theta\theta} t}`. 10 Myr is :math:`3.156 \times 10^{14}` seconds, so that stretch should be
:math:`e^{-1.2 \times 10^{-15} \times 3.156 \times 10^{14}} = e^{-0.3787} = 0.68476`. The ten steps of 1 Myr above
gave 0.68473, and a single step of 10 Myr gives 0.68160. The error grows with the strain rate multiplied by the time
increment (0.38 for the single step), which must stay well below one (see
:ref:`pygplates_primer_strain_integration`).


.. _pygplates_primer_strain_rate_mathematics:

The mathematics of strain rate
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A strain rate is stored as the spatial gradients of velocity :math:`\boldsymbol L` (in units of :math:`second^{-1}`),
in `spherical polar coordinates <https://solidmechanics.org/Text/AppendixD/AppendixD.php>`_ with the radial dimension
ignored:

.. math::

   \boldsymbol L &= \boldsymbol v \boldsymbol \nabla\\
   \begin{bmatrix} L_{\theta\theta} & L_{\theta\phi} \\ L_{\phi\theta} & L_{\phi\phi} \end{bmatrix} &=
   \begin{bmatrix}
   \frac{1}{R} \frac{\partial v_\theta}{\partial \theta} &
   \frac{1}{R \, \sin{\theta}} \frac{\partial v_\theta}{\partial \phi} - \cot{\theta} \frac{v_\phi}{R}\\
   \frac{1}{R} \frac{\partial v_\phi}{\partial \theta} &
   \frac{1}{R \, \sin{\theta}} \frac{\partial v_\phi}{\partial \phi} + \cot{\theta} \frac{v_\theta}{R}
   \end{bmatrix}

...where :math:`\boldsymbol v = (v_\theta, v_\phi)` is the velocity (in :math:`m / s`) in the local South-East
coordinate system at a location (:math:`\theta, \phi`), and :math:`R` is the mean radius of the Earth
(:attr:`pygplates.Earth.mean_radius_in_kms`, in :math:`m`). :math:`\theta` is **co**-latitude, and so increases from
North to South, and :math:`\phi` is longitude, increasing from West to East.

For each :ref:`triangle <pygplates_primer_strain_rates_in_triangulation>` of a network, the partial derivatives come
from the velocities at the three vertices of the triangle (a velocity that varies linearly across the triangle has
constant derivatives), and :math:`\cot{\theta}`, :math:`v_\theta` and :math:`v_\phi` are taken at the centroid of the
triangle.

Rate of deformation
"""""""""""""""""""

:math:`\boldsymbol L` can be decomposed into the rate-of-deformation tensor :math:`\boldsymbol D` (returned by
:meth:`pygplates.StrainRate.get_rate_of_deformation`) and the vorticity (or spin) tensor :math:`\boldsymbol W`:

.. math::

   \boldsymbol L &= \boldsymbol D + \boldsymbol W\\
   \boldsymbol D &= \frac{\boldsymbol L + \boldsymbol{L}^T}{2}\\
   \boldsymbol W &= \frac{\boldsymbol L - \boldsymbol{L}^T}{2}

...where :math:`D_{\theta\phi} = D_{\phi\theta}`, since :math:`\boldsymbol D` is symmetric. :math:`\boldsymbol W` is
the rate at which the parcel of crust rotates without changing shape. None of the three measures in
:ref:`the next section <pygplates_primer_strain_rate_measures>` depend on it. Accumulated strain does, since it is
:math:`\boldsymbol L`, and not :math:`\boldsymbol D`, that is :ref:`integrated <pygplates_primer_strain_integration>`.

If :math:`\Lambda` is the stretch factor along the current direction :math:`\hat{\boldsymbol n}` then the *rate of
stretching per unit stretch* is:

.. math::

   \frac{\dot{\Lambda}}{\Lambda} = \hat{\boldsymbol n} \cdot \boldsymbol D \cdot \hat{\boldsymbol n}

...where :math:`\hat{\boldsymbol n}` is a 2D unit vector in the local South-East coordinate system. So in the local
South direction, :math:`\hat{\boldsymbol n} = (1,0)`, it is :math:`D_{\theta\theta}`, and in the local East direction,
:math:`\hat{\boldsymbol n} = (0,1)`, it is :math:`D_{\phi\phi}`. These are the *diagonal* elements of
:math:`\boldsymbol D`.

The *rate of change of the angle* :math:`\alpha` between two directions :math:`\hat{\boldsymbol n}_1` and
:math:`\hat{\boldsymbol n}_2` that are currently *perpendicular* is:

.. math::

   -\dot{\alpha} = \hat{\boldsymbol n}_1 \cdot 2 \boldsymbol D \cdot \hat{\boldsymbol n}_2

The *shear rate* is commonly defined as half of that rate. If the two directions are the local coordinate axes,
:math:`\hat{\boldsymbol n}_1 = (1,0)` and :math:`\hat{\boldsymbol n}_2 = (0,1)`, then the shear rate is
:math:`D_{\theta\phi}`. So the *off-diagonal* elements of :math:`\boldsymbol D` are the shear rate between South and
East.

.. _pygplates_primer_strain_rate_measures:

Dilatation rate, total strain rate and style
""""""""""""""""""""""""""""""""""""""""""""

The elements of :math:`\boldsymbol D` change if the coordinate axes are turned. These three measures do not, since
each is a function of the invariants of :math:`\boldsymbol D` (see Chapter 3.6 in Mase, below).

The dilatation rate, :meth:`pygplates.StrainRate.get_dilatation_rate`, is the trace of :math:`\boldsymbol D`, which is
its *first invariant*. If :math:`A` is the area of a parcel of crust then it is the rate of change of area per unit
area (see Chapter 4.11 in Mase for the material derivative of volume, which becomes area when the radial dimension is
ignored):

.. math::

   \frac{\dot{A}}{A} = trace(\boldsymbol D) = D_{\theta\theta} + D_{\phi\phi}

The off-diagonal elements are left out of it, because shear does not change an area.

The total strain rate, :meth:`~pygplates.StrainRate.get_total_strain_rate`, includes both the normal and the shear
components:

.. math::

   \sqrt{trace(\boldsymbol{D}^2)} = \sqrt{D_{\theta\theta}^2 + D_{\phi\phi}^2 + 2 D_{\theta\phi}^2}

This is the geodetic definition of the second invariant used by Kreemer et al. (2014). It is a function of the
first invariant and the usual *second invariant*,
:math:`\frac{1}{2} \left[trace(\boldsymbol{D})^2 - trace(\boldsymbol{D}^2)\right]`, and hence is also invariant.

The strain rate style, :meth:`~pygplates.StrainRate.get_strain_rate_style`, is also that of Kreemer et al. (2014):

.. math::

   \frac{D_{(1)} + D_{(2)}}{max(\lvert D_{(1)} \rvert, \lvert D_{(2)} \rvert)}

...where :math:`D_{(1)}` and :math:`D_{(2)}` are the principal values (the eigenvalues) of :math:`\boldsymbol D`. A
similar measure is the dilatation rate divided by the total strain rate,
:math:`\frac{trace(\boldsymbol D)}{\sqrt{trace(\boldsymbol{D}^2)}}`. For the strain rate
:ref:`above <pygplates_primer_reading_a_strain_rate>` that is -0.923, where the style is -0.925.


.. _pygplates_primer_strain_mathematics:

The mathematics of strain
^^^^^^^^^^^^^^^^^^^^^^^^^

A strain is stored as the deformation *gradient* :math:`\boldsymbol F`. It is a tensor that transforms a direction
:math:`\hat{\boldsymbol N}` in the *initial* configuration (at a time before deformation began) to a direction
:math:`\hat{\boldsymbol n}` in the *current* configuration (at a time during or after deformation), and stretches it by
a factor of :math:`\Lambda`:

.. math::

   \hat{\boldsymbol n} \Lambda = \boldsymbol F \cdot \hat{\boldsymbol N}

:math:`\hat{\boldsymbol N}` is a 2D unit vector in the local South-East coordinate system at the location
(:math:`\Theta, \Phi`) that a point occupies at the initial time. :math:`\hat{\boldsymbol n}` is a 2D unit vector in
the local South-East coordinate system at the *new* location (:math:`\theta, \phi`) that the same point occupies at
the current time, having moved as its plate rotates and deforms. For example, if an initial South direction ends up
pointing East then :math:`\hat{\boldsymbol N} = (1, 0)` and :math:`\hat{\boldsymbol n} = (0, 1)`.

Stretch and normal strain
"""""""""""""""""""""""""

The *Lagrangian* deformation tensor :math:`\boldsymbol C` is:

.. math::

   \boldsymbol C = \boldsymbol{F}^T \cdot \boldsymbol F

...and gives the stretch factor :math:`\Lambda_{(\hat{\boldsymbol N})}` for a direction :math:`\hat{\boldsymbol N}` in
the *initial* configuration:

.. math::

   \Lambda_{(\hat{\boldsymbol N})} = \sqrt{\hat{\boldsymbol N} \cdot \boldsymbol C \cdot \hat{\boldsymbol N}}

The *Eulerian* deformation tensor :math:`\boldsymbol c` is:

.. math::

   \boldsymbol c = (\boldsymbol{F}^{-1})^T \cdot \boldsymbol{F}^{-1}

...and gives the stretch factor :math:`\Lambda_{(\hat{\boldsymbol n})}` for a direction :math:`\hat{\boldsymbol n}` in
the *current* configuration:

.. math::

   \frac{1}{\Lambda_{(\hat{\boldsymbol n})}} = \sqrt{\hat{\boldsymbol n} \cdot \boldsymbol c \cdot \hat{\boldsymbol n}}

The *normal* strain is the change in length per unit *initial* length in a given direction, which is the stretch factor
minus one. For a direction in the initial configuration, and for one in the current configuration, it is:

.. math::

   e_{(\hat{\boldsymbol N})} &= \Lambda_{(\hat{\boldsymbol N})} - 1
                               = \sqrt{\hat{\boldsymbol N} \cdot \boldsymbol C \cdot \hat{\boldsymbol N}} - 1\\
   e_{(\hat{\boldsymbol n})} &= \Lambda_{(\hat{\boldsymbol n})} - 1
                               = \frac{1}{\sqrt{\hat{\boldsymbol n} \cdot \boldsymbol c \cdot \hat{\boldsymbol n}}} - 1

Finite strain tensors
"""""""""""""""""""""

The *Lagrangian* finite strain tensor :math:`\boldsymbol E` is defined in terms of :math:`\boldsymbol C`, and the
*Eulerian* finite strain tensor :math:`\boldsymbol e` in terms of :math:`\boldsymbol c`:

.. math::

   \boldsymbol E &= \frac{1}{2} (\boldsymbol C - \boldsymbol I)\\
   \boldsymbol e &= \frac{1}{2} (\boldsymbol I - \boldsymbol c)

They are called *strain tensors* because for very small strains the normal strains can be approximated as:

.. math::

   e_{(\hat{\boldsymbol N})} &\simeq \hat{\boldsymbol N} \cdot \boldsymbol E \cdot \hat{\boldsymbol N}\\
   e_{(\hat{\boldsymbol n})} &\simeq \frac{\hat{\boldsymbol n} \cdot \boldsymbol e \cdot \hat{\boldsymbol n}}
                                          {\hat{\boldsymbol n} \cdot \boldsymbol c \cdot \hat{\boldsymbol n}}

The *angle* :math:`\alpha` between two directions in the current configuration that were originally in the directions
:math:`\hat{\boldsymbol N}_1` and :math:`\hat{\boldsymbol N}_2` is given by:

.. math::

   \cos{\alpha} = \frac{\hat{\boldsymbol N}_1 \cdot \boldsymbol C \cdot \hat{\boldsymbol N}_2}
                       {\Lambda_{(\hat{\boldsymbol N}_1)} \Lambda_{(\hat{\boldsymbol N}_2)}}

...and the *angle* :math:`A` between two directions in the initial configuration that are currently in the directions
:math:`\hat{\boldsymbol n}_1` and :math:`\hat{\boldsymbol n}_2` is given by:

.. math::

   \cos{A} = \Lambda_{(\hat{\boldsymbol n}_1)} \Lambda_{(\hat{\boldsymbol n}_2)}
             (\hat{\boldsymbol n}_1 \cdot \boldsymbol c \cdot \hat{\boldsymbol n}_2)

The derivative of :math:`\boldsymbol E` is related to the rate-of-deformation tensor :math:`\boldsymbol D` of the
strain rate:

.. math::

   \dot{\boldsymbol E} = \boldsymbol{F}^T \cdot \boldsymbol D \cdot \boldsymbol F

So the *rate of stretching per unit stretch* can also be written for a direction :math:`\hat{\boldsymbol N}` in the
*initial* configuration, where :ref:`above <pygplates_primer_strain_rate_mathematics>` it was written for a direction
in the current configuration:

.. math::

   \frac{\dot{\Lambda}_{(\hat{\boldsymbol N})}}{\Lambda_{(\hat{\boldsymbol N})}} =
   \frac{\hat{\boldsymbol N} \cdot \dot{\boldsymbol E} \cdot \hat{\boldsymbol N}}
        {\hat{\boldsymbol N} \cdot \boldsymbol C \cdot \hat{\boldsymbol N}}

Dilatation
""""""""""

The dilatation, :meth:`pygplates.Strain.get_dilatation`, is the absolute value of the determinant of
:math:`\boldsymbol F`, minus one. If :math:`A` is the area of a parcel of crust in the initial configuration then (see
Chapter 4.11 in Mase for the change in volume, which becomes area when the radial dimension is ignored):

.. math::

   \frac{\Delta A}{A} = \lvert \det \boldsymbol F \rvert - 1

It does not depend on the direction of the coordinate axes, since :math:`\det \boldsymbol F` is an invariant of
:math:`\boldsymbol F`. The determinant is the ratio of the current area to the initial area, so it is positive for
any physical strain, and the absolute value then makes no difference. Only a strain that was accumulated with too
large a time increment can have a determinant that is not positive (see :ref:`pygplates_primer_strain_integration`).

Principal strains
"""""""""""""""""

The principal strains, :meth:`pygplates.Strain.get_principal_strain`, are the maximum and minimum normal strains, and
they occur along the principal axes, between which the shear strain is zero. The principal axes are the South and East
coordinate axes turned anti-clockwise (when observed from above the globe) by an angle :math:`\alpha`, which is defined
by the Eulerian deformation tensor :math:`\boldsymbol c`:

.. math::

   \tan{2 \alpha} = \frac{2 c_{\theta\phi}}{c_{\theta\theta} - c_{\phi\phi}}

The two perpendicular principal directions are then (in the local South-East coordinate system):

.. math::

   \hat{\boldsymbol n}_{(1)} &= (\cos \alpha, \sin \alpha)\\
   \hat{\boldsymbol n}_{(2)} &= (-\sin \alpha, \cos \alpha)

...and the two principal strains are the normal strains in those directions:

.. math::

   e_{(1)} &= \Lambda_{(1)} - 1 = \frac{1}{\sqrt{\hat{\boldsymbol n}_{(1)} \cdot \boldsymbol c \cdot \hat{\boldsymbol n}_{(1)}}} - 1\\
   e_{(2)} &= \Lambda_{(2)} - 1 = \frac{1}{\sqrt{\hat{\boldsymbol n}_{(2)} \cdot \boldsymbol c \cdot \hat{\boldsymbol n}_{(2)}}} - 1

The two are swapped, and :math:`\alpha` is increased by 90 degrees, if that is needed to make :math:`e_{(1)}` the
larger. The principal axes are directions in the *current* configuration, since they come from :math:`\boldsymbol c`.

.. _pygplates_primer_strain_integration:

How strain is accumulated
"""""""""""""""""""""""""

Strain is accumulated by integrating the ordinary differential equation for the rate of change of the deformation
gradient :math:`\boldsymbol F` in terms of the spatial gradients of velocity :math:`\boldsymbol L`:

.. math::

   \dot{\boldsymbol F} = \boldsymbol L \cdot \boldsymbol F

:meth:`pygplates.Strain.accumulate` approximates it with the central differencing scheme over a time increment
:math:`\Delta t`:

.. math::

   \frac{\boldsymbol{F}_{t + \Delta t} - \boldsymbol{F}_{t}}{\Delta t} =
   \frac{\boldsymbol{L}_{t + \Delta t} \boldsymbol{F}_{t + \Delta t} + \boldsymbol{L}_{t} \boldsymbol{F}_{t}}{2}

...which rearranges to become (in matrix form, with identity matrix :math:`\boldsymbol I`):

.. math::

   \boldsymbol{F}_{t + \Delta t} =
   (\boldsymbol I - \boldsymbol{L}_{t + \Delta t} \frac{\Delta t}{2})^{-1}
   (\boldsymbol I + \boldsymbol{L}_{t} \frac{\Delta t}{2}) \boldsymbol{F}_{t}

...where :math:`\Delta t` is the time increment, :math:`\boldsymbol{L}_{t}` is the previous strain rate,
:math:`\boldsymbol{L}_{t + \Delta t}` is the current strain rate, :math:`\boldsymbol{F}_{t}` is the previous strain
and :math:`\boldsymbol{F}_{t + \Delta t}` is the current strain. Here :math:`t` runs forward, so :math:`t + \Delta t`
is the *younger* of the two geological times.

.. note:: The scheme is only accurate while each strain rate multiplied by :math:`\Delta t` is small (well below
   one). A step multiplies :math:`\det \boldsymbol F` by the factor :math:`\det(\boldsymbol I + \boldsymbol{L}_{t}
   \frac{\Delta t}{2}) / \det(\boldsymbol I - \boldsymbol{L}_{t + \Delta t} \frac{\Delta t}{2})`. Once a strain rate
   times :math:`\frac{\Delta t}{2}` passes about one, the strain is not physical:

   * Usually the factor then changes sign, so the determinant is not positive, and
     :meth:`~pygplates.Strain.get_principal_strain` returns zero principal strains for such a strain (``(0, 0, 0)``
     with the default angle type).
   * But where both principal strain rates pass that limit together (as an isotropic strain rate does), the factor
     stays positive: :math:`\boldsymbol F` is turned through 180 degrees, and its principal strains are not zero.

   For scale, a strain rate of :math:`5 \times 10^{-15}` per second (the default maximum of
   :ref:`clamping <pygplates_primer_strain_rate_clamping>`) times 1 Myr is 0.16.

References
""""""""""

* Malvern, L. E. (1969). `Introduction to the mechanics of a continuous medium.
  <http://books.google.com/books?id=IIMpAQAAMAAJ>`_ Prentice-Hall.
* Mase, G.T., Smelser, R.E., & Mase, G.E. (2010). `Continuum Mechanics for Engineers
  <https://doi.org/10.1201/9781420085396>`_ (3rd ed.). CRC Press.
* Kreemer, C., G. Blewitt, and E. C. Klein (2014). `A geodetic plate motion and Global Strain Rate Model
  <https://doi.org/10.1002/2014GC005407>`_, **Geochemistry, Geophysics, Geosystems,** 15, 3849-3889.
