.. _pygplates_overview:

What can pyGPlates do?
======================

This document shows what pyGPlates is used for, as a series of common tasks, each with a few lines of code. It ends
with a table, :ref:`pygplates_overview_how_do_i`, that says where to look for many more tasks.

To use it:

#. Find the task that is closest to your own, in the list below or in the table.
#. Read about the concept in the :ref:`pygplates_primer`. The *Read more* link of a task goes to the section that
   explains it, and so does the *Primer* column of the table.
#. Copy the sample. The *Example* link of a task goes to the sample that its code comes from, and the *Sample code*
   column of the table names a sample for each row that has one. A sample is a complete script, with a list of the
   data files that it needs (and where to get them) and an explanation of each step.

The code under each task is part of its sample, so it is not a complete script. It leaves out the ``import`` lines
(``import pygplates``, and ``import math`` where it uses ``math``), and where it uses any other name that it does
not define, the text says what the name is.

When code of your own runs but gives a result that you did not expect, see :ref:`pygplates_gotchas`.

.. contents::
   :local:
   :depth: 1


.. _pygplates_overview_reconstruct_and_export:

Reconstruct features to a past time and export them
---------------------------------------------------

A :class:`pygplates.ReconstructModel` holds features and the rotations that move their plates, and reconstructs the
features to any time. Here the features in ``features.gpml`` are moved to where they were at 50 Ma, and
:meth:`pygplates.ReconstructSnapshot.export_reconstructed_geometries` writes them to a Shapefile. A feature that does
not exist at 50 Ma is left out. The exported file holds reconstructed positions, so it is for plotting, or for other
software, and not for loading back into pyGPlates as features.

.. sample-code:: sample-code/pygplates_reconstruct_regular_features_export.py
   :fragment: overview

* *Read more:* :ref:`pygplates_primer_reconstruct_model`
* *Example:* :ref:`pygplates_export_reconstructed_features_to_a_file`


.. _pygplates_overview_load_select_and_save:

Load features, select some and save them
----------------------------------------

A :class:`pygplates.FeatureCollection` loads the features in a file, and saves features to a file. Here the coastlines
on plate 801 are found by their reconstruction plate ID (:meth:`pygplates.Feature.get_reconstruction_plate_id`) and
written to a new file. The filename extension selects the file format, for reading and for writing, so the same two
steps convert a file from one format to another. Only GPML stores every property of every feature.

.. sample-code:: sample-code/pygplates_load_and_save_feature_collections_subset.py
   :fragment: overview

* *Read more:* :ref:`pygplates_primer_feature_collections`
* *Example:* :ref:`pygplates_load_and_save_feature_collections`


.. _pygplates_overview_create_a_feature:

Create a feature from scratch
-----------------------------

The ``create_...()`` functions of :class:`pygplates.Feature` each build a feature in one call. Here
:meth:`~pygplates.Feature.create_reconstructable_feature` makes a subduction zone from a line of present day positions
(``present_day_geometry``, a :class:`pygplates.PolylineOnSphere`), a name, the period that it exists for and the ID of
the plate that carries it. :meth:`~pygplates.Feature.set_enumeration` then sets a property that the function has no
argument for. Each property is checked against the GPlates information model as it is set, so a property that a
subduction zone cannot have raises :class:`pygplates.InformationModelError`.

.. sample-code:: sample-code/pygplates_create_common_feature_types_subduction_zone.py
   :fragment: overview

* *Read more:* :ref:`pygplates_primer_creating_features`
* *Example:* :ref:`pygplates_create_subduction_zone_feature`


.. _pygplates_overview_assign_plate_ids:

Assign plate IDs to your own data
---------------------------------

Data from outside a plate model, such as sample sites or digitised lines, has no plate IDs, so it does not move with
any plate. :func:`pygplates.partition_into_plates` finds the plate polygon that contains each geometry, and copies
properties from that polygon's feature: here its plate ID and its valid time. It returns new features, and leaves the
ones that it was given as they were. Here the points come from a GMT file, ``rotation_model`` is a
:class:`pygplates.RotationModel`, ``static_polygons_filename`` names a file of static polygons, and
``output_points_filename`` names the file to write.

.. sample-code:: sample-code/pygplates_import_geometries_and_assign_plate_ids_points_gmt.py
   :fragment: overview

* *Read more:* :ref:`pygplates_primer_why_partition`
* *Example:* :ref:`pygplates_import_points_from_a_gmt_file_and_assign_plate_ids`


.. _pygplates_overview_distance_moved:

Measure how far each feature has moved
--------------------------------------

Any geometry can measure its distance to any other with :meth:`pygplates.GeometryOnSphere.distance`. Here
``reconstruct_model`` is a :class:`pygplates.ReconstructModel` and ``reconstruction_time`` is a past time. Each
:class:`pygplates.ReconstructedFeatureGeometry` that the snapshot returns has both the present day geometry of a
feature and its reconstructed geometry, and the distance is taken between their centroids. PyGPlates works on a
sphere of radius one, so a distance is in radians: multiply it by a radius of the Earth, such as
:attr:`pygplates.Earth.mean_radius_in_kms`, for kilometres.

.. sample-code:: sample-code/pygplates_reconstruct_regular_features_distance.py
   :fragment: overview

* *Read more:* :ref:`pygplates_primer_distances`
* *Example:* :ref:`pygplates_calculate_distance_a_feature_is_reconstructed`


.. _pygplates_overview_stage_pole:

Find the stage pole between two plates
--------------------------------------

A :class:`pygplates.RotationModel` says how a plate moved: relative to the anchor plate or to another plate, and from
present day or between two times. Here :meth:`~pygplates.RotationModel.get_rotation` returns the rotation of an
isochron's plate relative to its conjugate plate, from the time that the isochron formed (``begin_time``) to a million
years before. :meth:`pygplates.FiniteRotation.get_euler_pole_and_angle` then gives its pole and angle.
``isochron_feature`` is one feature from a file of isochrons, and ``rotation_model`` was created from a rotation file.

.. sample-code:: sample-code/pygplates_split_isochron_into_ridges_and_transforms.py
   :fragment: overview

* *Read more:* :ref:`pygplates_primer_relative_stage_rotation`
* *Example:* :ref:`pygplates_split_isochron_into_ridges_and_transforms`


.. _pygplates_overview_velocities_at_points:

Calculate plate velocities at a grid of points
----------------------------------------------

A :class:`pygplates.TopologicalSnapshot` is a set of topological plates and deforming networks, resolved at one time.
:meth:`~pygplates.TopologicalSnapshot.get_point_velocities` finds the plate or network that contains each point, and
returns the velocity of each point as a :class:`pygplates.Vector3D`, in kilometres per million years by default. A
point outside them all has no velocity (``None``). Here ``topological_model`` is a
:class:`pygplates.TopologicalModel`, ``domain_points`` is a grid of points that do not move, ``delta_time`` is the
interval that a velocity is measured over (1 Myr), and the code runs once for each ``time``.

.. sample-code:: sample-code/pygplates_calculate_velocities_in_dynamic_plates.py
   :fragment: overview

* *Read more:* :ref:`Velocities at arbitrary points, with topologies <pygplates_primer_point_velocities_topologies>`
* *Example:* :ref:`pygplates_calculate_velocities_in_dynamic_plates`


.. _pygplates_overview_plate_boundary_statistics:

Sample every subduction zone at evenly spaced points
----------------------------------------------------

A :class:`pygplates.TopologicalModel` resolves topological plate boundaries at any time, here 10 Ma.
:meth:`pygplates.TopologicalSnapshot.calculate_plate_boundary_statistics` then places points at an even spacing along
the boundaries between the resolved plates, here along the subduction zones only, and returns a
:class:`pygplates.PlateBoundaryStatistic` for each point. It has the position of the point, the velocity and the
strain rate of the plate on each side, how fast the two plates converge there, and the distance along the subduction
zone to each of its ends.

.. sample-code:: sample-code/pygplates_find_distance_and_strain_rate_along_subduction_zones.py
   :fragment: overview

* *Read more:* :ref:`pygplates_primer_plate_boundary_statistics`
* *Example:* :ref:`pygplates_find_distance_and_strain_rate_along_subduction_zones`


.. _pygplates_overview_track_points:

Track points through deforming regions
--------------------------------------

:meth:`pygplates.TopologicalModel.reconstruct_geometry` moves points through time with the topologies themselves, in
place of a plate ID: over each time step, each point moves with the plate or deforming network that contains it. The
result is a :class:`pygplates.ReconstructedGeometryTimeSpan`, a history that returns the positions of the points at
any time, as here, and also their velocities, strain rates, strains, crustal thicknesses and tectonic subsidence.
Here ``topological_model`` is a :class:`pygplates.TopologicalModel`, ``initial_points`` are the positions of the
points at ``initial_time`` (30 Ma), and ``time_increment`` is the time step (1 Myr).

.. sample-code:: sample-code/pygplates_reconstruct_crustal_thickness_and_tectonic_subsidence.py
   :fragment: overview

* *Read more:* :ref:`pygplates_primer_using_topological_reconstruction`
* *Example:* :ref:`pygplates_reconstruct_crustal_thickness_and_tectonic_subsidence`


.. _pygplates_overview_net_rotation:

Calculate the net rotation of the plates
----------------------------------------

The net rotation is the single rotation that is left over when the motion of the whole surface is added up. A
:class:`pygplates.NetRotationModel` calculates it from topologies, and returns a
:class:`pygplates.NetRotationSnapshot` for any time. :meth:`~pygplates.NetRotationSnapshot.get_total_net_rotation` is
the :class:`net rotation <pygplates.NetRotation>` of all the resolved topologies together. Its rotation rate vector
lies along the pole, and has the rate, in radians per million years, as its length. Here ``net_rotation_model`` was
created from a :class:`pygplates.TopologicalModel`, and the code runs once for each ``time``.

.. sample-code:: sample-code/pygplates_calculate_net_rotation.py
   :fragment: overview

* *Read more:* :ref:`pygplates_primer_calculating_net_rotation`
* *Example:* :ref:`pygplates_calculate_net_rotation`


.. _pygplates_overview_how_do_i:

How do I...?
------------

Each row is a task, with the section of the :ref:`pygplates_primer` that explains it, its entry in the
:ref:`pygplates_reference`, and a sample that does it (where there is one).

.. list-table::
   :header-rows: 1
   :widths: 31 22 25 22
   :class: pygplates-how-do-i

   * - How do I...
     - Primer
     - Reference
     - Sample code
   * - **Features and files**
     -
     -
     -
   * - load features from a file, save them, or convert them to another file format
     - :ref:`pygplates_primer_feature_collections`
     - :class:`~pygplates.FeatureCollection`
     - :ref:`pygplates_load_and_save_feature_collections`
   * - read the name, plate ID, valid time or geometry of a feature
     - :ref:`pygplates_primer_feature_convenience_methods`
     - :class:`~pygplates.Feature`
     - :ref:`pygplates_query_common_feature_types`
   * - create a feature
     - :ref:`pygplates_primer_creating_features`
     - | :class:`~pygplates.Feature`
       | :meth:`~pygplates.Feature.create_reconstructable_feature`
     - :ref:`pygplates_create_common_feature_types`
   * - create a feature from a geometry at a past time
     - :ref:`pygplates_primer_present_day_geometry`
     - | :class:`~pygplates.Feature`
       | :meth:`~pygplates.Feature.create_reconstructable_feature`
       | :func:`~pygplates.reverse_reconstruct`
     - :ref:`pygplates_create_isochron_feature`
   * - import points or lines from a text file, and give them plate IDs
     - :ref:`pygplates_primer_why_partition`
     - :func:`~pygplates.partition_into_plates`
     - :ref:`pygplates_import_geometries_and_assign_plate_ids`
   * - **Geometries and vectors**
     -
     -
     -
   * - measure the distance between two geometries
     - :ref:`pygplates_primer_distances`
     - | :class:`~pygplates.GeometryOnSphere`
       | :meth:`~pygplates.GeometryOnSphere.distance`
     - :ref:`pygplates_find_nearest_feature_to_a_point`
   * - find the features that overlap a region
     - :ref:`pygplates_primer_distances`
     - | :class:`~pygplates.GeometryOnSphere`
       | :meth:`~pygplates.GeometryOnSphere.distance`
     - :ref:`pygplates_find_features_overlapping_a_polygon`
   * - measure the length of a line, or the area of a polygon
     - :ref:`pygplates_primer_distances`
     - | :class:`~pygplates.PolylineOnSphere`
       | :meth:`~pygplates.PolylineOnSphere.get_arc_length`
       | :class:`~pygplates.PolygonOnSphere`
       | :meth:`~pygplates.PolygonOnSphere.get_area`
     - :ref:`pygplates_find_average_area_and_subducting_boundary_proportion_of_topologies`
   * - find the overlap, union or difference of two polygons
     - :ref:`pygplates_primer_polygon_set_operations`
     - | :class:`~pygplates.PolygonOnSphere`
       | :meth:`~pygplates.PolygonOnSphere.intersection`
     - :ref:`pygplates_find_overlap_union_and_difference_of_polygons`
   * - plot a geometry that crosses the date line
     - :ref:`pygplates_primer_date_line_wrapping`
     - :class:`~pygplates.DateLineWrapper`
     -
   * - turn a velocity vector into North and East, or into a speed and a direction
     - :ref:`pygplates_primer_local_cartesian`
     - :class:`~pygplates.LocalCartesian`
     - :ref:`pygplates_calculate_velocities_by_plate_id`
   * - **Rotations**
     -
     -
     -
   * - get the rotation of a plate at a past time
     - :ref:`pygplates_primer_equivalent_total_rotation`
     - | :class:`~pygplates.RotationModel`
       | :meth:`~pygplates.RotationModel.get_rotation`
     -
   * - follow the plate circuit from a plate to the anchor plate
     - :ref:`pygplates_primer_reconstruction_trees`
     - | :class:`~pygplates.ReconstructionTreeEdge`
       | :meth:`~pygplates.ReconstructionTreeEdge.get_parent_edge`
     - :ref:`pygplates_plate_circuits_to_anchored_plate`
   * - find how one plate moved relative to another
     - :ref:`pygplates_primer_relative_stage_rotation`
     - | :class:`~pygplates.RotationModel`
       | :meth:`~pygplates.RotationModel.get_rotation`
     - :ref:`pygplates_split_isochron_into_ridges_and_transforms`
   * - see which plate each plate moves relative to
     - :ref:`pygplates_primer_reconstruction_trees`
     - :class:`~pygplates.ReconstructionTree`
     - :ref:`pygplates_plate_rotation_hierarchy`
   * - change a pole in a rotation file
     - :ref:`pygplates_primer_adjusting_a_pole`
     - | :class:`~pygplates.GpmlIrregularSampling`
       | :meth:`~pygplates.GpmlIrregularSampling.set_value`
     - :ref:`pygplates_modify_reconstruction_pole`
   * - find crossovers
     - :ref:`pygplates_primer_finding_crossovers`
     - :func:`~pygplates.find_crossovers`
     -
   * - fix crossovers after changing a pole
     - :ref:`pygplates_primer_synchronising_crossovers`
     - :func:`~pygplates.synchronise_crossovers`
     - :ref:`pygplates_modify_reconstruction_pole`
   * - **Reconstruction**
     -
     -
     -
   * - reconstruct features to a past time
     - :ref:`pygplates_primer_reconstruct_model`
     - | :class:`~pygplates.ReconstructModel`
       | :meth:`~pygplates.ReconstructModel.reconstruct_snapshot`
     - :ref:`pygplates_reconstruct_regular_features`
   * - export reconstructed geometries to a file
     - :ref:`pygplates_primer_exporting_reconstructed_geometries`
     - | :class:`~pygplates.ReconstructSnapshot`
       | :meth:`~pygplates.ReconstructSnapshot.export_reconstructed_geometries`
     - :ref:`pygplates_export_reconstructed_features_to_a_file`
   * - trace where a point on a plate has been (a motion path)
     - :ref:`pygplates_primer_motion_paths`
     - | :class:`~pygplates.Feature`
       | :meth:`~pygplates.Feature.create_motion_path`
     - :ref:`pygplates_reconstruct_motion_path_features`
   * - trace the ocean floor that has spread from a ridge (a flowline)
     - :ref:`pygplates_primer_flowlines`
     - | :class:`~pygplates.Feature`
       | :meth:`~pygplates.Feature.create_flowline`
     - :ref:`pygplates_reconstruct_flowline_features`
   * - **Plate partitioning**
     -
     -
     -
   * - assign plate IDs to features
     - :ref:`pygplates_primer_partition_features`
     - | :class:`~pygplates.PlatePartitioner`
       | :meth:`~pygplates.PlatePartitioner.partition_features`
     - :ref:`pygplates_partition_features_into_plates`
   * - find which plate each of many points is in
     - :ref:`pygplates_primer_partition_many_points`
     - | :class:`~pygplates.TopologicalSnapshot`
       | :meth:`~pygplates.TopologicalSnapshot.get_point_locations`
     - :ref:`pygplates_find_plates_and_strain_rates_at_static_points`
   * - **Velocities**
     -
     -
     -
   * - calculate the velocity of each point of a feature
     - :ref:`pygplates_primer_reconstructed_feature_velocities`
     - | :class:`~pygplates.ReconstructedFeatureGeometry`
       | :meth:`~pygplates.ReconstructedFeatureGeometry.get_reconstructed_geometry_point_velocities`
     - :ref:`pygplates_calculate_velocities_by_plate_id`
   * - calculate velocities at a grid of points
     - :ref:`pygplates_primer_point_velocities`
     - | :class:`~pygplates.TopologicalSnapshot`
       | :meth:`~pygplates.TopologicalSnapshot.get_point_velocities`
     - :ref:`pygplates_calculate_velocities_in_dynamic_plates`
   * - calculate velocities at points, using static polygons
     - :ref:`Velocities at arbitrary points, with static polygons <pygplates_primer_point_velocities_static_polygons>`
     - | :class:`~pygplates.ReconstructSnapshot`
       | :meth:`~pygplates.ReconstructSnapshot.get_point_velocities`
     - :ref:`pygplates_calculate_velocities_in_static_polygons`
   * - **Topologies**
     -
     -
     -
   * - resolve topological plates and networks at a past time
     - :ref:`pygplates_primer_topological_snapshot`
     - | :class:`~pygplates.TopologicalModel`
       | :meth:`~pygplates.TopologicalModel.topological_snapshot`
     - :ref:`pygplates_find_average_area_and_subducting_boundary_proportion_of_topologies`
   * - export resolved plates and networks to a file
     - :ref:`pygplates_primer_exporting_resolved_topologies`
     - | :class:`~pygplates.TopologicalSnapshot`
       | :meth:`~pygplates.TopologicalSnapshot.export_resolved_topologies`
     -
   * - measure the total length of ridges and subduction zones
     - :ref:`pygplates_primer_shared_sub_segments`
     - | :class:`~pygplates.TopologicalSnapshot`
       | :meth:`~pygplates.TopologicalSnapshot.get_resolved_topological_sections`
     - :ref:`pygplates_find_total_ridge_and_subduction_zone_lengths`
   * - find how fast plates converge along a subduction zone
     - :ref:`pygplates_primer_plate_boundary_obliquity`
     - :class:`~pygplates.PlateBoundaryStatistic`
     - :ref:`pygplates_find_divergence_at_subduction_zones_and_convergence_at_ridges`
   * - find the overriding plate of a subduction zone
     - :ref:`pygplates_primer_shared_sub_segments`
     - | :class:`~pygplates.ResolvedTopologicalSharedSubSegment`
       | :meth:`~pygplates.ResolvedTopologicalSharedSubSegment.get_overriding_plate`
     - :ref:`pygplates_find_overriding_plate_of_closest_subducting_line`
   * - find gaps and overlaps between plates
     - :ref:`pygplates_primer_topology_gaps_and_overlaps`
     - | :class:`~pygplates.ResolvedTopologicalSharedSubSegment`
       | :meth:`~pygplates.ResolvedTopologicalSharedSubSegment.get_sharing_resolved_topologies`
     - :ref:`pygplates_detect_topology_gaps_and_overlaps`
   * - create topological plate boundaries and networks
     - :ref:`pygplates_primer_topological_features`
     - | :class:`~pygplates.Feature`
       | :meth:`~pygplates.Feature.create_topological_feature`
     - :ref:`pygplates_create_topological_features`
   * - **Reconstruction using topologies, and deformation**
     -
     -
     -
   * - reconstruct points through plates and deforming networks
     - :ref:`pygplates_primer_using_topological_reconstruction`
     - | :class:`~pygplates.TopologicalModel`
       | :meth:`~pygplates.TopologicalModel.reconstruct_geometry`
     - :ref:`pygplates_reconstruct_crustal_thickness_and_tectonic_subsidence`
   * - reconstruct points one time step at a time
     - :ref:`pygplates_primer_using_topological_reconstruction`
     - | :class:`~pygplates.TopologicalSnapshot`
       | :meth:`~pygplates.TopologicalSnapshot.reconstruct_points`
     - :ref:`pygplates_reconstruct_points_step_by_step_through_topologies`
   * - track crustal thickness and tectonic subsidence
     - :ref:`pygplates_primer_reconstructed_geometry_time_span_scalar_values`
     - | :class:`~pygplates.ReconstructedGeometryTimeSpan`
       | :meth:`~pygplates.ReconstructedGeometryTimeSpan.get_crustal_thicknesses`
     - :ref:`pygplates_reconstruct_crustal_thickness_and_tectonic_subsidence`
   * - look at the triangles and rigid blocks of a deforming network
     - :ref:`pygplates_primer_network_triangulation`
     - | :class:`~pygplates.ResolvedTopologicalNetwork`
       | :meth:`~pygplates.ResolvedTopologicalNetwork.get_network_triangulation`
     - :ref:`pygplates_query_network_triangulation_and_rigid_blocks`
   * - **Strain and strain rate**
     -
     -
     -
   * - find the strain rate at a point
     - :ref:`pygplates_primer_strain_rate_methods`
     - | :class:`~pygplates.TopologicalSnapshot`
       | :meth:`~pygplates.TopologicalSnapshot.get_point_strain_rates`
     - :ref:`pygplates_find_plates_and_strain_rates_at_static_points`
   * - find the strain that a point has accumulated
     - :ref:`pygplates_primer_strain_methods`
     - | :class:`~pygplates.ReconstructedGeometryTimeSpan`
       | :meth:`~pygplates.ReconstructedGeometryTimeSpan.get_strains`
     - :ref:`pygplates_reconstruct_strain_and_strain_rate`
   * - clamp or smooth strain rates
     - :ref:`pygplates_primer_strain_rates_in_triangulation`
     - :class:`~pygplates.ResolveTopologyParameters`
     - :ref:`pygplates_clamp_and_smooth_strain_rates_and_set_rift_parameters`
   * - **Net rotation**
     -
     -
     -
   * - calculate the net rotation of the plates
     - :ref:`pygplates_primer_calculating_net_rotation`
     - :class:`~pygplates.NetRotationModel`
     - :ref:`pygplates_calculate_net_rotation`
