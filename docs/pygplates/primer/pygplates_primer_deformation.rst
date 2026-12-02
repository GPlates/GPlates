.. _pygplates_primer_deformation:

Deformation
-----------

This section covers how deformation is modelled in pyGPlates: topological networks, their rigid blocks and their
triangulation, and the exponential stretching profile of rifts.

A topological network is one of the three kinds of topology, so it is built from sections, and resolved at a
reconstruction time, in the way that :ref:`pygplates_primer_topologies` describes. This page looks inside a resolved
network. Two other pages take it from there:

* :ref:`pygplates_primer_strain` covers how the deformation inside a network is measured, as strain rates and strains.
* :ref:`pygplates_primer_reconstruction_using_topologies` covers reconstructing points through the plates and networks
  over time, which is what accumulates strain, and changes crustal thickness and tectonic subsidence.

.. contents::
   :local:
   :depth: 2

.. note:: The following sample codes look inside deforming networks, and set rift parameters:

   * :ref:`pygplates_query_network_triangulation_and_rigid_blocks`
   * :ref:`pygplates_clamp_and_smooth_strain_rates_and_set_rift_parameters`


.. _pygplates_primer_topological_network:

Topological network
^^^^^^^^^^^^^^^^^^^

To model deformation, a topological network must first be created. A network is a topological feature (see
:ref:`pygplates_primer_topological_features`) that consists of:

* a boundary polygon, which is resolved by intersecting boundary line segments (similar to a topological closed plate
  polygon),
* optional interior rigid blocks,
* individual deforming points, and
* a triangulation, with vertices from the boundary, the rigid blocks and the deforming points.

.. figure:: ../images/DeformingNetworkDiagram.png

   On the left are the elements that make up a topological network.
   On the right is the resolving of these elements at a reconstruction time to form a resolved topological network.

Each vertex of the triangulation moves with the feature that it came from. Where neighbouring vertices move
differently, the triangles between them are stretched, shortened or sheared. That is the deformation of the network,
and :ref:`pygplates_primer_strain` covers how it is measured.

More information on topological networks in GPlates/pyGPlates can be found in the following paper:

* Michael Gurnis, Ting Yang, John Cannon, Mark Turner, Simon Williams, Nicolas Flament, R. Dietmar Müller, 2018,
  `Global tectonic reconstructions with continuously deforming and evolving rigid plates <https://doi.org/10.1016/j.cageo.2018.04.007>`_,
  **Computers & Geosciences,** 116, 32-41, doi: 10.1016/j.cageo.2018.04.007

Most of the examples on this page use the deforming network of ``sample-code/topologies.gpml`` (see the
:ref:`example files <pygplates_primer_example_files>`). It is a zone that has a trench as one side, and a rigid block
inside it. The trench does not move. From 30.5 Ma the opposite side (the leading edge of the zone) and the rigid block
move with plate 201, away from the trench, so the zone is stretched. This is how it is arranged (not to scale, with
north at the top):
::

        Leading edge                                   Trench
   (moves with plate 201)                          (does not move)
              +-------------------------------------------+
              |                                           |
              |  +-------------+                          |
              |  | Rigid block |                          |
              |  |             |                          |
              |  +-------------+                          |
              |                                           |
              |              Deforming zone               |
              |                                           |
              |                                           |
              +-------------------------------------------+

The examples resolve it at 10 Ma (see :ref:`pygplates_primer_resolved_topologies` for snapshots and the resolved
topologies that they return):
::

   import pygplates

   topological_snapshot = pygplates.TopologicalSnapshot('sample-code/topologies.gpml', 'rotations.rot', 10)

   resolved_topological_network = topological_snapshot.get_resolved_topologies(
       pygplates.ResolveTopologyType.network)[0]


.. _pygplates_primer_rigid_blocks:

Rigid blocks
^^^^^^^^^^^^

A topological network can *optionally* have interior islands that are rigid. These are its *rigid blocks*. A rigid
block does not deform: all of it moves with the plate ID of its own feature.

.. note:: Any interior geometry of a network (see :meth:`pygplates.GpmlTopologicalSection.create_network_interior`)
   that is a *polygon* is considered a rigid block. A point inside a hole (an interior ring) of a rigid block's polygon
   is not in the rigid block: the point queries of a network, such as
   :meth:`pygplates.ResolvedTopologicalNetwork.get_point_location`, find it in the deforming region. But only the
   exterior ring of each rigid block becomes a hole in
   :meth:`~pygplates.ResolvedTopologicalNetwork.get_resolved_boundary` with
   ``include_rigid_blocks_as_interior_holes=True``, so there the point is outside the network, and a
   :class:`pygplates.PlatePartitioner` finds it in neither the rigid block nor the network. So avoid holes in rigid
   blocks.

Each rigid block is represented by a :class:`pygplates.ReconstructedFeatureGeometry`, and is obtained from a
:class:`pygplates.ResolvedTopologicalNetwork` with :meth:`~pygplates.ResolvedTopologicalNetwork.get_rigid_blocks`:
::

   rigid_blocks = resolved_topological_network.get_rigid_blocks()

   print(len(rigid_blocks))    # 1

For example, you can get the plate ID and the boundary polygon of each interior rigid block (if any):
::

   for rigid_block in rigid_blocks:
       rigid_block_plate_id = rigid_block.get_feature().get_reconstruction_plate_id()
       rigid_block_boundary = rigid_block.get_reconstructed_geometry()

       rigid_block_area = rigid_block_boundary.get_area() * pygplates.Earth.mean_radius_in_kms ** 2
       print(rigid_block_plate_id, round(rigid_block_area), 'square kms')    # 201 385401 square kms


.. _pygplates_primer_network_triangulation:

Network triangulation
^^^^^^^^^^^^^^^^^^^^^

The network triangulation of a :class:`resolved topological network <pygplates.ResolvedTopologicalNetwork>` is the
Delaunay triangulation of the vertices obtained from the network's boundary (a polygon), any interior
:ref:`rigid blocks <pygplates_primer_rigid_blocks>` (polygons) and any other interior geometries (points or lines).

A Delaunay triangulation is a triangulation of the *convex hull* of its vertices. So it includes triangles that are
*outside* the network's boundary, and triangles that are *inside* its interior rigid blocks. However, the *deforming
region* of a network is defined to be *inside* the network's boundary polygon but *outside* its interior rigid block
polygons (if any). Hence the triangulation contains triangles that are outside the deforming region. Therefore each
triangle has a flag (:attr:`pygplates.NetworkTriangulation.Triangle.is_in_deforming_region`) that says whether it is
in the deforming region, which it is if its centroid is in the deforming region. The triangles in the deforming
region are referred to as the *deforming triangulation*. They represent the *deforming* region of the network, and
the rigid blocks (if any) represent its *rigid* regions.

.. note:: The Delaunay triangulation is not a *constrained* triangulation. This means that the edges of some Delaunay
   triangles can cross over network boundary edges or interior block edges, rather than be constrained to follow them.
   So a deforming triangle can overlap a rigid block a little, or the outside of the network. However the flagging of
   Delaunay triangles (as deforming or non-deforming) deals with this quite effectively for current topological
   network datasets.

A network triangulation is represented by a :class:`pygplates.NetworkTriangulation`, and is obtained from the resolved
network with :meth:`~pygplates.ResolvedTopologicalNetwork.get_network_triangulation`. It consists of a sequence of
triangles and a sequence of vertices:
::

   network_triangulation = resolved_topological_network.get_network_triangulation()

   triangles = network_triangulation.get_triangles()
   vertices = network_triangulation.get_vertices()

   print(len(triangles), len(vertices))                                               # 21 16
   print(sum(1 for triangle in triangles if triangle.is_in_deforming_region))         # 16

The other five triangles are not in the deforming region: two are inside the rigid block, and three are outside the
boundary of the network.

* Each triangle is a :class:`pygplates.NetworkTriangulation.Triangle`. It contains the flag that says whether it is
  deforming or not, and a strain rate, and it references its three vertices and its three adjacent triangles.
* Each vertex is a :class:`pygplates.NetworkTriangulation.Vertex`. It contains a position, a velocity and a strain
  rate, and a list of its incident vertices and of its incident triangles.

::

   for triangle in triangles:
       triangle_is_in_deforming_region = triangle.is_in_deforming_region
       triangle_strain_rate = triangle.strain_rate

       for index in range(3):
           triangle_vertex = triangle.get_vertex(index)
           # The triangle on the other side of the edge that is opposite that vertex.
           adjacent_triangle = triangle.get_adjacent_triangle(index)
           if adjacent_triangle:  # if not at a triangulation boundary
               adjacent_triangle_strain_rate = adjacent_triangle.strain_rate

   for vertex in vertices:
       vertex_position = vertex.position
       vertex_strain_rate = vertex.strain_rate
       # A function that optionally accepts various velocity calculation parameters.
       vertex_velocity = vertex.get_velocity()

       for incident_vertex in vertex.get_incident_vertices():
           incident_vertex_position = incident_vertex.position
       for incident_triangle in vertex.get_incident_triangles():
           incident_triangle_strain_rate = incident_triangle.strain_rate

In this network the vertices on the trench do not move and the others do, which is what deforms the triangles between
them:
::

   # The speed of the fastest vertex (in km/Myr), and the largest dilatation rate of a triangle (per second).
   print(round(max(vertex.get_velocity().get_magnitude() for vertex in vertices)))                      # 27
   print('{:.1e}'.format(max(triangle.strain_rate.get_dilatation_rate() for triangle in triangles)))    # 6.7e-16

How the strain rates of the triangles and vertices are calculated, and optionally clamped and smoothed, is covered in
:ref:`pygplates_primer_strain_rates_in_triangulation` (in :ref:`pygplates_primer_strain`).


.. _pygplates_primer_exponential_rift_stretching_profile:

Exponential rift stretching profile
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A rift is typically modelled using two topological networks, one on each side of the rift axis. Each side of the rift
axis typically has a single row of triangles (between the un-stretched side and the rift axis). As a result, the
strain rate at any location within the rift will essentially be *constant*, even when the
:ref:`strain rates are smoothed <pygplates_primer_strain_rate_smoothing>`. This is because the triangulation vertices,
along both the un-stretched boundary line and the rift axis, will effectively end up with the strain rate of the
triangles (which is constant across each triangle).

To avoid the problem of *constant* stretching across the rift, an *exponential* rift stretching profile can be
activated by adding rift left/right plate ID properties to a topological network feature.

Internally the exponential strain rate profile is implemented by automatically adding more points to the interior of
the deforming triangulation, and distributing the velocities at these points such that the strain rate varies
exponentially (along the stretching direction) from the un-stretched side of the rift towards the rift axis.

.. note:: This works reasonably well for regular rifts (like AFR-SAM), but not as well for oblique rifts (like
   AUS-ANT).

.. note:: The exponential rift stretching profile affects quantities derived from strain rate such as
   :ref:`crustal thinning <pygplates_primer_reconstructed_geometry_time_span_crustal_thickness_factors>` and
   :ref:`tectonic subsidence <pygplates_primer_reconstructed_geometry_time_span_tectonic_subsidence>`.

Rift left/right plate IDs
"""""""""""""""""""""""""

An *exponential* rift stretching profile is activated by adding a ``gpml:riftLeftPlate``/``gpml:riftRightPlate`` pair
of conjugate plate ID properties to a topological network :class:`pygplates.Feature`. This can be done, for example,
by using the *rift_parameters* argument of :meth:`~pygplates.Feature.create_topological_network_feature`. The presence
of these plate IDs triggers the internal generation of an exponential strain rate rift profile when the topological
networks are resolved at a reconstruction time (using :class:`pygplates.TopologicalModel`,
:class:`pygplates.TopologicalSnapshot` or :func:`pygplates.resolve_topologies`).

For example, one of the files in ``sample-code`` (see the :ref:`example files <pygplates_primer_example_files>`) has
a rift between South America (plate 201) and Africa (plate 701), as a network on each side of the rift axis. Neither
network has rift plate IDs. To create the two networks again as a rift:
::

   topological_features = pygplates.FeatureCollection(
       'sample-code/pygplates_clamp_and_smooth_strain_rates_and_set_rift_parameters_rift/topologies.gpml')

   # The two networks of the file (first the South American side of the rift, then the African side), and the lines
   # that they are built from.
   network_features = [feature for feature in topological_features
                       if feature.get_feature_type() == pygplates.FeatureType.gpml_topological_network]
   line_features = [feature for feature in topological_features
                    if feature.get_feature_type() != pygplates.FeatureType.gpml_topological_network]

   SAM_rift_network = network_features[0].get_topological_geometry()
   SAM_rift_feature = pygplates.Feature.create_topological_network_feature(
       SAM_rift_network,
       name='SAM rift',
       valid_time=(132, 120),
       rift_parameters=(201, 701))
   SAM_rift_feature.set_reconstruction_plate_id(201)

   AFR_rift_network = network_features[1].get_topological_geometry()
   AFR_rift_feature = pygplates.Feature.create_topological_network_feature(
       AFR_rift_network,
       name='AFR rift',
       valid_time=(132, 120),
       rift_parameters=(201, 701))
   AFR_rift_feature.set_reconstruction_plate_id(701)

   rift_features = line_features + [SAM_rift_feature, AFR_rift_feature]

.. note:: A topological network feature is a *rift* only if it has both rift plate ID properties. They can be given in
   either order: which of the two plates is the left one, and which the right, does not matter.

At 122 Ma this rift is opening, and its South American side lies between an un-stretched margin at longitude -3 and
the rift axis at longitude 0. Without the rift plate IDs the dilatation rate is much the same right across that side,
and with them it rises towards the rift axis:
::

   # Three points across the South American side at 122 Ma, from near its un-stretched margin to near the rift axis.
   points = [(-25, -2.75), (-25, -1.5), (-25, -0.25)]

   for features in (topological_features, rift_features):
       rift_snapshot = pygplates.TopologicalSnapshot(features, 'rotations.rot', 122)
       strain_rates = rift_snapshot.get_point_strain_rates(points)
       print(['{:.2e}'.format(strain_rate.get_dilatation_rate()) for strain_rate in strain_rates])

   # ['1.05e-15', '1.07e-15', '1.10e-15']    without the rift plate IDs
   # ['8.36e-16', '1.05e-15', '1.35e-15']    with them

The points that the rift adds to the interior of the deforming triangulation (to give the exponential profile) are
added only along the edges of the triangulation that run from a vertex that moves with the rift's left or right plate
(on an un-stretched side of the rift) to a vertex that moves with neither (towards the rift axis), or to a vertex that
moves with the other plate. A vertex moves with a plate if its stage rotation, over the 1 Myr before the reconstruction
time, is that of the plate. So the sections along the un-stretched sides of the rift should be reconstructed with the
rift's left and right plate IDs (or with plates that move in the same way), as they are above. If no vertex moves with
either plate then no points are added to the triangulation, and the strain rate stays constant across the rift, as it
does without the rift plate IDs.

There are also three other rift parameters, in addition to the rift left/right plate IDs. They are optional, and each
can be set in either of two places:

* Individually, in a topological network feature (eg, using the *rift_parameters* argument of
  ``create_topological_network_feature()``). They then become feature properties named:

  * ``gpml:riftExponentialStretchingConstant``
  * ``gpml:riftStrainRateResolutionLog10`` (note that this is :math:`\log_{10}` of the rift strain rate resolution)
  * ``gpml:riftEdgeLengthThresholdDegrees``

* As default values for all topological network features, using the following attributes of
  :class:`pygplates.ResolveTopologyParameters`. A feature that is missing one of the properties above gets that
  parameter from here instead, when the topological networks are resolved at a reconstruction time:

  * :attr:`~pygplates.ResolveTopologyParameters.rift_exponential_stretching_constant`
  * :attr:`~pygplates.ResolveTopologyParameters.rift_strain_rate_resolution`
  * :attr:`~pygplates.ResolveTopologyParameters.rift_edge_length_threshold_degrees`

.. note:: If a parameter is set in both places, then the feature property has precedence.

The rift parameters of
:meth:`pygplates.ResolveTopologyParameters() <pygplates.ResolveTopologyParameters.__init__>` are used only by rift
networks (those with both rift plate IDs), and only for a parameter that the network's own feature does not set. Their
default values should be fine for most rifts, but you can change them as needed, for example for every network of a
topological model (see :ref:`pygplates_primer_topological_model`). Any parameter that you do not pass, whether it is a
rift parameter or not, keeps its default value:
::

   topological_model = pygplates.TopologicalModel(
       rift_features,
       'rotations.rot',
       default_resolve_topology_parameters=pygplates.ResolveTopologyParameters(
           rift_exponential_stretching_constant=1.5,   # default is 1.0
           rift_strain_rate_resolution=1e-16,          # default is 5e-17
           rift_edge_length_threshold_degrees=0.2))    # default is 0.1

Each of these three parameters has a range: the stretching constant must be positive and at most 100, the strain rate
resolution positive, and the edge length threshold from 0.001 to 180 degrees. A value outside its range raises
``ValueError``, in ``create_topological_network_feature()`` and in ``pygplates.ResolveTopologyParameters()`` alike. A
feature property that is out of range (in a file, say) is ignored when the network is resolved, as if the feature did
not have it.

Rift exponential stretching constant
""""""""""""""""""""""""""""""""""""

The strain rate in the rift stretching direction varies exponentially from the un-stretched side of the rift towards
the rift axis. The spatial variation in strain rate is:

  .. math::

     strain\_rate(x) = strain\_rate \times e^{C x} \frac{C}{e^C - 1}

...where :math:`strain\_rate` is the un-subdivided, original (constant) strain rate, :math:`C` is the *rift
exponential stretching constant*, and :math:`x = 0` at the un-stretched side and :math:`x = 1` at the stretched point.
Therefore:

.. math::

   strain\_rate(0) < strain\_rate < strain\_rate(1)

For example, when :math:`C = 1.0`:

.. math::

   strain\_rate(0) &= 0.58 \times strain\_rate \\
   strain\_rate(1) &= 1.58 \times strain\_rate

A larger constant concentrates the stretching towards the rift axis, and a constant near zero gives an almost uniform
strain rate across the rift.

Rift strain rate resolution
"""""""""""""""""""""""""""

The *rift strain rate resolution* controls how accurately the actual strain rate curve (across the rift profile)
matches the exponential curve. It is in units of :math:`second^{-1}`. Rift edges in the network triangulation are
sub-divided until the strain rate matches the exponential curve (within this tolerance).

Rift edge length threshold
""""""""""""""""""""""""""

Rift edges in the network triangulation that are shorter than the *rift edge length threshold* (in degrees) will not
be further sub-divided. So it also limits the sub-division.
