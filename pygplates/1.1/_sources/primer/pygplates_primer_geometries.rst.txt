.. _pygplates_primer_geometries:

Geometries and vectors
----------------------

This section covers the geometries that pyGPlates places on the globe, the measurements that can be made with them,
and the vectors (such as velocities) that are attached to them.

.. contents::
   :local:
   :depth: 2

.. note:: The following sample codes measure distances, lengths and areas, combine polygons, and work with vectors:

   * :ref:`pygplates_find_nearest_feature_to_a_point`
   * :ref:`pygplates_find_features_overlapping_a_polygon`
   * :ref:`pygplates_find_overlap_union_and_difference_of_polygons`
   * :ref:`pygplates_find_total_ridge_and_subduction_zone_lengths`
   * :ref:`pygplates_split_isochron_into_ridges_and_transforms`
   * :ref:`pygplates_calculate_velocities_by_plate_id`


.. _pygplates_primer_unit_sphere:

The unit sphere
^^^^^^^^^^^^^^^

PyGPlates models the globe as a sphere of radius one. Everything follows from that:

* A position is a :class:`pygplates.PointOnSphere`. It is stored as a 3D vector (x, y, z) of length one, from the
  centre of the globe to its surface, and not as a latitude and longitude. The **x** axis passes through latitude 0
  and longitude 0, the **y** axis through latitude 0 and longitude 90 (East), and the **z** axis through the North
  pole. Unit vectors have no singularity at the poles and no seam at the date line, which is why rotations and
  distances are calculated with them.
* Latitudes and longitudes are in **degrees**. Every other angle is in **radians**, and that includes *distances*:
  a distance along the surface of a unit sphere *is* the angle it subtends at the centre.
* To convert to a real distance, multiply by the radius of the Earth. :class:`pygplates.Earth` has a mean, an
  equatorial and a polar radius, in kilometres. An area is in square radians (steradians), so multiply it by the radius
  squared.

::

   import math
   import pygplates

   point = pygplates.PointOnSphere(10, 20)    # latitude 10, longitude 20
   print(point.to_lat_lon())                  # (10.0, 20.0)
   print(point.to_xyz())                      # (0.925..., 0.336..., 0.173...)

   # From latitude 10 to the North pole.
   distance = point.distance(pygplates.PointOnSphere.north_pole)
   print(math.degrees(distance))                           # 80.0 (degrees of arc)
   print(distance * pygplates.Earth.mean_radius_in_kms)    # 8895.6... (kilometres)

A latitude must be in the range [-90, 90] and a longitude in the range [-360, 360], otherwise
:class:`pygplates.InvalidLatLonError` is raised. Since the point is stored as a vector, the longitude is not
remembered: a longitude of 190 comes back from :meth:`~pygplates.PointOnSphere.to_lat_lon` as -170 (see
:ref:`pygplates_primer_date_line_wrapping` to control the range of longitudes). A point can also be created from
(x, y, z), which must have length one unless *normalise* is ``True``. :class:`pygplates.LatLonPoint` is a second
point class, that does store a latitude and longitude. There is rarely a need for it, since a ``PointOnSphere``
converts to and from latitude and longitude itself.

Wherever pyGPlates accepts a *point*, it accepts any of the following (and wherever it accepts a sequence of points,
it also accepts a ``numpy`` array of them). A function that accepts a *geometry*, such as
:meth:`pygplates.GeometryOnSphere.distance`, needs an actual ``PointOnSphere``:
::

   pygplates.PointOnSphere(10, 20)
   pygplates.LatLonPoint(10, 20)
   (10, 20)                      # (latitude, longitude)
   (0.925, 0.337, 0.174)         # (x, y, z)


.. _pygplates_primer_geometry_types:

The four types of geometry
^^^^^^^^^^^^^^^^^^^^^^^^^^

All geometries derive from :class:`pygplates.GeometryOnSphere`:

===================================== ================================================= ==========================
Geometry                              What it is                                        Number of points
===================================== ================================================= ==========================
:class:`pygplates.PointOnSphere`      A single point.                                   One.
:class:`pygplates.MultiPointOnSphere` Several points, that are not joined together.     One or more.
:class:`pygplates.PolylineOnSphere`   Points joined, in order, by line segments.        Two or more.
:class:`pygplates.PolygonOnSphere`    A closed ring of segments, which has an interior, Three or more (in each
                                      and optionally interior rings (holes).            ring).
===================================== ================================================= ==========================

The last three are created from a sequence of points, and then behave like a read-only Python sequence of
``PointOnSphere``:
::

   polyline = pygplates.PolylineOnSphere([(0, 0), (0, 10), (10, 10)])
   polygon = pygplates.PolygonOnSphere([(0, 0), (0, 10), (10, 10), (10, 0)])

   print(len(polyline))                  # 3
   print(polyline[-1].to_lat_lon())      # (10.0, 10.0)
   for point in polygon:
       print(point.to_lat_lon())

   # All the points at once, as a list of tuples or as a numpy array.
   print(polyline.to_lat_lon_list())             # [(0.0, 0.0), (0.0, 10.0), (10.0, 10.0)]
   print(polyline.to_lat_lon_array().shape)      # (3, 2)
   print(polyline.to_xyz_array().shape)          # (3, 3)

A polygon closes itself: there is no need to repeat the first point at the end (its last segment joins the last
point to the first).

**Geometries are immutable.** None of them has a method that changes it, which is what makes it safe for a geometry
to be shared (by a feature and the geometry reconstructed from it, for example) without being copied. To change a
geometry, make a new one from the points of the old:
::

   points = list(polyline)
   points.append(pygplates.PointOnSphere(20, 10))
   longer_polyline = pygplates.PolylineOnSphere(points)

A geometry can also be created from a geometry of another type, which is how to convert between them:
::

   polygon_from_polyline = pygplates.PolygonOnSphere(polyline)     # 3 points: closes the ring
   polyline_from_polygon = pygplates.PolylineOnSphere(polygon)     # 5 points: returns to the first point
   multi_point_from_polygon = pygplates.MultiPointOnSphere(polygon)

Two geometries compare equal (``==``) if they have the same type and the same points, to within a numerical
tolerance. Because of that tolerance a geometry is not hashable, so it cannot be a key of a ``dict``. The tolerance
is about 9 metres on the surface of the Earth. That is enough for a point that was calculated in two different ways
to compare equal to itself. It also means that two *different* points closer than that compare equal, as they do
when testing whether a point is ``in`` a geometry. To ask whether two points are close on any other scale, test the
distance between them.

.. _pygplates_primer_great_circle_arcs:

Segments are great circle arcs
""""""""""""""""""""""""""""""

Each segment of a polyline or polygon is a :class:`pygplates.GreatCircleArc`: the shortest path over the sphere
between its two end points. It is *not* a straight line in latitude and longitude. The segment between two points
at latitude 60 that are 90 degrees of longitude apart bows towards the pole, reaching latitude 67.8 midway:
::

   arc = pygplates.GreatCircleArc((60, 0), (60, 90))
   print(arc.get_arc_point(0.5).to_lat_lon())    # (67.79..., 45.0)

This has three consequences:

* The end points of a segment cannot be *antipodal* (on opposite sides of the globe), because every great circle
  through one also passes through the other, so there is no shortest path. Creating such a polyline or polygon raises
  :class:`pygplates.InvalidPointsForPolylineConstructionError` or
  :class:`pygplates.InvalidPointsForPolygonConstructionError`.
* A long segment drawn on a map as a straight line is drawn in the wrong place. Add points along it first
  (see :ref:`pygplates_primer_tessellation`).
* A "box" of constant latitude and longitude needs many points along its top and bottom edges, if those edges are meant
  to follow lines of latitude.

The segments of a polyline or polygon are returned by :meth:`pygplates.PolylineOnSphere.get_segments` and
:meth:`pygplates.PolygonOnSphere.get_segments`. A polyline has one less segment than it has points, and a polygon has
the same number. Each segment has a length, a direction at any point along it, and a normal to the plane of its
great circle (which is useful for finding the direction perpendicular to a ridge or a trench):
::

   for segment in polyline.get_segments():
       if not segment.is_zero_length():
           length_in_kms = segment.get_arc_length() * pygplates.Earth.mean_radius_in_kms
           direction_at_mid_point = segment.get_arc_direction(0.5)
           normal = segment.get_great_circle_normal()


.. _pygplates_primer_distances:

Distances, lengths and areas
^^^^^^^^^^^^^^^^^^^^^^^^^^^^

:meth:`pygplates.GeometryOnSphere.distance` returns the shortest distance between any two geometries, of any types.
For a polyline or polygon that is the distance to the nearest point *on its segments*, not to its nearest vertex.
It is a method of every geometry, and takes the other geometry as its argument. (It can also be called on the class,
with both geometries as arguments: ``pygplates.GeometryOnSphere.distance(point, polyline)``.)
::

   point = pygplates.PointOnSphere(5, 20)

   distance_to_polyline = point.distance(polyline)
   print(distance_to_polyline * pygplates.Earth.mean_radius_in_kms)

Three of its options are worth knowing:

* **A distance threshold.** If the geometries are further apart than *distance_threshold_radians* then ``None`` is
  returned. This is much faster than comparing the returned distance with a threshold yourself, because polylines and
  polygons have an internal spatial tree that the threshold lets it skip most of. Test the result with ``is not None``,
  since a distance of zero is also false:
  ::

     if point.distance(polyline, math.radians(15)) is not None:
         print('Within 15 degrees of the polyline.')

* **Solid polygons.** By default a polygon is just its outline, so a point *inside* a polygon is some distance from
  it. With *geometry_is_solid* (for the geometry that the method is called on) or *other_geometry_is_solid* (for the
  geometry that it is given) the interior counts as part of the polygon, and the distance to anything inside it, or
  overlapping it, is zero. That makes ``distance(...) == 0`` with a solid polygon a test for whether any geometry
  overlaps a region:
  ::

     inside_point = pygplates.PointOnSphere(5, 5)
     print(inside_point.distance(polygon))                                  # 0.0869...
     print(inside_point.distance(polygon, other_geometry_is_solid=True))    # 0.0

* **Where the closest points are.** *return_closest_positions* also returns the closest point on each geometry, and
  *return_closest_indices* the index of the closest point (of a multi-point) or segment (of a polyline or polygon):
  ::

     distance, _, closest_point_on_polyline, _, closest_segment_index = point.distance(
         polyline, return_closest_positions=True, return_closest_indices=True)

     closest_segment = polyline.get_segments()[closest_segment_index]

The length of a polyline, or of the boundary of a polygon, is :meth:`pygplates.PolylineOnSphere.get_arc_length`, and
the area of a polygon is :meth:`pygplates.PolygonOnSphere.get_area`:
::

   length_in_kms = polyline.get_arc_length() * pygplates.Earth.mean_radius_in_kms
   area_in_square_kms = polygon.get_area() * pygplates.Earth.mean_radius_in_kms**2

.. _pygplates_primer_tessellation:

Adding points along a geometry
""""""""""""""""""""""""""""""

There are two ways to add points along a polyline or polygon, for two different purposes:

* :meth:`pygplates.PolylineOnSphere.to_tessellated` returns a new geometry of the same type that **keeps the original
  points** and adds points between them, so that no two adjacent points are further apart than a threshold. The shape
  is unchanged. Use it before drawing a geometry on a map, or converting it to latitude and longitude for
  software that joins points with straight lines. The added points are evenly spaced within each segment, but the
  spacing differs from one segment to the next.
* :meth:`~pygplates.PolylineOnSphere.to_uniform_points` returns a list of points that are **evenly spaced along the
  whole geometry**, starting at its first point. The other original points are generally not among them. Use it to sample
  something at regular intervals along a line, such as the convergence rate along a trench. It can also return which
  segment each point is on, from which the local direction of the line can be found.

::

   uneven_polyline = pygplates.PolylineOnSphere([(0, 0), (0, 7.5), (10, 10)])    # Segments of 7.5 and 10.3 degrees.

   # Four pieces of 1.875 degrees, then six pieces of 1.717 degrees.
   tessellated_polyline = uneven_polyline.to_tessellated(math.radians(2))
   print(len(tessellated_polyline))                    # 11
   middle_point = pygplates.PointOnSphere(0, 7.5)
   print(middle_point in tessellated_polyline)         # True: the original points are kept.

   # A point every degree, starting at the first point.
   uniform_points = uneven_polyline.to_uniform_points(math.radians(1))
   print(len(uniform_points))                          # 18
   print(middle_point in uniform_points)               # False: only the first point is kept.


.. _pygplates_primer_polygons:

Polygons
^^^^^^^^

A :class:`pygplates.PolygonOnSphere` has an *exterior ring* and, optionally, *interior rings* that are holes in it.
A point inside a hole is outside the polygon, and the area of a hole is subtracted from the area of the polygon:
::

   polygon_with_hole = pygplates.PolygonOnSphere(
       [(0, 0), (0, 10), (10, 10), (10, 0)],            # exterior ring
       [[(4, 4), (4, 6), (6, 6), (6, 4)]])              # a list of interior rings

   print(polygon.is_point_in_polygon((5, 5)))              # True
   print(polygon_with_hole.is_point_in_polygon((5, 5)))    # False

Iterating over a polygon (and :meth:`pygplates.GeometryOnSphere.get_points`, and
:meth:`~pygplates.PolygonOnSphere.get_segments`) visits the exterior ring followed by each interior ring. The rings
are available separately from :meth:`~pygplates.PolygonOnSphere.get_exterior_ring_points`,
:meth:`~pygplates.PolygonOnSphere.get_interior_ring_points` and their ``..._segments`` equivalents.

A point on the outline of a polygon counts as inside it, and so does a point within about 9 metres of the outline. So
a point on a boundary that two polygons share is inside both of them.

.. warning:: ``point in polygon`` does **not** test whether the point is inside the polygon. A polygon is a sequence
   of points, so ``in`` tests whether the point is one of its *vertices*, as it would for a ``list``. Use
   :meth:`~pygplates.PolygonOnSphere.is_point_in_polygon`.
   ::

      print(pygplates.PointOnSphere(5, 5) in polygon)     # False: inside, but not a vertex.
      print(pygplates.PointOnSphere(0, 10) in polygon)    # True: a vertex.

.. _pygplates_primer_polygon_orientation:

Orientation
"""""""""""

On a sphere, a ring of points divides the surface into two regions, and either could be the "inside". PyGPlates
does **not** use the order of the points to decide. It takes the inside to be the **smaller** of the two regions. So
reversing the points of a polygon does not turn it inside out: the same points are inside, and
:meth:`pygplates.PolygonOnSphere.get_area` is unchanged.

.. note:: "Smaller" means less than half the area of the sphere, and that side is the inside whatever the shape of the
   ring, even one that wraps around the globe. So a polygon cannot represent "everything *except* this region": use
   the region's polygon, and invert the test. The order of the points decides only for a ring that divides the sphere
   exactly in half (four points on the equator, say): its inside is on the left as the points are followed in order.

   The rule applies to each ring of a polygon separately, and a point is inside the polygon if it is inside an odd
   number of its rings. That is why a point inside an interior ring is outside the polygon.

The order of the points is still recorded, as the orientation of the polygon *when viewed from above the surface of
the globe*. :meth:`~pygplates.PolygonOnSphere.get_orientation` returns it, and it is the sign of
:meth:`~pygplates.PolygonOnSphere.get_signed_area` (positive for counter-clockwise):
::

   print(polygon.get_orientation())     # counter_clockwise

   reversed_polygon = pygplates.PolygonOnSphere(list(reversed(polygon)))
   print(reversed_polygon.get_orientation())                  # clockwise
   print(reversed_polygon.get_area() == polygon.get_area())   # True
   print(reversed_polygon.is_point_in_polygon((5, 5)))        # True

The order of points carries meaning for polylines too. The side that the teeth of a subduction zone point to, for
example, is to the left or right of the *direction* its points are ordered in, and the left and right plates of a
plate boundary are defined the same way. So reversing the points of such a line changes what it means.

.. _pygplates_primer_polygon_partitioning:

Partitioning a geometry with a polygon
""""""""""""""""""""""""""""""""""""""

:meth:`pygplates.PolygonOnSphere.partition` cuts a geometry along the boundary of a polygon. It returns whether the
geometry is *inside*, *outside* or *intersecting* the polygon (a :class:`pygplates.PolygonOnSphere.PartitionResult <pygplates.PolygonOnSpherePartitionResult>`),
and appends the pieces that are inside and outside to two lists, if you provide them:
::

   line = pygplates.PolylineOnSphere([(5, -5), (5, 5), (5, 15)])

   inside_pieces = []
   outside_pieces = []
   result = polygon.partition(line, inside_pieces, outside_pieces)

   print(result == pygplates.PolygonOnSphere.PartitionResult.intersecting)    # True
   print(len(inside_pieces), len(outside_pieces))                             # 1 2

A point is either inside or outside. A multi-point that has points on both sides is *intersecting*, and is split into
an inside multi-point and an outside multi-point. A polyline is cut into polylines, and a polygon into polygons:
::

   overlapping_polygon = pygplates.PolygonOnSphere([(5, 5), (5, 15), (15, 15), (15, 5)])

   inside_polygons = []
   outside_polygons = []
   polygon.partition(overlapping_polygon, inside_polygons, outside_polygons)

   print(len(inside_polygons), len(outside_polygons))          # 1 1
   print(len(inside_polygons[0]), len(outside_polygons[0]))    # 4 6 (points)

Three details of cutting are worth knowing:

* **Interior rings.** The pieces of a polygon have interior rings where they need them, and the interior rings of both
  polygons take part in the cut. A polygon that surrounds the partitioning polygon, for example, is cut into the
  region of the partitioning polygon (inside) and itself with a hole there (outside).
* **Touching is not intersecting.** A geometry that only touches the polygon, or runs along its outline, is not cut.
  It is entirely inside or entirely outside (a polyline that runs along the outline is inside), and the geometry
  itself is appended to that list.
* **Slivers.** A piece of a cut polygon that is narrower than *sliver_width_threshold_radians* is dropped. If that
  leaves nothing on one side, the polygon is not cut: it is entirely on the other side. The default is about 9 metres,
  which is the distance within which two outlines count as touching. Zero keeps every piece.

This is the operation that assigning plate IDs is built on: partitioning features with the polygons of each plate,
which :class:`pygplates.PlatePartitioner` does for a whole set of plates and features at once (see
:ref:`pygplates_primer_plate_partitioning`, and the sample code
:ref:`pygplates_partition_a_polygon_into_resolved_plates`).

.. _pygplates_primer_polygon_set_operations:

Intersection, union and difference
""""""""""""""""""""""""""""""""""

Four methods of :class:`pygplates.PolygonOnSphere` combine a polygon with another polygon:

* :meth:`~pygplates.PolygonOnSphere.intersection` returns the region inside both polygons (their overlap),
* :meth:`~pygplates.PolygonOnSphere.union` the region inside either of them,
* :meth:`~pygplates.PolygonOnSphere.difference` the region inside the first polygon but outside the second, and
* :meth:`~pygplates.PolygonOnSphere.symmetric_difference` the region inside exactly one of them.

Each returns the region as a *list* of polygons, since it can be in several pieces, or empty:
::

   overlap = polygon.intersection(overlapping_polygon)
   either = polygon.union(overlapping_polygon)
   remainder = polygon.difference(overlapping_polygon)
   one_only = polygon.symmetric_difference(overlapping_polygon)

   print(len(overlap), len(either), len(remainder), len(one_only))    # 1 1 1 2

   # The overlap and the remainder make up the polygon.
   print(polygon.get_area())                                          # 0.0303...
   print(overlap[0].get_area() + remainder[0].get_area())             # 0.0303...

The polygons in a list do not overlap each other, and they have interior rings where the region has holes: the
difference between a polygon and a smaller polygon inside it is one polygon with a hole. Two polygons that are apart,
or that only touch, have an empty intersection, and their difference is the first polygon itself.

The intersection and the difference are the pieces that :meth:`~pygplates.PolygonOnSphere.partition` makes of a
polygon: ``polygon.partition(other_polygon, inside, outside)`` appends the polygons of
``other_polygon.intersection(polygon)`` to *inside*, and those of ``other_polygon.difference(polygon)`` to *outside*.
As there, each of the four methods drops the pieces that are narrower than its *sliver_width_threshold_radians* (about
9 metres by default).

No ring of a polygon can enclose more than half of the sphere (see :ref:`pygplates_primer_polygon_orientation`). So
``union()`` and ``symmetric_difference()`` raise :class:`pygplates.PartitionError` when a ring of their result would
have to, as with the union of two polygons that overlap and together cover more than half of the sphere.

The sample code :ref:`pygplates_find_overlap_union_and_difference_of_polygons` uses these methods to find how much of
a region each plate covers, and to compare two positions of a polygon.

.. _pygplates_primer_polygon_centroids:

Centroids
"""""""""

Every type of geometry has a ``get_centroid()`` method. A polygon has two kinds of centroid. Its *boundary
centroid* (:meth:`pygplates.PolygonOnSphere.get_boundary_centroid`) is the average of the mid-points of the segments
of its exterior ring, weighted by the length of each segment. It ignores any interior rings. Its *interior centroid*
(:meth:`~pygplates.PolygonOnSphere.get_interior_centroid`, which is what
:meth:`~pygplates.PolygonOnSphere.get_centroid` returns for a polygon) is the centre of mass of the polygon's
interior, with any interior rings cut out of it, projected onto the surface of the sphere. For a pear-shaped polygon
the interior centroid is nearer the wide end. Neither is guaranteed to be *inside* a concave polygon.


.. _pygplates_primer_rotation_interpolation:

Interpolating between two polylines
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

:meth:`pygplates.PolylineOnSphere.rotation_interpolate` generates polylines in between two polylines, by rotating
each point of one towards the other about a *rotation pole*. It was written to interpolate between two isochrons
that formed at the same mid-ocean ridge, in order to generate isochrons of intermediate ages. The rotation pole is then
the stage pole of the spreading, and the interpolated points move along the small circles around it, as the
ocean floor did.
::

   from_polyline = pygplates.PolylineOnSphere([(-20, 0), (-10, 1), (0, 0), (10, 2), (20, 0)])
   to_polyline = pygplates.PolylineOnSphere([(-15, 10), (-5, 11), (5, 10), (15, 12), (25, 10)])
   rotation_pole = pygplates.PointOnSphere.north_pole

   # Five polylines: a quarter, a half and three quarters of the way, and the two ends.
   interpolated_polylines = pygplates.PolylineOnSphere.rotation_interpolate(
       from_polyline, to_polyline, rotation_pole,
       [0, 0.25, 0.5, 0.75, 1])

The *interpolate* argument is either a list of ratios, as above (0 is *from_polyline* and 1 is *to_polyline*), or a
single number, which is the largest spacing to allow between interpolated polylines, in radians (the polylines are
evenly spaced, so the spacing is usually a little less). In that case the list starts with a new version of
*from_polyline* and ends with a new version of *to_polyline*, both modified as described below, and the interpolated
polylines lie between them. The ratios 0 and 1 give those same two polylines. Either way, the polylines passed in are
not changed, since geometries are immutable.

To pair up the points of the two polylines, everything is done in the reference frame in which the rotation pole is
the North pole. "Latitude" and "longitude" below are relative to the rotation pole. Rotating about the pole changes
the longitude of a point but not its latitude, so a point of one polyline is paired with the point of the other
*at the same latitude*. That requires three modifications to the original polylines, and explains each of the
function's optional arguments.

**The latitude of each polyline must decrease monotonically.** Each latitude must occur only once along a polyline.
So each polyline is reordered to start at its northernmost end, and wherever it doubles back on itself in latitude it
is replaced with a segment of constant latitude. The returned polylines therefore always run from North to South
(which may be the reverse of the originals):
::

     /|
    / |
   /  |                       ___
      |                          |
      | /|                       |
      |/ |                       |__
         |                          |
         |           ===>           |
         | /|                       |
         |/ |                       |__
            |                          |
             \                          \
              \                          \
               |                          |
               | /                        |
               |/                         |__

This is harmless for a polyline that runs roughly North-South, as isochrons do relative to their stage pole. But if the
rotation pole is badly placed, so that a polyline runs mostly East-West and strongly overlaps itself in latitude, then
its shape is severely distorted. Here the two original polylines (top) produce the interpolated polylines (bottom):
::

                                \
                                 \
            ______                \
       ____|      |____            \
    __|                |__          \
   /                      \          \
                           \          \
                            |          |
                            |          |
                            |          |

                ||
                ||
                \/

   ______________________________
                           \     \    \
                            |     |    |
                            |     |    |
                            |     |    |

**The polylines are clipped to the latitudes they have in common.** Points can only be paired where both polylines
exist. If they have no latitudes in common, or the range in common is less than *minimum_latitude_overlap_radians*
(which is also the case if either polyline spans a smaller range of latitudes than that), then ``None`` is returned:
::

   |_
     |
     |         |                         |    |    |
     |_        |_          ===>          |_   |_   |_
       |         |                         |    |    |
       |         |                         |    |    |
                 |_
                   |

*maximum_latitude_non_overlap_radians* relaxes that. It keeps up to that much of the non-overlapping part at the North
and South ends. The shorter polyline is not extended. Instead each extra point of the longer polyline is paired with
the *end point* of the shorter one, so the interpolated polylines fan out from that end point (and those extra points
are exempt from the distance threshold and the longitude flattening described below):
::

     |
     |
     |                                   |
     |                                   |    |
     |         |                         |    |    |
     |_        |_          ===>          |_   |_   |_
       |         |                         |    |    |
       |         |                         |    |    |
                 |                              |    |
                 |                                   |
                 |
                 |

**Points are added so that the polylines have the same latitudes.** A point is added to each polyline at the latitude
of each point of the other. So all the returned polylines have the same number of points, and points with the same
index have the same latitude (except in a non-overlapping part).

Two further options deal with bad input. If any pair of points is further apart than
*maximum_distance_threshold_radians* then ``None`` is returned, which rejects two polylines that are not really
neighbours. And *flatten_longitude_overlaps* deals with two polylines that *cross* each other, so that part of
*from_polyline* is on the far side of *to_polyline*. Wherever they have crossed, the points of one polyline
(*from_polyline*, for :class:`pygplates.FlattenLongitudeOverlaps.use_from <pygplates.FlattenLongitudeOverlaps>`) are
copied onto the other, which flattens the overlap:
::

    from     to
      \     /                             \  |  /
       \   /                               \ | /
        \ /                                 \|/
         .                                   .
        / \                                   \
       /   \                                   \
      /     \                                   \
     |       |                                   |
     |       |           ===>                    |
     |       |                                   |
      \     /                                   /
       \   /                                   /
        \ /                                   /
         .                                   .
        / \                                 /|\
       /   \                               / | \
      /     \                             /  |  \
     /       \                           /   |   \

Passing an empty list of ratios is a cheap way to test whether two polylines *can* be interpolated, without
interpolating them. The result is then an empty list, rather than ``None``:
::

   if pygplates.PolylineOnSphere.rotation_interpolate(from_polyline, to_polyline, rotation_pole, []) is not None:
       print('Can be interpolated.')


.. _pygplates_primer_date_line_wrapping:

Date line wrapping
^^^^^^^^^^^^^^^^^^

A geometry on the sphere has no problem crossing the date line (longitude 180), but a geometry drawn on a rectangular
map does. Converted to latitude and longitude, a polyline that crosses the date line jumps from a longitude near 180
to one near -180, and software that joins those two points with a straight line draws it right across the map. A
polygon that crosses it is worse, since it fills the wrong area.

:class:`pygplates.DateLineWrapper` fixes this by cutting polylines and polygons at the date line, adding the points
where they cross it. It returns latitudes and longitudes (:class:`pygplates.LatLonPoint`) rather than points on the
sphere, since a point on the sphere cannot tell longitude 180 from -180:
::

   date_line_wrapper = pygplates.DateLineWrapper()

   crossing_polyline = pygplates.PolylineOnSphere([(0, 170), (10, -170)])
   print(crossing_polyline.to_lat_lon_list())        # [(0.0, 170.0), (10.0, -170.0)]

   for wrapped_polyline in date_line_wrapper.wrap(crossing_polyline):
       print([point.to_lat_lon() for point in wrapped_polyline.get_points()])
   # [(0.0, 170.0), (5.11..., 180.0)]
   # [(5.11..., -180.0), (10.0, -170.0)]

The type of the result depends on the type of geometry. A point gives a ``LatLonPoint`` and a multi-point gives a
single :class:`pygplates.DateLineWrapper.LatLonMultiPoint`, since neither can be cut. A polyline gives a *list* of
:class:`pygplates.DateLineWrapper.LatLonPolyline`, and a polygon gives a *list* of
:class:`pygplates.DateLineWrapper.LatLonPolygon`. Either list has one entry if the geometry does not cross the date
line.

Two options matter for maps:

* **The central meridian.** A map that is not centred on longitude zero has its edges somewhere other than the date
  line. ``pygplates.DateLineWrapper(central_meridian)`` cuts geometries at the edges of *that* map, and returns
  longitudes in the range [*central_meridian* - 180, *central_meridian* + 180]. For a map centred on 180, the polyline
  above is not cut at all, and its longitudes become 170 and 190. A central meridian outside the range [-180, 180] is
  first wrapped into it, so 270 becomes -90.
* **Tessellation.** ``wrap(geometry, tessellate_degrees)`` also adds points along each segment, as
  tessellation does (see :ref:`pygplates_primer_tessellation`). This matters most for wrapped *polygons* on a map
  whose edge is curved (such as Mollweide): without the extra points, the side of the polygon that runs along the
  edge of the map is drawn as a straight line that cuts the corner.

Since wrapping and tessellating both add points, each wrapped polyline and polygon can also say which of its points
were in the original geometry (:meth:`~pygplates.DateLineWrapper.LatLonPolyline.get_is_original_point_flags`, and
the same method of a ``LatLonPolygon``). This is useful when only the original points should be drawn with a symbol.


.. _pygplates_primer_vectors:

Vectors
^^^^^^^

A :class:`pygplates.Vector3D` is a direction and a magnitude in 3D space: a velocity, for example, or the normal to a
great circle. Unlike a point, its length is not restricted to one. It supports addition, subtraction, negation, and
multiplication by a number, as well as the dot product, the cross product and the angle between two vectors:
::

   vector = pygplates.Vector3D(1, 2, 3)

   print((2 * vector + pygplates.Vector3D.x_axis).to_xyz())          # (3.0, 4.0, 6.0)
   print(vector.get_magnitude())                                     # 3.74...
   print(vector.dot((1, 0, 0)))                                      # 1.0
   print(pygplates.Vector3D.cross((1, 0, 0), (0, 1, 0)).to_xyz())    # (0.0, 0.0, 1.0)
   print(pygplates.Vector3D.angle_between((1, 0, 0), (0, 1, 0)))     # 1.57... (radians)

The dot product, the cross product and the angle are methods of a vector, which take the other vector as their
argument. They can also be called on the class with both vectors as arguments, as the last two lines are.

Wherever a vector is accepted, so is an (x, y, z) tuple. And since a point is also (x, y, z), the same functions work
on the positions of points, using ``point.to_xyz()``.

.. _pygplates_primer_local_cartesian:

Geocentric and local coordinates
""""""""""""""""""""""""""""""""

The (x, y, z) of a :class:`pygplates.Vector3D` is *geocentric*: it is in the same global axes as the points. That is
the right frame for calculating in, but a geocentric velocity is hard to read. What is usually wanted is how fast
something is moving North and East, *at the place where it is*, and those directions are different everywhere.

:class:`pygplates.LocalCartesian` is the coordinate system at a point on the globe whose three axes are **North**,
**East** and **Down** (towards the centre of the globe). North and East are tangent to the surface. It converts a
vector at that point between geocentric and local coordinates:
::

   local_cartesian = pygplates.LocalCartesian((0, 0))    # At latitude 0, longitude 0.

   # The geocentric y axis points East from here.
   print(local_cartesian.from_geocentric_to_north_east_down(0, 1, 0).to_xyz())    # North 0, East 1, Down 0

The result is again a ``Vector3D``, but its x, y and z are now the North, East and Down components.
For a vector that lies in the surface, such as a plate velocity, the Down component is zero.

A local vector can also be expressed as a **magnitude**, an **azimuth** and an **inclination**:

* the *magnitude* is the length of the vector (the speed, for a velocity),
* the *azimuth* is the angle clockwise from North, in radians in the range :math:`[0, 2\pi]` (so East is
  :math:`\frac{\pi}{2}`), and
* the *inclination* is the angle downwards from the surface, in radians: zero for a vector that is tangent to the
  surface, :math:`\frac{\pi}{2}` for one pointing straight down, and :math:`-\frac{\pi}{2}` for one pointing straight
  up.

::

   # A geocentric vector pointing North-East and neither up nor down (at latitude 0, longitude 0).
   magnitude, azimuth, inclination = local_cartesian.from_geocentric_to_magnitude_azimuth_inclination(0, 1, 1)
   print(magnitude, math.degrees(azimuth), math.degrees(inclination))     # 1.41..., 45 degrees, 0 degrees

Each conversion comes in two forms. The methods of a ``LocalCartesian`` instance (above) convert vectors at one point.
The static functions with the same names prefixed by ``convert_`` take a *sequence* of points and a sequence of
vectors, and convert each vector at its own point, which is the form to use for the velocities at the points of a
geometry:
::

   points = [(0, 0), (0, 90), (45, 0)]
   geocentric_velocities = [(0, 1, 0), (-1, 0, 0), (0, 1, 0)]

   local_velocities = pygplates.LocalCartesian.convert_from_geocentric_to_north_east_down(
       points, geocentric_velocities)
   for local_velocity in local_velocities:
       north, east, down = local_velocity.to_xyz()
       print(north, east, down)       # North 0, East 1, Down 0: each of them is moving East.

There are matching conversions in the other direction (``..._to_geocentric``), for creating a geocentric vector from
North, East and Down components, or from a magnitude, azimuth and inclination.
