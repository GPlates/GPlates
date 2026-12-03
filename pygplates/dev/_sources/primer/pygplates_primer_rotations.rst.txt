.. _pygplates_primer_rotations:

Rotations
=========

This section covers plate rotations in pyGPlates: the hierarchy of plates, the maths of finite rotations, how to
modify the rotations in rotation features, and crossovers.

.. contents::
   :local:
   :depth: 4

.. note:: The following sample codes query and modify rotations:

   * :ref:`pygplates_plate_rotation_hierarchy`
   * :ref:`pygplates_plate_circuits_to_anchored_plate`
   * :ref:`pygplates_modify_reconstruction_pole`
   * :ref:`pygplates_split_isochron_into_ridges_and_transforms`


.. _pygplates_primer_plate_reconstruction_hierarchy:

Plate reconstruction hierarchy
------------------------------

.. note:: `Next-generation plate-tectonic reconstructions using GPlates <https://doi.org/10.1017/CBO9780511976308.008>`_
   contains a good introduction to plate reconstruction hierarchies.

Plate motions are described as rotations of one plate relative to another. Every plate in a model moves relative to
some other plate, and within each such pair one plate is the *moving* plate and the other is the *fixed* plate. That
fixed plate, in turn, moves relative to another plate. So the pairs form a tree, known as the *reconstruction tree*,
and each pair is an *edge* of the tree.

An edge holds the rotation of its moving plate relative to its fixed plate. That rotation changes through time, so a
rotation file stores it as a :ref:`rotation sequence<pygplates_primer_rotation_sequences>`: the *total reconstruction
poles* of the pair at a series of times, where *total* means that each pole is a rotation from present day (0Ma) to
its time in the past. A *plate reconstruction hierarchy* is the tree of total reconstruction poles at one instant of
geological time.

The following diagram shows a subset of the hierarchy in the
:ref:`example rotation file <pygplates_primer_example_files>` (``rotations.rot``). A hierarchy changes through time,
and this is how it is at any time younger than 132.1Ma:
::

                  000
                   |
                   |  finite rotation (001 rel. 000)
                   |
                  001
                   |
                   |  finite rotation (701 rel. 001)
                   |
                  701(AFR)
                  /|\
                 / | \  finite rotation (802 rel. 701)
                /  |  \
             201  702  802(ANT)
              /   / \    \
             /   /   \    \  finite rotation (801 rel. 802)
            /   /     \    \
         202  704     705  801(AUS)
         / \
        /   \
       /     \
     290     291

...where *000* is the *anchored* plate (also called the *anchor* plate), at the top of the reconstruction tree. The
edge *802 rel. 701* holds the rotation of *802* (the moving plate of the pair) relative to *701* (the fixed plate of
the pair).

An edge only relates a plate to its own fixed plate. Plates that are further apart in the tree are related by a
*plate circuit path*, which is the path of edges that joins them. Composing the rotations of the edges along the path
gives the rotation of one plate relative to the other (:ref:`pygplates_primer_plate_circuit_paths` gives the order to
compose them in). There are two cases:

* An *equivalent* rotation is the rotation of a plate relative to the *anchored* plate. Its plate circuit path is the
  path of edges from the anchored plate to that plate. For plate *802* that path goes from *000* via *001* and *701*.
* A *relative* rotation is the rotation of a plate relative to *another* plate (as opposed to the anchored plate).
  Its plate circuit path can also consist of one or more edges. For example, the rotation of plate *801* relative to
  plate *291* follows the path that goes via plates *202*, *201*, *701* and *802*.

Both are composed from total reconstruction poles, so both are total rotations, from present day to the time of the
tree: an *equivalent total rotation* and a *relative total rotation*.


.. _pygplates_primer_plates_missing_from_tree:

Plates missing from the tree
^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A plate is in the reconstruction tree only if a path of edges joins it to the anchored plate at that time. And an edge
only exists at the times that its rotation sequence spans. In the
:ref:`example rotation file <pygplates_primer_example_files>` the rotation sequence of the moving/fixed plate pair
*701*/*001* ends at 141Ma, so the edge between *001* and *701* does not exist at any older time. At 200Ma, only two of
the plates in the diagram above are left in the tree:
::

                  000
                   |
                   |  finite rotation (001 rel. 000)
                   |
                  001

...where plate *701* and the whole sub-tree below it, which includes *801* and *291*, is missing, because the edge
between *001* and *701* is missing at 200Ma.

By default, the equivalent rotation of a plate that is missing from the tree is an identity rotation
(:meth:`pygplates.FiniteRotation.represents_identity_rotation` returns ``True``), and so is a relative rotation that
involves a missing plate. So at 200Ma the rotation of *801* relative to *291* is an identity rotation, even though a
path still exists between *291* and *801* (both plates are missing from the tree).

You can work around it by setting the anchor plate to the plate that the rotation is relative to (*291* here), so that
the tree is built from that plate. The following diagram shows the same plates at 200Ma, with plate *291* as the
anchored plate:
::

                  291
                   |
                   |  finite rotation (202 rel. 291)
                   |
                  202
                  / \
                 /   \  finite rotation (201 rel. 202)
                /     \
              290     201
                       |
                       |  finite rotation (701 rel. 201)
                       |
                      701(AFR)
                       |
                       |  finite rotation (802 rel. 701)
                       |
                      802(ANT)
                      / \
                     /   \  finite rotation (801 rel. 802)
                    /     \
                  702     801(AUS)
                  / \
                 /   \
                /     \
              704     705

...where *801* is joined to the anchored plate. The path from *701* up to *001* and *000* is still missing, because
the edge between *001* and *701* is missing at 200Ma. The edges between *291* and *701* are reversed (see
:ref:`pygplates_primer_reconstruction_trees`). And plate *702* is below *802*, and not *701*, because it moves
relative to *802* at times older than 132.1Ma.

In pyGPlates the two trees at 200Ma differ by one argument. ``fixed_plate_id=291`` asks for the rotation relative to
plate *291*, but the tree is still anchored at plate *000*, and both plates are missing from it.
``anchor_plate_id=291`` anchors the tree at plate *291*, and the rotation of *801* is then relative to its anchored
plate:
::

  import pygplates

  rotation_model = pygplates.RotationModel('rotations.rot')

  # The tree anchored at plate 000, at 200Ma.
  print(rotation_model.get_rotation(
      200, 801, fixed_plate_id=291).represents_identity_rotation())    # True

  # The tree anchored at plate 291, at 200Ma.
  print(rotation_model.get_rotation(
      200, 801, anchor_plate_id=291).represents_identity_rotation())   # False


.. _pygplates_primer_reconstruction_trees:

Reconstruction trees
^^^^^^^^^^^^^^^^^^^^

.. note:: The following sample codes traverse a reconstruction tree:

   * :ref:`pygplates_plate_rotation_hierarchy`
   * :ref:`pygplates_plate_circuits_to_anchored_plate`

In pyGPlates the reconstruction tree at one geological time is a :class:`pygplates.ReconstructionTree`, and each of
its edges is a :class:`pygplates.ReconstructionTreeEdge`. You rarely need either, because
:meth:`pygplates.RotationModel.get_rotation` answers most questions about rotations (see
:ref:`pygplates_primer_four_kinds_of_rotation`). A tree is for questions about the hierarchy itself: which
plate a plate moves relative to, which plates move with it, and which plate circuit path joins it to the anchored
plate.

A tree comes from a rotation model, for a reconstruction time and an anchor plate:
::

  import pygplates

  rotation_model = pygplates.RotationModel('rotations.rot')
  reconstruction_tree = rotation_model.get_reconstruction_tree(10)

  print(reconstruction_tree.get_reconstruction_time())   # 10.0
  print(reconstruction_tree.get_anchor_plate_id())       # 0
  print(len(reconstruction_tree.get_edges()))            # 447

An edge joins a moving plate to its fixed plate, and is found by its moving plate. Its parent edge is one step closer
to the anchored plate, so following the parent edges gives the plate circuit path of a plate:
::

  edge = reconstruction_tree.get_edge(801)
  while edge is not None:
      print('%d relative to %d' % (edge.get_moving_plate_id(), edge.get_fixed_plate_id()))
      edge = edge.get_parent_edge()

  # 801 relative to 802
  # 802 relative to 701
  # 701 relative to 1
  # 1 relative to 0

Each edge has the rotation of its moving plate relative to its fixed plate, and its rotation relative to the anchored
plate. Composing the relative rotations along the path, in the order that :ref:`pygplates_primer_plate_circuit_paths`
describes, gives the equivalent rotation:
::

  composed_rotation = pygplates.FiniteRotation.create_identity_rotation()
  edge = reconstruction_tree.get_edge(801)
  while edge is not None:
      composed_rotation = edge.get_relative_total_rotation() * composed_rotation
      edge = edge.get_parent_edge()

  print(composed_rotation == reconstruction_tree.get_edge(801).get_equivalent_total_rotation())   # True
  print(composed_rotation == rotation_model.get_rotation(10, 801))                                # True

In the other direction, the child edges of an edge are the plates that move relative to its moving plate, and
:meth:`~pygplates.ReconstructionTree.get_anchor_plate_edges` returns the edges at the top of the tree. Together they
visit every plate from the anchored plate downwards:
::

  def count_plates_below(edge):
      return sum(1 + count_plates_below(child_edge) for child_edge in edge.get_child_edges())

  print(len(reconstruction_tree.get_edge(801).get_child_edges()))     # 29
  print(count_plates_below(reconstruction_tree.get_edge(801)))        # 74

  for anchor_plate_edge in reconstruction_tree.get_anchor_plate_edges():
      print(anchor_plate_edge.get_moving_plate_id(), 1 + count_plates_below(anchor_plate_edge))

  # 1 446
  # 3 1

A few things are worth knowing about a tree:

* It belongs to one reconstruction time. A :ref:`rotation sequence <pygplates_primer_rotation_sequences>` becomes an
  edge only if the time range of its *enabled* time samples contains that time, and the rotation of the edge is
  interpolated at that time (a time sample can be disabled). A sequence with fewer than two enabled time samples is
  never an edge. So the tree changes through time: the rotation file above gives 450 edges at present day, and 23 at
  200Ma. The one exception is a :class:`pygplates.RotationModel` created with
  ``extend_total_reconstruction_poles_to_distant_past=True``, which extends each plate's oldest rotation sequence
  back to the distant past.
* :meth:`~pygplates.ReconstructionTree.get_edge` returns ``None`` for a plate that is not in the tree. It also returns
  ``None`` for the anchored plate, which is the moving plate of no edge.
* A plate that is not in the tree gets the identity rotation from
  :meth:`~pygplates.ReconstructionTree.get_equivalent_total_rotation`, unless you pass
  ``use_identity_for_missing_plate_ids=False``, which returns ``None`` instead.
* With a non-zero anchor plate, the edges along the plate circuit path from that plate up to plate *000* are reversed.
  In a tree anchored at plate *802*, the edge of plate *701* has the fixed plate *802*, and its relative rotation is
  the inverse of the rotation of *802* relative to *701*. The plates in a tree are those that are joined to the
  anchored plate by rotation sequences at that time. For this rotation file they are the same plates with either
  anchor plate.
* A moving plate has two rotation sequences at the time of a :ref:`crossover<pygplates_primer_crossovers>`, and
  wherever two of its sequences overlap in time. The tree uses only one of them (see
  :ref:`pygplates_primer_overlapping_sequences`).

For example:
::

  print(reconstruction_tree.get_edge(99999))                                   # None
  print(reconstruction_tree.get_equivalent_total_rotation(99999, False))       # None

  reconstruction_tree_802 = rotation_model.get_reconstruction_tree(10, anchor_plate_id=802)
  print(reconstruction_tree_802.get_edge(701).get_fixed_plate_id())            # 802
  print(len(reconstruction_tree_802.get_edges()))                              # 447


.. _pygplates_primer_working_with_finite_rotations:

Working with finite rotations
-----------------------------

A finite rotation represents the motion of a plate (relative to another plate) on the surface of the globe over a
period of geological time. In pyGPlates it is a :class:`pygplates.FiniteRotation`, which is a rotation about a pole by
an angle.

The sections that follow cover the maths of finite rotations:

* :ref:`pygplates_primer_composing_finite_rotations` covers what it means to compose two rotations.
* :ref:`pygplates_primer_plate_circuit_paths` gives the two rules for composing rotations: along a series of times,
  and along a plate circuit path.
* :ref:`pygplates_primer_four_kinds_of_rotation` uses those rules to derive the four fundamental categories of finite
  rotation. In pyGPlates all four are obtained from a :class:`pygplates.RotationModel`, with
  :meth:`~pygplates.RotationModel.get_rotation`.
* :ref:`pygplates_primer_frames_of_reference` explains why the rotations of a plate circuit are composed in the order
  that they are.


.. _pygplates_primer_composing_finite_rotations:

Composing finite rotations
^^^^^^^^^^^^^^^^^^^^^^^^^^

A composed rotation :math:`R2 \times R1` means that the rotation :math:`R1` is applied first, followed by the rotation
:math:`R2`. So it rotates a geometry in the following way:

.. math::

   \text{geometry\_final} &= R2 \times (R1 \times \text{geometry\_initial}) \\
                         &= R2 \times R1 \times \text{geometry\_initial}

...which is the same as rotating the geometry in two steps:

.. math::

   \text{geometry\_intermediate} &= R1 \times \text{geometry\_initial} \\
   \text{geometry\_final} &= R2 \times \text{geometry\_intermediate}

.. note:: Rotations are *not* commutative (:math:`R2 \times R1 \neq R1 \times R2`), so the order matters.

The composed rotation :math:`R2 \times R1` can be written in pyGPlates in either of two ways:
::

  import math

  R1 = pygplates.FiniteRotation((90, 0), math.radians(90))    # 90 degrees about the North pole
  R2 = pygplates.FiniteRotation((0, 0), math.radians(90))     # 90 degrees about latitude 0, longitude 0

  composed_rotation = R2 * R1
  composed_rotation = pygplates.FiniteRotation.compose(R2, R1)

...and so can the rotation of a geometry:
::

  geometry_initial = pygplates.PointOnSphere(0, 0)

  geometry_final = R2 * R1 * geometry_initial
  geometry_final = pygplates.FiniteRotation.compose(R2, R1) * geometry_initial

  print(geometry_final.to_lat_lon())                     # (90.0, 0.0)
  print((R1 * R2 * geometry_initial).to_lat_lon())       # about (0.0, 90.0), since the order matters

The two orders give different results because of where the point is when each rotation acts.
:math:`R2 \times R1` rotates the point at latitude 0, longitude 0 about the North pole to latitude 0, longitude 90,
and then rotates that about latitude 0, longitude 0 to the North pole. :math:`R1 \times R2` first rotates the point
about latitude 0, longitude 0, which is the point itself, so it does not move. It then rotates it about the North pole
to latitude 0, longitude 90.

Rotating a geometry returns a new geometry. The geometry that was rotated is not changed, since geometries are
immutable (see :ref:`pygplates_primer_geometry_types`).


.. _pygplates_primer_plate_circuit_paths:

Plate circuit paths
^^^^^^^^^^^^^^^^^^^

Rotations are composed along a series of times, and along a plate circuit path. This section gives the rule for each.

In the following, :math:`R(t_{1} \rightarrow t_{2})` is a rotation *from* time :math:`t_{1}` *to* time :math:`t_{2}`,
and :math:`R(P_{F} \rightarrow P_{M})` is the rotation of the moving plate :math:`P_{M}` *relative to* the fixed plate
:math:`P_{F}`.

.. note:: The inverse of a rotation :math:`R` is denoted :math:`R^{-1}`, such that
   :math:`R \times R^{-1} = R^{-1} \times R = I` where :math:`I` is the
   identity rotation. Reversing an arrow gives the
   inverse, so :math:`R(t_{2} \rightarrow t_{1}) = R(t_{1} \rightarrow t_{2})^{-1}` and
   :math:`R(P_{M} \rightarrow P_{F}) = R(P_{F} \rightarrow P_{M})^{-1}`.

A *total* rotation is a rotation at a time in the past relative to *present day* (0Ma). In other words it is *from*
present day *to* that time in the past, such as :math:`R(0 \rightarrow t_{1})`. A *stage* rotation is a rotation at a
time in the past relative to *another* time in the past. In other words it is *from* one time *to* the other, such as
:math:`R(t_{1} \rightarrow t_{2})`.

The rotation from present day (0Ma) to the *geological time* :math:`t_{2}`, via the time :math:`t_{1}`, is given by:

.. math::

   R(0 \rightarrow t_{2}) = R(t_{1} \rightarrow t_{2}) \times R(0 \rightarrow t_{1})

Post-multiplying both sides by :math:`R(t_{1} \rightarrow 0)`, and then swapping the sides, gives a stage rotation in
terms of two total rotations:

.. math::

   R(0 \rightarrow t_{2}) \times R(t_{1} \rightarrow 0) &= R(t_{1} \rightarrow t_{2}) \times R(0 \rightarrow t_{1}) \times R(t_{1} \rightarrow 0) \\
   R(0 \rightarrow t_{2}) \times R(t_{1} \rightarrow 0) &= R(t_{1} \rightarrow t_{2}) \\
   R(t_{1} \rightarrow t_{2}) &= R(0 \rightarrow t_{2}) \times R(t_{1} \rightarrow 0)

An *equivalent* rotation is the rotation of a plate relative to the anchor plate, such as
:math:`R(P_{A} \rightarrow P_{M})`, and a *relative* rotation is its rotation relative to another plate, such as
:math:`R(P_{F} \rightarrow P_{M})` (see :ref:`pygplates_primer_plate_reconstruction_hierarchy`).

The *plate circuit path* rotation from the anchor plate :math:`P_{A}` to the moving plate :math:`P_{M}`, via the fixed
plate :math:`P_{F}`, is given by:

.. math::

   R(P_{A} \rightarrow P_{M}) = R(P_{A} \rightarrow P_{F}) \times R(P_{F} \rightarrow P_{M})

Pre-multiplying both sides by :math:`R(P_{F} \rightarrow P_{A})` gives a relative rotation in terms of two equivalent
rotations:

.. math::

   R(P_{F} \rightarrow P_{A}) \times R(P_{A} \rightarrow P_{M}) &= R(P_{F} \rightarrow P_{A}) \times R(P_{A} \rightarrow P_{F}) \times R(P_{F} \rightarrow P_{M}) \\
   R(P_{F} \rightarrow P_{A}) \times R(P_{A} \rightarrow P_{M}) &= R(P_{F} \rightarrow P_{M}) \\
   R(P_{F} \rightarrow P_{M}) &= R(P_{F} \rightarrow P_{A}) \times R(P_{A} \rightarrow P_{M})

Note that the rotations for times and the rotations for plates are composed in the opposite order of each other:

* For the times :math:`0 \rightarrow t_{1} \rightarrow t_{2}` you apply the :math:`0 \rightarrow t_{1}` rotation
  first, followed by the :math:`t_{1} \rightarrow t_{2}` rotation.
* For the plate circuit :math:`P_{A} \rightarrow P_{F} \rightarrow P_{M}` you apply the
  :math:`P_{F} \rightarrow P_{M}` rotation first, followed by the :math:`P_{A} \rightarrow P_{F}` rotation. This is
  not :math:`P_{A} \rightarrow P_{F}` followed by :math:`P_{F} \rightarrow P_{M}`, as you might expect from the times.

The reason is the frame of reference that each rotation is in, which :ref:`pygplates_primer_frames_of_reference`
explains. First, though, :ref:`the four kinds of rotation <pygplates_primer_four_kinds_of_rotation>` put the two
rules to use.


.. _pygplates_primer_four_kinds_of_rotation:

The four kinds of rotation
^^^^^^^^^^^^^^^^^^^^^^^^^^

A rotation is equivalent or relative, and it is total or stage. So there are four fundamental categories of finite
rotation. The two rules of :ref:`pygplates_primer_plate_circuit_paths` give the relative rotations and the stage
rotations in terms of equivalent total rotations.

In pyGPlates all four are obtained from a :class:`pygplates.RotationModel`, with
:meth:`~pygplates.RotationModel.get_rotation`. Which of them it returns depends on the arguments that it is given:

================================================= ================= =======================
Kind of rotation                                  *fixed_plate_id*  *from_time*
================================================= ================= =======================
:ref:`pygplates_primer_equivalent_total_rotation` Not passed        Not passed
:ref:`pygplates_primer_relative_total_rotation`   The fixed plate   Not passed
:ref:`pygplates_primer_equivalent_stage_rotation` Not passed        The time to rotate from
:ref:`pygplates_primer_relative_stage_rotation`   The fixed plate   The time to rotate from
================================================= ================= =======================

Without *fixed_plate_id* the rotation is relative to the anchor plate, which is the default anchor plate of the
rotation model unless *anchor_plate_id* is passed. Without *from_time* the rotation is from present day.

.. _pygplates_primer_equivalent_total_rotation:

Equivalent total rotation
"""""""""""""""""""""""""

The equivalent total rotation of the moving plate :math:`P_{M}` relative to the anchor plate :math:`P_{A}`, from
present day (time :math:`0`) to the time :math:`t_{to}`, is:

.. math::

   R(0 \rightarrow t_{to},P_{A} \rightarrow P_{M})

It is the rotation that reconstructs a present-day geometry on plate :math:`P_{M}` to the time :math:`t_{to}`. In
pyGPlates it is obtained from :meth:`pygplates.RotationModel.get_rotation` with a time and a moving plate:
::

  rotation_model = pygplates.RotationModel('rotations.rot')

  to_time = 20
  moving_plate = 801

  equivalent_total_rotation = rotation_model.get_rotation(to_time, moving_plate)

  # Where a present-day position on plate 801 was at 20Ma.
  print((equivalent_total_rotation * pygplates.PointOnSphere(-20, 135)).to_lat_lon())   # about (-29.89, 130.38)

.. _pygplates_primer_relative_total_rotation:

Relative total rotation
"""""""""""""""""""""""

The relative total rotation of the moving plate :math:`P_{M}` relative to the fixed plate :math:`P_{F}`, from present
day (time :math:`0`) to the time :math:`t_{to}`, is:

.. math::

   R(0 \rightarrow t_{to},P_{F} \rightarrow P_{M}) \\
   &  = R(0 \rightarrow t_{to},P_{F} \rightarrow P_{A}) \times R(0 \rightarrow t_{to},P_{A} \rightarrow P_{M}) \\
   &  = R(0 \rightarrow t_{to},P_{A} \rightarrow P_{F})^{-1} \times R(0 \rightarrow t_{to},P_{A} \rightarrow P_{M})

...where :math:`P_{A}` is the anchor plate. So it is composed from the equivalent total rotations of the two plates.

In pyGPlates it is obtained from :meth:`pygplates.RotationModel.get_rotation` by also passing the fixed plate:
::

  fixed_plate = 291

  relative_total_rotation = rotation_model.get_rotation(to_time, moving_plate, fixed_plate_id=fixed_plate)

  print(relative_total_rotation ==
      rotation_model.get_rotation(to_time, fixed_plate).get_inverse() *
      rotation_model.get_rotation(to_time, moving_plate))                  # True

.. _pygplates_primer_equivalent_stage_rotation:

Equivalent stage rotation
"""""""""""""""""""""""""

The equivalent stage rotation of the moving plate :math:`P_{M}` relative to the anchor plate :math:`P_{A}`, from the
time :math:`t_{from}` to the time :math:`t_{to}`, is:

.. math::

   R(t_{from} \rightarrow t_{to},P_{A} \rightarrow P_{M}) \\
   &  = R(0 \rightarrow t_{to},P_{A} \rightarrow P_{M}) \times R(t_{from} \rightarrow 0,P_{A} \rightarrow P_{M}) \\
   &  = R(0 \rightarrow t_{to},P_{A} \rightarrow P_{M}) \times R(0 \rightarrow t_{from},P_{A} \rightarrow P_{M})^{-1}

So it is composed from the equivalent total rotations of the plate at the two times. It rotates a geometry on the
plate from where it was at :math:`t_{from}` to where it was at :math:`t_{to}`.

In pyGPlates it is obtained from :meth:`pygplates.RotationModel.get_rotation` by also passing the time to rotate from:
::

  from_time = 10

  equivalent_stage_rotation = rotation_model.get_rotation(to_time, moving_plate, from_time=from_time)

  print(equivalent_stage_rotation ==
      rotation_model.get_rotation(to_time, moving_plate) *
      rotation_model.get_rotation(from_time, moving_plate).get_inverse())  # True

.. _pygplates_primer_relative_stage_rotation:

Relative stage rotation
"""""""""""""""""""""""

The relative stage rotation of the moving plate :math:`P_{M}` relative to the fixed plate :math:`P_{F}`, from the time
:math:`t_{from}` to the time :math:`t_{to}`, is:

.. math::

   R(t_{from} \rightarrow t_{to},P_{F} \rightarrow P_{M}) \\
   &  = R(0 \rightarrow t_{to},P_{F} \rightarrow P_{M}) \times R(t_{from} \rightarrow 0,P_{F} \rightarrow P_{M}) \\
   &  = R(0 \rightarrow t_{to},P_{F} \rightarrow P_{M}) \times R(0 \rightarrow t_{from},P_{F} \rightarrow P_{M})^{-1} \\
   &  = R(0 \rightarrow t_{to},P_{F} \rightarrow P_{A}) \times R(0 \rightarrow t_{to},P_{A} \rightarrow P_{M}) \times [R(0 \rightarrow t_{from},P_{F} \rightarrow P_{A}) \times R(0 \rightarrow t_{from},P_{A} \rightarrow P_{M})]^{-1} \\
   &  = R(0 \rightarrow t_{to},P_{A} \rightarrow P_{F})^{-1} \times R(0 \rightarrow t_{to},P_{A} \rightarrow P_{M}) \times [R(0 \rightarrow t_{from},P_{A} \rightarrow P_{F})^{-1} \times R(0 \rightarrow t_{from},P_{A} \rightarrow P_{M})]^{-1} \\
   &  = R(0 \rightarrow t_{to},P_{A} \rightarrow P_{F})^{-1} \times R(0 \rightarrow t_{to},P_{A} \rightarrow P_{M}) \times R(0 \rightarrow t_{from},P_{A} \rightarrow P_{M})^{-1} \times R(0 \rightarrow t_{from},P_{A} \rightarrow P_{F})

...where :math:`P_{A}` is the anchor plate. The stage rotation is first made relative to present day, and only then
separated at the anchor plate (see :ref:`pygplates_primer_stage_rotation_plate_circuit`). So it is composed from four
equivalent total rotations: of the two plates, at the two times.

In pyGPlates it is obtained from :meth:`pygplates.RotationModel.get_rotation` by passing both the time to rotate from
and the fixed plate:
::

  relative_stage_rotation = rotation_model.get_rotation(
      to_time, moving_plate, from_time=from_time, fixed_plate_id=fixed_plate)

  print(relative_stage_rotation ==
      rotation_model.get_rotation(to_time, fixed_plate).get_inverse() *
      rotation_model.get_rotation(to_time, moving_plate) *
      rotation_model.get_rotation(from_time, moving_plate).get_inverse() *
      rotation_model.get_rotation(from_time, fixed_plate))                 # True

The sample code :ref:`pygplates_split_isochron_into_ridges_and_transforms` uses the pole of a relative stage
rotation, of the plate of an isochron relative to its conjugate plate, to tell the ridge segments of the isochron
from its transform segments.


.. _pygplates_primer_frames_of_reference:

Frames of reference
^^^^^^^^^^^^^^^^^^^

The two rules of :ref:`pygplates_primer_plate_circuit_paths` compose in opposite orders, and the reason is the frame
of reference that each rotation is in. Every rotation is a rotation in some frame of reference:

* A rotation file gives each pole relative to its fixed plate. So :math:`R(P_{F} \rightarrow P_{M})` is a rotation in
  the frame of :math:`P_{F}`, which is a frame that is attached to :math:`P_{F}` and is rotated with it. It is also
  known as the *local frame* of :math:`P_{F}`.
* The frame of the anchor plate is the *anchor frame*. It never moves, because the anchor plate is never rotated. With
  the default anchor plate (*000*) the anchor frame of the
  :ref:`example rotation file <pygplates_primer_example_files>` is its absolute reference frame, a hotspot frame, and
  with another anchor plate it is the frame of that plate.
* Before any rotation has acted, no plate has been rotated, and the frame of every plate coincides with the anchor
  frame. That is the state that every total rotation starts from, with each geometry at its present-day coordinates.

Once a plate has been rotated, its frame no longer coincides with the anchor frame. The sub-sections that follow
depend on that: the pole of :math:`R(P_{F} \rightarrow P_{M})` is a pole in the anchor frame only for as long as
:math:`P_{F}` has not been rotated.

.. _pygplates_primer_times_and_plates_order:

Why times and plates compose in opposite orders
"""""""""""""""""""""""""""""""""""""""""""""""

A composition is applied to a geometry from right to left (see :ref:`pygplates_primer_composing_finite_rotations`), so
each of its rotations acts before the rotations on its left. That decides the order of each rule in
:ref:`pygplates_primer_plate_circuit_paths`:

* **Times.** :math:`R(0 \rightarrow t_{1})` and :math:`R(t_{1} \rightarrow t_{2})` are rotations of the same moving
  plate relative to the same fixed plate. So both are in the frame of that fixed plate, and neither of them rotates
  it. The rotation that happens first is simply applied first, which puts it on the right.
* **Plates.** :math:`R(P_{F} \rightarrow P_{M})` and :math:`R(P_{A} \rightarrow P_{F})` are in different frames, and
  in the order of the rule each one acts *before its fixed plate has been rotated*.
  :math:`R(P_{F} \rightarrow P_{M})` acts first, while :math:`P_{F}` has not been rotated and its frame still
  coincides with the anchor frame. :math:`R(P_{A} \rightarrow P_{F})` acts second, and :math:`P_{A}` is never rotated.
  So each pole is used exactly as the rotation file gives it, as a pole in the anchor frame, and the composition is
  built up in the anchor frame, one rotation at a time. This holds for a plate circuit of any length. In the other
  order :math:`R(P_{A} \rightarrow P_{F})` would rotate :math:`P_{F}` first, and the pole of
  :math:`R(P_{F} \rightarrow P_{M})` would no longer be a pole in the anchor frame.

So both of these are true: :math:`R(P_{F} \rightarrow P_{M})` is a rotation in the frame of :math:`P_{F}`, and, in the
order of the rule, it is a rotation in the anchor frame. The two frames coincide when it acts.

For example, take the two rotations of :ref:`pygplates_primer_composing_finite_rotations` as a plate circuit, with
:math:`R1` as :math:`R(P_{F} \rightarrow P_{M})` and :math:`R2` as :math:`R(P_{A} \rightarrow P_{F})`. Each rotation
is about its pole as given:
::

  fixed_to_moving_rotation = R1     # R(PF -> PM) is 90 degrees about the North pole
  anchor_to_fixed_rotation = R2     # R(PA -> PF) is 90 degrees about latitude 0, longitude 0

  # A point on the moving plate.
  geometry_initial = pygplates.PointOnSphere(0, 0)

  geometry_intermediate = fixed_to_moving_rotation * geometry_initial
  geometry_final = anchor_to_fixed_rotation * geometry_intermediate

  print(geometry_intermediate.to_lat_lon())    # about (0.0, 90.0)
  print(geometry_final.to_lat_lon())           # (90.0, 0.0), which is the North pole

The orders of both rules can be checked with a rotation model. Here plate *801* moves relative to its fixed plate
*802*:
::

  # Times: from present day to 20Ma, via 10Ma.
  print(rotation_model.get_rotation(20, 801) ==
      rotation_model.get_rotation(20, 801, from_time=10) * rotation_model.get_rotation(10, 801))        # True

  # Plates: from the anchor plate to plate 801, via plate 802 (at 10Ma).
  anchor_to_802_rotation = rotation_model.get_rotation(10, 802)
  plate_802_to_801_rotation = rotation_model.get_rotation(10, 801, fixed_plate_id=802)
  print(rotation_model.get_rotation(10, 801) == anchor_to_802_rotation * plate_802_to_801_rotation)     # True
  print(rotation_model.get_rotation(10, 801) == plate_802_to_801_rotation * anchor_to_802_rotation)     # False

.. _pygplates_primer_plate_circuit_left_to_right:

Reading a plate circuit from left to right
""""""""""""""""""""""""""""""""""""""""""

A plate circuit can also be read from left to right, in the order of its path: :math:`P_{F}` is rotated relative to
:math:`P_{A}`, and then :math:`P_{M}` is rotated relative to :math:`P_{F}`. This is only a way of thinking about a
plate circuit. Mathematically, the rotations are still applied from right to left, as they always are. That is what
:math:`R_{carried}`, below, is for: it expresses this reading as rotations that are applied from right to left.

Read from left to right, :math:`R(P_{A} \rightarrow P_{F})` acts first, and rotates :math:`P_{F}`. So the local frame
of :math:`P_{F}` no longer coincides with the anchor frame when :math:`R(P_{F} \rightarrow P_{M})` acts.
:math:`R(P_{F} \rightarrow P_{M})` is still a rotation in that local frame, so its pole must be carried along with
:math:`P_{F}`, by :math:`R(P_{A} \rightarrow P_{F})`, to become a pole in the anchor frame. The rotation about the
carried pole is :math:`R_{carried}(P_{F} \rightarrow P_{M})`, and it is applied *after*
:math:`R(P_{A} \rightarrow P_{F})`:

.. math::

   R(P_{A} \rightarrow P_{F}) \times R(P_{F} \rightarrow P_{M}) &= R_{carried}(P_{F} \rightarrow P_{M}) \times R(P_{A} \rightarrow P_{F}) \\
   \text{where } R_{carried}(P_{F} \rightarrow P_{M}) &= R(P_{A} \rightarrow P_{F}) \times R(P_{F} \rightarrow P_{M}) \times R(P_{A} \rightarrow P_{F})^{-1}

...and :math:`R_{carried}(P_{F} \rightarrow P_{M})` is :math:`R(P_{F} \rightarrow P_{M})` with the same angle, and
with its pole rotated by :math:`R(P_{A} \rightarrow P_{F})`. Both readings are of the same composition, so they give
the same rotation. They are known as *extrinsic* rotations (right to left, about the axes of a frame that stays fixed)
and *intrinsic* rotations (left to right, about axes that move with each rotation).

In the example above, :math:`R(P_{A} \rightarrow P_{F})` carries the pole of :math:`R(P_{F} \rightarrow P_{M})` from
the North pole to latitude 0, longitude -90, so :math:`R_{carried}(P_{F} \rightarrow P_{M})` is 90 degrees about that
pole:
::

  pole, angle = fixed_to_moving_rotation.get_euler_pole_and_angle()
  carried_pole = anchor_to_fixed_rotation * pole
  carried_rotation = pygplates.FiniteRotation(carried_pole, angle)

  print(carried_pole.to_lat_lon())             # about (0.0, -90.0)

  geometry_intermediate = anchor_to_fixed_rotation * geometry_initial
  geometry_final = carried_rotation * geometry_intermediate

  print(geometry_intermediate.to_lat_lon())    # (0.0, 0.0), since the point is at the pole of this rotation
  print(geometry_final.to_lat_lon())           # (90.0, 0.0), which is the North pole again

This route is :math:`R_{carried}(P_{F} \rightarrow P_{M}) \times R(P_{A} \rightarrow P_{F})`, and it is applied from
right to left like the first route. Both of its poles are in the anchor frame, since the carried pole has been moved
into it. So the two readings differ only in whether a pole can be used as the rotation file gives it, because its
fixed plate has not been rotated yet, or has to be carried along first, because its fixed plate has been rotated.

The same holds for plate *801* and its fixed plate *802*:
::

  # The pole of the second rotation, after the first rotation has carried it along.
  pole, angle = plate_802_to_801_rotation.get_euler_pole_and_angle()
  carried_802_to_801_rotation = pygplates.FiniteRotation(anchor_to_802_rotation * pole, angle)
  print(anchor_to_802_rotation * plate_802_to_801_rotation ==
      carried_802_to_801_rotation * anchor_to_802_rotation)            # True

For the times :math:`0 \rightarrow t_{1} \rightarrow t_{2}` there is no local frame to follow: both rotations are in
the same frame, and nothing is carried along.

.. _pygplates_primer_stage_rotation_plate_circuit:

Splitting a stage rotation into a plate circuit
"""""""""""""""""""""""""""""""""""""""""""""""

The rule for plates only holds for total rotations. The rotations of the moving/fixed plate pairs are defined, in the
rotation file, as total reconstruction poles, which are always relative to present day (see
:ref:`pygplates_primer_rotation_sequences`). So a rotation must be relative to present day (0Ma) before it can be
separated into a plate circuit chain of moving/fixed plate pairs. Separating a stage rotation directly is a mistake:

.. math::

   R(t_{1} \rightarrow t_{2},P_{A} \rightarrow P_{C}) \neq R(t_{1} \rightarrow t_{2},P_{A} \rightarrow P_{B}) \times R(t_{1} \rightarrow t_{2},P_{B} \rightarrow P_{C})

The correct way is the one that :ref:`pygplates_primer_relative_stage_rotation` uses. The stage rotation is first
written as two total rotations (see :ref:`pygplates_primer_equivalent_stage_rotation`). Only then is each total
rotation separated into the chain :math:`P_{A} \rightarrow P_{B}` (the rotation of :math:`P_{B}` relative to
:math:`P_{A}`) and :math:`P_{B} \rightarrow P_{C}` (the rotation of :math:`P_{C}` relative to :math:`P_{B}`):

.. math::

   R(t_{1} \rightarrow t_{2},P_{A} \rightarrow P_{C}) \\
   & = R(0 \rightarrow t_{2},P_{A} \rightarrow P_{C}) \times R(0 \rightarrow t_{1},P_{A} \rightarrow P_{C})^{-1} \\
   & = R(0 \rightarrow t_{2},P_{A} \rightarrow P_{B}) \times R(0 \rightarrow t_{2},P_{B} \rightarrow P_{C}) \times R(0 \rightarrow t_{1},P_{B} \rightarrow P_{C})^{-1} \times R(0 \rightarrow t_{1},P_{A} \rightarrow P_{B})^{-1}

Expanding the mistake in the same way gives the same four rotations in a different order, and rotations are not
commutative. What the mistake leaves out is that plate :math:`P_{B}` has already been rotated at :math:`t_{1}`, by
:math:`R(0 \rightarrow t_{1},P_{A} \rightarrow P_{B})`. So its frame does not coincide with the anchor frame when the
stage rotation of :math:`P_{C}` relative to :math:`P_{B}` acts, and the pole of that stage rotation has to be carried
along with :math:`P_{B}` (as in :ref:`pygplates_primer_plate_circuit_left_to_right`):
::

  def get_stage_rotation(fixed_plate, moving_plate):
      return rotation_model.get_rotation(20, moving_plate, from_time=10, fixed_plate_id=fixed_plate)

  # The mistake: the stage rotation of plate 801 relative to the anchor plate (0), separated at plate 802.
  print(get_stage_rotation(0, 801) == get_stage_rotation(0, 802) * get_stage_rotation(802, 801))   # False

  # It is correct once the pole of the second stage rotation is carried along by the rotation of plate 802 at 10Ma.
  pole, angle = get_stage_rotation(802, 801).get_euler_pole_and_angle()
  carried_stage_rotation = pygplates.FiniteRotation(rotation_model.get_rotation(10, 802) * pole, angle)
  print(get_stage_rotation(0, 801) == get_stage_rotation(0, 802) * carried_stage_rotation)         # True


.. _pygplates_primer_modifying_rotations:

Modifying rotations
-------------------

A rotation model is built from rotation features, and you change its rotations by changing those features and then
building a new rotation model.

.. note:: The sample code :ref:`pygplates_modify_reconstruction_pole` is a complete script, and
   :ref:`pygplates_create_total_reconstruction_sequence_feature` and
   :ref:`pygplates_query_total_reconstruction_sequence_feature` create and read rotation features.


.. _pygplates_primer_rotation_sequences:

Rotation sequences
^^^^^^^^^^^^^^^^^^

A rotation feature holds one rotation sequence: the total reconstruction poles of one moving plate relative to one
fixed plate, at a series of times. :meth:`pygplates.Feature.get_total_reconstruction_pole` returns the two plates and
the sequence, which is a :class:`pygplates.GpmlIrregularSampling`. It returns ``None`` for any other kind of feature.
Each :class:`time sample<pygplates.GpmlTimeSample>` of the sequence has a time, a
:class:`pygplates.GpmlFiniteRotation`, a description (the comment in a rotation file) and a flag that disables it:
::

  rotation_features = pygplates.FeatureCollection('rotations.rot')

  # Every feature in this rotation file is a rotation feature, so none of these is None.
  for rotation_feature in rotation_features:
      fixed_plate_id, moving_plate_id, rotation_sequence = rotation_feature.get_total_reconstruction_pole()
      if moving_plate_id == 801:
          break

  print(fixed_plate_id)   # 802
  print([time_sample.get_time() for time_sample in rotation_sequence.get_time_samples()][:5])
  # [0.0, 10.9, 20.1, 33.1, 40.1]

  time_sample = rotation_sequence.get_time_samples()[1]
  print(time_sample.get_description())   #  AUS-ANT Royer & Chang 1991
  print(time_sample.is_enabled())        # True
  print(time_sample.get_value().get_finite_rotation().get_lat_lon_euler_pole_and_angle_degrees())
  # about (13.1, 36.1, -6.55)

A plate can have more than one rotation feature: one for each fixed plate either side of a
:ref:`crossover<pygplates_primer_crossovers>`, and sometimes more than one for the same fixed plate, where a long
sequence was split. So look at every feature with the moving plate that you want, as the next section does.

There are three ways to change a sequence:

* **Change a pole in place.** ``time_sample.get_value().set_finite_rotation(finite_rotation)`` changes the rotation of
  an existing time sample, and keeps its time and its description.
* **Set a pole at any time.** :meth:`~pygplates.GpmlIrregularSampling.set_value` replaces the time sample at a time,
  or inserts a new time sample, in time order, if there is none at that time. It replaces the description too, and
  enables the time sample. So pass the old description if you want to keep it, and ``is_enabled=False`` to keep a
  time sample disabled.
* **Disable a pole.** :meth:`~pygplates.GpmlTimeSample.set_disabled` makes a rotation model ignore a time sample, as
  if it were not in the sequence. :meth:`~pygplates.GpmlIrregularSampling.get_enabled_time_samples` returns the rest.

:meth:`~pygplates.GpmlIrregularSampling.get_value` returns the pole at any time within the range of the *enabled* time
samples, interpolated between the two nearest of them, and returns ``None`` outside that range. It skips disabled time
samples, as a rotation model does. The pole it returns is a copy, so changing it does not change the sequence.

Both ``get_value()`` and a rotation model rely on the time samples being in time order, from the youngest to the
oldest. Creating a ``GpmlIrregularSampling`` sorts them, and ``set_value()`` keeps them sorted. Changing the time of a
time sample with :meth:`~pygplates.GpmlTimeSample.set_time`, or adding a time sample to the list yourself, does not,
so sort the time samples afterwards.


.. _pygplates_primer_adjusting_a_pole:

Adjusting a pole
^^^^^^^^^^^^^^^^

A common task is to move a plate at some time in the past: a point on plate *801* reconstructs to one position at
60Ma, and you want it at another. The rotation that carries the first position to the second is the *adjustment*. A
:class:`pygplates.FiniteRotation` created from two points is that rotation: it moves the first point to the second
along the great circle arc between them (see :meth:`pygplates.FiniteRotation() <pygplates.FiniteRotation.__init__>`).
::

  rotation_model = pygplates.RotationModel(rotation_features)

  present_day_position = pygplates.PointOnSphere(-20, 135)
  desired_position = pygplates.PointOnSphere(-45, 130)

  reconstructed_position = rotation_model.get_rotation(60, 801) * present_day_position
  print(reconstructed_position.to_lat_lon())   # about (-45.96, 131.40)

  adjustment = pygplates.FiniteRotation(reconstructed_position, desired_position)

The adjustment was measured on the *reconstructed* position, which is the present day position rotated by the
equivalent rotation of plate *801*, :math:`R(P_{A} \rightarrow P_{M})`. So it must be applied *after* that rotation.
In a composed rotation the rotation applied first is on the right (see
:ref:`pygplates_primer_composing_finite_rotations`), so the adjusted equivalent rotation is
:math:`\text{adjustment} \times R(P_{A} \rightarrow P_{M})`, with the adjustment on the *left*. On the right, it would
be applied to the present day position, which it was not measured on.

But a pole in a rotation feature is not an equivalent rotation. It is relative to the fixed plate of that feature,
:math:`P_{F}`, so the adjustment cannot simply be composed with it. Instead, write the equivalent rotation as a
:ref:`plate circuit <pygplates_primer_plate_circuit_paths>`, put the adjusted pole :math:`R'` in place of the pole on
the left, and the adjusted equivalent rotation on the right:

.. math::

   R(P_{A} \rightarrow P_{F}) \times R'(P_{F} \rightarrow P_{M}) = \text{adjustment} \times R(P_{A} \rightarrow P_{F}) \times R(P_{F} \rightarrow P_{M})

Multiplying both sides on the left by :math:`R(P_{A} \rightarrow P_{F})^{-1}` gives the adjusted pole:

.. math::

   R'(P_{F} \rightarrow P_{M}) = R(P_{A} \rightarrow P_{F})^{-1} \times \text{adjustment} \times R(P_{A} \rightarrow P_{F}) \times R(P_{F} \rightarrow P_{M})

...where all rotations are total rotations at 60Ma. The first three rotations on the right are the same adjustment,
with its pole carried back to present day by the inverse of the fixed plate's rotation: it is the adjustment as seen
from the fixed plate, that is, in the *local frame* of :math:`P_{F}` (see
:ref:`pygplates_primer_frames_of_reference`). In pyGPlates:
::

  for rotation_feature in rotation_features:
      total_reconstruction_pole = rotation_feature.get_total_reconstruction_pole()
      if total_reconstruction_pole is None:
          continue
      fixed_plate_id, moving_plate_id, rotation_sequence = total_reconstruction_pole
      if moving_plate_id != 801:
          continue

      # The pole at 60Ma, or None if this sequence does not contain 60Ma.
      pole = rotation_sequence.get_value(60)
      if pole is None:
          continue

      fixed_plate_rotation = rotation_model.get_rotation(60, fixed_plate_id)
      adjusted_rotation = (fixed_plate_rotation.get_inverse() * adjustment *
          fixed_plate_rotation * pole.get_finite_rotation())

      # There is no time sample at 60Ma, so this inserts one.
      rotation_sequence.set_value(pygplates.GpmlFiniteRotation(adjusted_rotation), 60, 'Adjusted pole')
      adjusted_rotation_sequence = rotation_sequence

  print([time_sample.get_time() for time_sample in adjusted_rotation_sequence.get_time_samples()][6:9])
  # [53.3, 60.0, 67.7]

The rotation model that existed before the change still gives the old rotations. A
:class:`pygplates.RotationModel` does not notice later changes to its rotation features, so build a new one:
::

  adjusted_rotation_model = pygplates.RotationModel(rotation_features)

  print((rotation_model.get_rotation(60, 801) * present_day_position).to_lat_lon())           # about (-45.96, 131.40)
  print((adjusted_rotation_model.get_rotation(60, 801) * present_day_position).to_lat_lon())  # about (-45.0, 130.0)

The change reaches further than the one pole at 60Ma:

* **Neighbouring times.** Rotations are interpolated between time samples, so plate *801* also moves between the time
  samples either side of the new one (53.3Ma and 67.7Ma). At 50Ma and at 70Ma it is where it was.
* **Plates below it.** Every plate that moves relative to plate *801*, directly or through other plates, moves with
  it. Their rotations relative to plate *801* do not change.
* **Crossovers.** A crossover is put out of step when the change reaches one of its two plate circuit paths at the
  crossover time, but not the other. That can be a crossover of the plate you changed, if you changed the pole at its
  crossover time, or a crossover of a plate below it. So :ref:`synchronise the crossovers
  <pygplates_primer_synchronising_crossovers>` after changing a pole, and then build the rotation model.

::

  print(rotation_model.get_rotation(50, 801) == adjusted_rotation_model.get_rotation(50, 801))   # True
  print(rotation_model.get_rotation(55, 801) == adjusted_rotation_model.get_rotation(55, 801))   # False

  # Plate 512 moves relative to plate 801 at 60Ma.
  print(rotation_model.get_reconstruction_tree(60).get_edge(512).get_fixed_plate_id())           # 801
  print(rotation_model.get_rotation(60, 512) == adjusted_rotation_model.get_rotation(60, 512))   # False
  print(rotation_model.get_rotation(60, 512, fixed_plate_id=801) ==
      adjusted_rotation_model.get_rotation(60, 512, fixed_plate_id=801))                         # True

Finally, write the rotation features back to a file with :meth:`pygplates.FeatureCollection.write`. If the features
came from several files, load them with a :class:`pygplates.FeaturesFunctionArgument`, whose
:meth:`~pygplates.FeaturesFunctionArgument.get_files` returns each feature collection with the filename it
came from:
::

  rotation_features.write('adjusted_rotations.rot')


.. _pygplates_primer_crossovers:

Crossovers
----------

A *crossover* is a change of fixed plate. A plate can move relative to one fixed plate for part of its history, and
relative to another fixed plate before that. In a rotation file this is two
:ref:`rotation sequences <pygplates_primer_rotation_sequences>` with the same moving plate but different fixed plates,
where the youngest time of one sequence is the oldest time of the other. That time is the *crossover time*. The
sequence after the crossover (younger, nearer to present day) is the *young crossover sequence*, and the sequence
before it (older) is the *old crossover sequence*.

.. note:: The sample code :ref:`pygplates_modify_reconstruction_pole` synchronises crossovers after it changes a pole.

At the crossover time both sequences apply, so two plate circuit paths join the anchored plate to the moving plate.
The crossover is *synchronised* when both paths give the moving plate the same equivalent rotation. When they do not,
the plate jumps at the crossover time. Changing a pole, as in :ref:`pygplates_primer_adjusting_a_pole`, is one way to
put a crossover out of step.

The rotation file used elsewhere in this Primer has 133 crossovers, which is too many to follow. So this section
builds a small rotation model in which plate *2* moves relative to plate *1* until 10Ma, and relative to plate *3*
before that:
::

  import math

  def create_rotation_sequence(fixed_plate_id, moving_plate_id, poles):
      return pygplates.Feature.create_total_reconstruction_sequence(
          fixed_plate_id,
          moving_plate_id,
          pygplates.GpmlIrregularSampling([
              pygplates.GpmlTimeSample(
                  pygplates.GpmlFiniteRotation(
                      pygplates.FiniteRotation((pole_latitude, pole_longitude), math.radians(angle))),
                  time)
              for time, pole_latitude, pole_longitude, angle in poles]))

  def create_rotation_features():
      return [
          # Each pole is (time, pole latitude, pole longitude, angle).
          create_rotation_sequence(0, 1, [(0, 90, 0, 0), (20, 90, 0, 20)]),
          create_rotation_sequence(0, 3, [(0, 0, 0, 0), (20, 0, 0, -10)]),
          create_rotation_sequence(1, 2, [(0, 0, 90, 0), (5, 0, 90, 5), (10, 0, 90, 10)]),
          create_rotation_sequence(3, 2, [(10, 30, 60, 12), (15, 30, 60, 18), (20, 30, 60, 24)]),
      ]


.. _pygplates_primer_finding_crossovers:

Finding crossovers
^^^^^^^^^^^^^^^^^^

:func:`pygplates.find_crossovers` returns the crossovers in some rotation features, sorted from the youngest crossover
time to the oldest. Each is a :class:`pygplates.Crossover`, a named tuple of the crossover time, the moving plate, the
two fixed plates and the two rotation sequences:
::

  rotation_features = create_rotation_features()

  crossovers = pygplates.find_crossovers(rotation_features)
  print(len(crossovers))   # 1

  crossover = crossovers[0]
  print(crossover.time, crossover.moving_plate_id)     # 10.0 2
  print(crossover.young_crossover_fixed_plate_id)      # 1
  print(crossover.old_crossover_fixed_plate_id)        # 3

Each rotation sequence is a list of the *enabled* time samples (:class:`pygplates.GpmlTimeSample`) of the rotation
feature (or features, where a sequence was split), from the youngest to the oldest. So the two poles at the crossover
time are the last time sample of the young sequence and the first time sample of the old sequence. Composing each with
the equivalent rotation of its own fixed plate shows whether the crossover is synchronised:
::

  rotation_model = pygplates.RotationModel(rotation_features)

  young_pole = crossover.young_crossover_rotation_sequence[-1].get_value().get_finite_rotation()
  old_pole = crossover.old_crossover_rotation_sequence[0].get_value().get_finite_rotation()

  rotation_via_young_fixed_plate = rotation_model.get_rotation(10, 1) * young_pole
  rotation_via_old_fixed_plate = rotation_model.get_rotation(10, 3) * old_pole

  print(pygplates.FiniteRotation.are_equal(
      rotation_via_young_fixed_plate, rotation_via_old_fixed_plate))   # False

This crossover is not synchronised, so a point on plate *2* jumps at 10Ma:
::

  point = pygplates.PointOnSphere(0, 0)
  print((rotation_model.get_rotation(9.9999, 2) * point).to_lat_lon())    # about (-10.0, 10.0)
  print((rotation_model.get_rotation(10.0001, 2) * point).to_lat_lon())   # about (-9.2, 5.7)

The example looks either side of 10Ma because at 10Ma itself the rotation model follows only one of the two sequences,
and which one is not specified (see :ref:`pygplates_primer_overlapping_sequences`).

A *crossover_filter* function limits the crossovers that are returned. For example,
``lambda crossover: crossover.moving_plate_id == 2`` returns only the crossovers of plate *2*.


.. _pygplates_primer_overlapping_sequences:

More than one sequence at a time
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A moving plate can have more than one rotation sequence at a time: the two sequences of a crossover, at the crossover
time, or two sequences that overlap in time. A :ref:`reconstruction tree <pygplates_primer_reconstruction_trees>` has
one edge for each moving plate, so it uses only one of those sequences. Which one is not specified: it can change with
the anchor plate, and with the order of the rotation features. So do not rely on it.

Where the sequences give the same rotation, as the two of a synchronised crossover do at the crossover time, the
choice makes no difference. Where they do not, the moving plate, and every plate that moves relative to it, can jump
from one rotation to the other. So synchronise crossovers, and avoid overlapping sequences.

:func:`pygplates.find_crossovers` compares each rotation sequence of a moving plate only with the next one (in order
of their youngest times). So a sequence that overlaps a crossover can hide it. Here plate *2* also moves relative to
plate *4* from 5Ma to 15Ma, and the crossover at 10Ma is no longer found:
::

  rotation_features = create_rotation_features()
  rotation_features.append(create_rotation_sequence(4, 2, [(5, 0, 0, 3), (15, 0, 0, 9)]))

  print(len(pygplates.find_crossovers(rotation_features)))   # 0


.. _pygplates_primer_crossover_types:

Crossover types
^^^^^^^^^^^^^^^

Synchronising a crossover changes one of its two sequences to match the other. The *type* of the crossover, a
:class:`pygplates.CrossoverType` value, says which sequence is changed, and how much of it:

* The two ``synch_old`` types keep the young sequence and change the old sequence. The two ``synch_young`` types keep
  the old sequence and change the young sequence.
* An ``_only`` type changes just the pole at the crossover time. The other poles of that sequence keep their *total*
  rotations, so the stage rotation next to the crossover changes.
* An ``_and_stages`` type changes every pole of that sequence by the same amount, so the sequence keeps its *stage*
  rotations and all of its total rotations change.

The following synchronises the crossover in each of the four ways, with :func:`pygplates.synchronise_crossovers`
(described in :ref:`pygplates_primer_synchronising_crossovers`), and lists the poles that changed as
(moving plate, fixed plate, time):
::

  def get_poles(rotation_features):
      poles = {}
      for rotation_feature in rotation_features:
          fixed_plate_id, moving_plate_id, rotation_sequence = rotation_feature.get_total_reconstruction_pole()
          for time_sample in rotation_sequence.get_time_samples():
              poles[moving_plate_id, fixed_plate_id, time_sample.get_time()] = (
                  time_sample.get_value().get_finite_rotation())
      return poles

  original_poles = get_poles(create_rotation_features())

  for crossover_type in (
          pygplates.CrossoverType.synch_old_crossover_and_stages,
          pygplates.CrossoverType.synch_old_crossover_only,
          pygplates.CrossoverType.synch_young_crossover_and_stages,
          pygplates.CrossoverType.synch_young_crossover_only):
      rotation_features = create_rotation_features()
      pygplates.synchronise_crossovers(rotation_features, crossover_type_function=crossover_type)
      poles = get_poles(rotation_features)
      print([pole for pole in poles if poles[pole] != original_poles[pole]])

  # [(2, 3, 10.0), (2, 3, 15.0), (2, 3, 20.0)]
  # [(2, 3, 10.0)]
  # [(2, 1, 0.0), (2, 1, 5.0), (2, 1, 10.0)]
  # [(2, 1, 10.0)]

Note the third result. :class:`synch_young_crossover_and_stages <pygplates.CrossoverType>` changed the pole at present
day, so plate *2* no longer has an identity rotation at 0Ma. This happens whenever the young sequence reaches present
day. The other three types change only poles at, or older than, the crossover time.

The type of a crossover normally comes from the rotation file. The default *crossover_type_function*,
:meth:`pygplates.CrossoverTypeFunction.type_from_xo_tags_in_comment`, looks for a tag in the description of the young
pole at the crossover time, which is the comment at the end of that line of the rotation file:

=========== ====================================================
Tag         Crossover type
=========== ====================================================
``@xo_ig``  :class:`ignore <pygplates.CrossoverType>`
``@xo_ys``  :class:`synch_old_crossover_and_stages <pygplates.CrossoverType>`
``@xo_yf``  :class:`synch_old_crossover_only <pygplates.CrossoverType>`
``@xo_os``  :class:`synch_young_crossover_and_stages <pygplates.CrossoverType>`
``@xo_of``  :class:`synch_young_crossover_only <pygplates.CrossoverType>`
=========== ====================================================

A crossover with no tag has the type :class:`unknown <pygplates.CrossoverType>`, and cannot be synchronised. A
rotation file need not have any tags (the one used in this Primer has none). In that case pass a function that
supplies a default, or pass one type to use for every crossover:
::

  rotation_features = create_rotation_features()
  print(pygplates.find_crossovers(rotation_features)[0].type == pygplates.CrossoverType.unknown)   # True

  # Tag the young pole at the crossover time.
  fixed_plate_id, moving_plate_id, rotation_sequence = rotation_features[2].get_total_reconstruction_pole()
  rotation_sequence.get_time_samples()[-1].set_description('@xo_yf An example comment')
  print(pygplates.find_crossovers(rotation_features)[0].type ==
      pygplates.CrossoverType.synch_old_crossover_only)                                            # True

  # Or use a default for the crossovers that have no tag...
  crossovers = pygplates.find_crossovers(
      create_rotation_features(),
      crossover_type_function=pygplates.CrossoverTypeFunction.type_from_xo_tags_in_comment_default_xo_ys)
  print(crossovers[0].type == pygplates.CrossoverType.synch_old_crossover_and_stages)              # True

  # ...or give every crossover the same type.
  crossovers = pygplates.find_crossovers(
      create_rotation_features(),
      crossover_type_function=pygplates.CrossoverType.synch_old_crossover_only)

You can also pass your own function. It accepts the crossover time, the moving plate, the young and old fixed plates,
and the young and old rotation sequences, and returns a ``CrossoverType`` value.


.. _pygplates_primer_synchronising_crossovers:

Synchronising crossovers
^^^^^^^^^^^^^^^^^^^^^^^^

:func:`pygplates.synchronise_crossovers` finds the crossovers, as above, and synchronises each one according to its
type. It changes the rotation features that you pass in:
::

  rotation_features = create_rotation_features()

  crossover_results = []
  success = pygplates.synchronise_crossovers(
      rotation_features,
      crossover_type_function=pygplates.CrossoverType.synch_old_crossover_and_stages,
      crossover_results=crossover_results)

  print(success)                                                                # True
  print(crossover_results[0][1] == pygplates.CrossoverResult.synchronised)      # True

  # Plate 2 no longer jumps at 10Ma.
  rotation_model = pygplates.RotationModel(rotation_features)
  print((rotation_model.get_rotation(9.9999, 2) * point).to_lat_lon())    # about (-10.0, 10.0)
  print((rotation_model.get_rotation(10.0001, 2) * point).to_lat_lon())   # about (-10.0, 10.0)

Things to know:

* **Pass every rotation feature.** A crossover is synchronised using the plate circuit paths to both of its fixed
  plates, so the rotation features should be the whole rotation model, not only the sequences of the moving plate.
* **Files are written back only if a crossover was synchronised.** If you pass rotation filenames then the rotation
  features are written back to those files when at least one crossover was synchronised, whatever the function
  returns. The whole file is written again, so its layout can change where its rotations do not. Pass a
  :class:`pygplates.FeatureCollection` that you have loaded when you want to decide that for yourself.
* **Crossovers that you pass must come from the same features.** *crossover_filter* can be a list of crossovers
  instead of a function, such as some of those from :func:`pygplates.find_crossovers`. It is their time samples that
  are changed, so they must have been found in the rotation features that you pass. A filename is loaded again by
  each call, so load a rotation file once, as a ``FeatureCollection``, and pass that to both functions. The function
  raises ``ValueError`` if it is given crossovers and only filenames.
* **Unknown types fail.** The function returns ``False`` if any crossover has the type
  :class:`pygplates.CrossoverType.unknown <pygplates.CrossoverType>`. It still synchronises the others. With the
  default *crossover_type_function*, a rotation file that has no tags gives ``False`` and no rotation changes.
* **So does a crossover with no plate circuit.** The new pole of a crossover is the rotation of its moving plate
  relative to the fixed plate of the sequence that changes, by way of the sequence that is kept. Where no plate
  circuit joins the two at the crossover time, the crossover is left as it is and the function returns ``False``. That
  happens when the two fixed plates are not joined at that time, or when the sequence that is kept has only one
  enabled time sample, which a rotation model ignores.
* **Crossovers affect each other.** Synchronising one crossover usually affects older ones, so the function works from
  the youngest crossover to the oldest. A ``synch_young`` type changes younger poles, and so can put a crossover that
  was already synchronised out of step. So the function repeats until nothing changes. It gives up after 8 passes, and
  returns ``False``, in case the crossovers form a cycle.
* **A threshold avoids needless changes.** The poles in a PLATES rotation file are typically rounded to two decimal
  places, so few crossovers match exactly. With *crossover_threshold_degrees* a crossover is left alone unless the
  crossover pole of the sequence that would change differs from its synchronised value by more than that amount, in
  its latitude, its longitude or its angle.
* **The results say what happened.** Each entry appended to *crossover_results* is a tuple of a crossover and a
  :class:`pygplates.CrossoverResult` value. It is :class:`error <pygplates.CrossoverResult>` for a crossover of
  unknown type, or with no plate circuit.

For example, with a rotation file that has no tags:
::

  rotation_features = pygplates.FeatureCollection('rotations.rot')

  # Every crossover is of unknown type.
  print(pygplates.synchronise_crossovers(rotation_features))   # False

  crossover_results = []
  success = pygplates.synchronise_crossovers(
      rotation_features,
      crossover_threshold_degrees=0.01,
      crossover_type_function=pygplates.CrossoverTypeFunction.type_from_xo_tags_in_comment_default_xo_ys,
      crossover_results=crossover_results)

  results = [result for crossover, result in crossover_results]
  print(len(results))                                                # 133
  print(results.count(pygplates.CrossoverResult.synchronised))       # 103
  print(results.count(pygplates.CrossoverResult.not_synchronised))   # 21 (already within the threshold)
  print(results.count(pygplates.CrossoverResult.error))              # 9 (no plate circuit)

  # The nine errors make the function return False, although it synchronised the others.
  print(success)                                                     # False

  # The rotation features were changed, so rotations come from a new rotation model.
  rotation_model = pygplates.RotationModel(rotation_features)
