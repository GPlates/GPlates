.. _pygplates_primer:

Primer
======

This document covers the main areas of pyGPlates functionality, and some plate tectonic foundations.

.. _pygplates_primer_example_files:

The examples load a few small *example files* (``rotations.rot``, ``topologies.gpml``, ``volcanoes.gpml`` and
``flowline.gpml``), which are in the ``pygplates/test/fixtures`` directory of the GPlates source code. The results
shown in the comments of the examples were calculated with those files, so your own files will give other numbers.

The topologies in ``topologies.gpml`` do not move, so nothing in them deforms. The examples of deformation (on the
pages :ref:`pygplates_primer_reconstruction_using_topologies` and :ref:`pygplates_primer_deformation`) load two other
files instead, from the ``sample-code`` directory inside ``pygplates/test/fixtures``. Both are also named
``topologies.gpml``, so an example gives each of them with its directory, and ``topologies.gpml`` alone always means
the file above:

* ``sample-code/topologies.gpml`` has a deforming network that is stretched from 30.5 Ma to present day.
* ``sample-code/pygplates_clamp_and_smooth_strain_rates_and_set_rift_parameters_rift/topologies.gpml`` has a rift
  between two plates, from 132 to 120 Ma.

Each page of the Primer covers one area, and can be read on its own:

* :ref:`pygplates_primer_features` explains what a feature is: its type, ID and properties, the two ways to
  read and write a property, geological time, and why a feature stores its geometry at present day.
  It also covers the feature collections, and file formats, that features are loaded from and saved to.
* :ref:`pygplates_primer_geometries` covers points, multi-points, polylines and polygons on the unit sphere:
  why distances are in radians, why segments are great circle arcs, measuring distances, lengths and areas,
  polygon orientation and partitioning, the intersection, union and difference of polygons, interpolating between
  polylines, and date line wrapping. It also covers vectors, and converting them to North, East and Down at a point.
* :ref:`pygplates_primer_rotations` explains how plates move relative to each other through a hierarchy of plate IDs:
  plate circuit paths, why a plate can be missing from the hierarchy, and reconstruction trees. It then gives the
  rules for composing rotations, derives the equivalent and relative, total and stage rotations that a
  :class:`pygplates.RotationModel` answers queries with, and explains the order of a plate circuit with frames of
  reference. It also covers modifying the poles in rotation features, and finding and synchronising crossovers
  (changes of fixed plate).
* :ref:`pygplates_primer_reconstruction` covers reconstructing features to past times: what a feature needs in order
  to be reconstructed (why one can silently fail to move, and why one has no result outside its valid time),
  reconstruct models and snapshots, the anchor plate, motion paths and flowlines, and exporting reconstructed
  geometries.
* :ref:`pygplates_primer_plate_partitioning` covers finding which plate a geometry is in, and assigning plate IDs with
  the result: static polygons versus topologies as the partitioning plates, splitting a feature or keeping it whole,
  the properties that are copied, partitioning at a past time, and why the search order matters when plates overlap.
* :ref:`pygplates_primer_velocities` covers how fast and in which direction points on plates move: how a velocity
  is calculated from a stage rotation, which method to use for features, for arbitrary points (with static polygons
  or topologies) and along plate boundaries, the time interval and units, reading a velocity as North and East, and
  velocities relative to the anchor plate or to another plate.
* :ref:`pygplates_primer_topologies` covers topological plate boundaries and networks: what a topological feature is,
  resolving topologies through time, the resolved plates, networks and lines and their sub-segments, the boundaries
  that they share (and the gaps and overlaps between them), plate boundary statistics with the left and right plate
  convention, and exporting resolved topologies.
* :ref:`pygplates_primer_reconstruction_using_topologies` covers reconstructing geometries through topologies, in
  place of the plate IDs of features: how the points of a geometry move with the plates and networks that they are in,
  when they are deactivated, generating a history of the points over a span of time, and querying it for the points
  and for the velocities, strain rates, strains and scalar values (such as crustal thickness and tectonic subsidence)
  along the way.
* :ref:`pygplates_primer_deformation` explains how a topological network models deformation, from
  its boundary, rigid blocks and triangulation to the exponential stretching profile of rifts.
* :ref:`pygplates_primer_strain` covers how fast, and how much, the crust inside a deforming network is stretched,
  shortened and sheared: which method returns a strain rate or a strain, how to read one (dilatation, total strain
  rate, style and principal strains), how strain rates are calculated, clamped and smoothed across a network, how
  strain is accumulated through time, and the continuum mechanics behind both.
* :ref:`pygplates_primer_net_rotation` covers the net rotation of the plates: what it is, calculating it from
  topologies, reading the result, why the net rotation of one plate is not the rotation of that plate, what the
  total means when the topologies do not cover the globe, the time interval and the sample points.

:ref:`pygplates_gotchas` lists some of the traps that these pages warn about, each with a short example.

.. toctree::
   :maxdepth: 2

   primer/pygplates_primer_features
   primer/pygplates_primer_geometries
   primer/pygplates_primer_rotations
   primer/pygplates_primer_reconstruction
   primer/pygplates_primer_plate_partitioning
   primer/pygplates_primer_velocities
   primer/pygplates_primer_topologies
   primer/pygplates_primer_reconstruction_using_topologies
   primer/pygplates_primer_deformation
   primer/pygplates_primer_strain
   primer/pygplates_primer_net_rotation

..
   The sections above were once all on this page, so links into it (such as
   'pygplates_primer.html#pygplates-primer-topological-model') are published in papers, notebooks and
   other websites. Redirect such a link to the page the section now lives on. The map from anchor to
   page is generated after each build from the sections' labels (see 'write_primer_anchors()' in
   'conf.py.in'), so it follows a section that moves to another page.

.. raw:: html

   <script src="_static/primer_anchors.js"></script>
   <script>
     (function () {
       var anchor = window.location.hash.slice(1);
       if (anchor && window.PRIMER_ANCHORS && PRIMER_ANCHORS.hasOwnProperty(anchor)) {
         window.location.replace(PRIMER_ANCHORS[anchor] + window.location.hash);
       }
     })();
   </script>
