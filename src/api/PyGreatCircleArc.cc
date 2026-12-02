/* $Id$ */

/**
 * \file 
 * $Revision$
 * $Date$
 * 
 * Copyright (C) 2013 The University of Sydney, Australia
 *
 * This file is part of GPlates.
 *
 * GPlates is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License, version 2, as published by
 * the Free Software Foundation.
 *
 * GPlates is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */

#include <cmath>
#include <limits>
#include <sstream>
#include <boost/foreach.hpp>
#include <boost/noncopyable.hpp>
#include <boost/shared_ptr.hpp>

#include "PyGreatCircleArc.h"

#include "PythonConverterUtils.h"
#include "PythonHashDefVisitor.h"
#include "PythonPickle.h"

#include "global/GPlatesAssert.h"
#include "global/python.h"

#include "maths/GreatCircleArc.h"
#include "maths/LatLonPoint.h"
#include "maths/MathsUtils.h"
#include "maths/PointOnSphere.h"
#include "maths/Real.h"
#include "maths/Rotation.h"
#include "maths/Vector3D.h"


namespace bp = boost::python;


double
GPlatesApi::get_minimum_tessellate_radians()
{
	// The tessellation of a great circle arc (see 'tessellate()' in "maths/GreatCircleArc.cc") counts
	// its segments in an 'int', as 1 + arc_length / threshold, and an arc is at most PI long.
	return GPlatesMaths::PI / (std::numeric_limits<int>::max)();
}


void
GPlatesApi::raise_value_error_if_invalid_tessellate_radians(
		const double &tessellate_radians)
{
	// Note: '!(x > 0)' also catches NaN.
	if (!(tessellate_radians > 0))
	{
		PyErr_SetString(PyExc_ValueError, "'tessellate_radians' should be positive");
		bp::throw_error_already_set();
	}

	if (tessellate_radians < get_minimum_tessellate_radians())
	{
		std::ostringstream error_message;
		error_message << "'tessellate_radians' should not be less than " << get_minimum_tessellate_radians();
		PyErr_SetString(PyExc_ValueError, error_message.str().c_str());
		bp::throw_error_already_set();
	}
}


namespace GPlatesApi
{
	boost::shared_ptr<GPlatesMaths::GreatCircleArc>
	great_circle_arc_create(
			// There are from-python converters from LatLonPoint and sequence(latitude,longitude) and
			// sequence(x,y,z) to PointOnSphere so they will also get matched by this...
			const GPlatesMaths::PointOnSphere &start_point,
			const GPlatesMaths::PointOnSphere &end_point)
	{
		return boost::shared_ptr<GPlatesMaths::GreatCircleArc>(
				new GPlatesMaths::GreatCircleArc(
						GPlatesMaths::GreatCircleArc::create(start_point, end_point)));
	}

	GPlatesMaths::Vector3D
	great_circle_arc_get_great_circle_normal(
			const GPlatesMaths::GreatCircleArc &great_circle_arc)
	{
		GPlatesGlobal::Assert<IndeterminateGreatCircleArcNormalException>(
				!great_circle_arc.is_zero_length(),
				GPLATES_ASSERTION_SOURCE);

		return GPlatesMaths::Vector3D(great_circle_arc.rotation_axis());
	}

	bp::tuple
	great_circle_arc_get_rotation_axis(
			const GPlatesMaths::GreatCircleArc &great_circle_arc)
	{
		const GPlatesMaths::UnitVector3D &axis = great_circle_arc.rotation_axis();

		return bp::make_tuple(axis.x(), axis.y(), axis.z());
	}

	bp::tuple
	great_circle_arc_get_rotation_axis_lat_lon(
			const GPlatesMaths::GreatCircleArc &great_circle_arc)
	{
		const GPlatesMaths::UnitVector3D &axis = great_circle_arc.rotation_axis();

		const GPlatesMaths::LatLonPoint axis_lat_lon =
				GPlatesMaths::make_lat_lon_point(GPlatesMaths::PointOnSphere(axis));

		return bp::make_tuple(axis_lat_lon.latitude(), axis_lat_lon.longitude());
	}

	GPlatesMaths::PointOnSphere
	great_circle_arc_get_arc_point(
			const GPlatesMaths::GreatCircleArc &great_circle_arc,
			const GPlatesMaths::Real &normalised_distance_from_start_point)
	{
		if (normalised_distance_from_start_point < 0 ||
			normalised_distance_from_start_point > 1)
		{
			// Raise the 'ValueError' python exception if outside range.
			PyErr_SetString(PyExc_ValueError, "Normalised distance should be in the range [0,1]");
			bp::throw_error_already_set();
		}

		return great_circle_arc.point_on_arc(normalised_distance_from_start_point);
	}

	GPlatesMaths::Vector3D
	great_circle_arc_get_arc_direction(
			const GPlatesMaths::GreatCircleArc &great_circle_arc,
			const GPlatesMaths::Real &normalised_distance_from_start_point)
	{
		if (normalised_distance_from_start_point < 0 ||
			normalised_distance_from_start_point > 1)
		{
			// Raise the 'ValueError' python exception if outside range.
			PyErr_SetString(PyExc_ValueError, "Normalised distance should be in the range [0,1]");
			bp::throw_error_already_set();
		}

		GPlatesGlobal::Assert<IndeterminateGreatCircleArcDirectionException>(
				!great_circle_arc.is_zero_length(),
				GPLATES_ASSERTION_SOURCE);

		return GPlatesMaths::Vector3D(great_circle_arc.direction_on_arc(normalised_distance_from_start_point));
	}

	bp::list
	great_circle_arc_to_tessellated(
			const GPlatesMaths::GreatCircleArc &great_circle_arc,
			const double &tessellate_radians)
	{
		raise_value_error_if_invalid_tessellate_radians(tessellate_radians);

		std::vector<GPlatesMaths::PointOnSphere> tessellation_points;
		tessellate(tessellation_points, great_circle_arc, tessellate_radians);

		bp::list tessellation_points_list;

		BOOST_FOREACH(const GPlatesMaths::PointOnSphere &tessellation_point, tessellation_points)
		{
			tessellation_points_list.append(tessellation_point);
		}

		return tessellation_points_list;
	}

	bp::object
	great_circle_arc_to_uniform_points(
			const GPlatesMaths::GreatCircleArc &great_circle_arc,
			const double &point_spacing_radians,
			const double &first_point_spacing_radians,
			bool return_segment_interpolations)
	{
		// Written '!(x > 0)' so that NaN is rejected too.
		if (!(point_spacing_radians > 0))
		{
			PyErr_SetString(PyExc_ValueError, "'point_spacing_radians' should be positive");
			bp::throw_error_already_set();
		}
		// Minus infinity would never advance to the first point (plus infinity just gives no points).
		if (std::isnan(first_point_spacing_radians) ||
			(std::isinf(first_point_spacing_radians) && first_point_spacing_radians < 0))
		{
			PyErr_SetString(PyExc_ValueError,
					"'first_point_spacing_radians' cannot be NaN or negative infinity");
			bp::throw_error_already_set();
		}

		// Whether to query the segment interpolation for each uniform point, or not.
		boost::optional<std::vector<double> &> segment_interpolations_ref;
		std::vector<double> segment_interpolations;
		if (return_segment_interpolations)
		{
			segment_interpolations_ref = segment_interpolations;
		}

		std::vector<GPlatesMaths::PointOnSphere> uniform_points;
		uniformly_spaced_points(
				uniform_points,
				great_circle_arc,
				point_spacing_radians,
				first_point_spacing_radians,
				segment_interpolations_ref);

		bp::list uniform_points_list;
		for (const auto &point : uniform_points)
		{
			uniform_points_list.append(point);
		}

		if (return_segment_interpolations)
		{
			// List of segment interpolations.
			// One for each uniform point.
			bp::list segment_interpolations_list;
			for (const auto &segment_interpolation : segment_interpolations)
			{
				segment_interpolations_list.append(segment_interpolation);
			}

			return bp::make_tuple(uniform_points_list, segment_interpolations_list);
		}

		return uniform_points_list;
	}
}

void
export_great_circle_arc()
{
	//
	// GreatCircleArc - docstrings in reStructuredText (see http://sphinx-doc.org/rest.html).
	//
	// GreatCircleArc is immutable (contains no mutable methods) hence we can copy it into python
	// wrapper objects without worrying that modifications from the C++ will not be visible to the
	// python side and vice versa.
	//
	bp::class_<
			GPlatesMaths::GreatCircleArc,
			// A pointer holder is required by 'bp::make_constructor'...
			boost::shared_ptr<GPlatesMaths::GreatCircleArc>
			// Since it's immutable it can be copied without worrying that a modification from the
			// C++ side will not be visible on the python side, or vice versa. It needs to be
			// copyable anyway so that boost-python can copy it into a shared holder pointer...
#if 0
			boost::noncopyable
#endif
			>(
					"GreatCircleArc",
					"A great-circle arc on the surface of the unit globe.\n"
					"\n"
					"Great circle arcs are equality (``==``, ``!=``) comparable (but not hashable "
					"- cannot be used as a key in a ``dict``).\n"
					"\n"
					"A *GreatCircleArc* can also be `pickled <https://docs.python.org/3/library/pickle.html>`_.\n"
					"\n"
					".. versionchanged:: 0.42\n"
					"   Added pickle support.\n",
					// We need this (even though "__init__" is defined) since
					// there is no publicly-accessible default constructor...
					bp::no_init)
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::great_circle_arc_create,
						bp::default_call_policies(),
						(bp::arg("start_point"), bp::arg("end_point"))),
				"__init__(start_point, end_point)\n"
				"  Create a great circle arc from two points.\n"
				"\n"
				"  :param start_point: the start point of the arc.\n"
				"  :type start_point: PointOnSphere, or LatLonPoint, or sequence (latitude,longitude) in degrees or (x,y,z)\n"
				"  :param end_point: the end point of the arc.\n"
				"  :type end_point: PointOnSphere, or LatLonPoint, or sequence (latitude,longitude) in degrees or (x,y,z)\n"
				"  :raises IndeterminateResultError: if points are antipodal (opposite each other)\n"
				"\n"
				"  | An arc is specified by a start-point and an end-point:\n"
				"  | If these two points are not antipodal, a unique great-circle arc (with angle-span less than PI radians) will be determined\n"
				"    between them. If they are antipodal then *IndeterminateResultError* will be raised. Note that an error is *not* raised if the\n"
				"    two points are coincident.\n"
				"\n"
				"  ::\n"
				"\n"
				"    great_circle_arc = pygplates.GreatCircleArc(start_point, end_point)\n")
		// Pickle support...
		//
		// Note: This adds an __init__ method accepting a single argument (of type 'bytes') that supports pickling.
		//       So we define this *after* (higher priority) the other __init__ methods in case one of them accepts a single argument
		//       of type bp::object (which, being more general, would otherwise obscure the __init__ that supports pickling).
		.def(GPlatesApi::PythonPickle::PickleDefVisitor<boost::shared_ptr<GPlatesMaths::GreatCircleArc>>())
		.def("get_start_point",
				&GPlatesMaths::GreatCircleArc::start_point,
				bp::return_value_policy<bp::copy_const_reference>(),
				"get_start_point()\n"
				"  Return the arc's start point geometry.\n"
				"\n"
				"  :rtype: PointOnSphere\n")
		.def("get_end_point",
				&GPlatesMaths::GreatCircleArc::end_point,
				bp::return_value_policy<bp::copy_const_reference>(),
				"get_end_point()\n"
				"  Return the arc's end point geometry.\n"
				"\n"
				"  :rtype: PointOnSphere\n")
		.def("is_zero_length",
				&GPlatesMaths::GreatCircleArc::is_zero_length,
				"is_zero_length()\n"
				"  Return whether this great circle arc is of zero length.\n"
				"\n"
				"  :rtype: bool\n"
				"\n"
				"  An arc is zero length if its start and end points are within about 1e-6 radians (6 metres on the Earth) of each other, so its\n"
				"  :meth:`arc length <get_arc_length>` need not be zero. (That is a little less than the 1.4e-6 radians within which two\n"
				"  :class:`points <PointOnSphere>` compare equal.)\n"
				"\n"
				"  If this arc is of zero length, it will not have a determinate rotation axis, normal or direction, and a call to\n"
				"  :meth:`get_rotation_axis`, :meth:`get_rotation_axis_lat_lon`, :meth:`get_great_circle_normal` or :meth:`get_arc_direction` will\n"
				"  raise an error.\n")
		.def("get_arc_length",
				&GPlatesMaths::GreatCircleArc::arc_length,
				bp::return_value_policy<bp::copy_const_reference>(),
				"get_arc_length()\n"
				"  Returns the arc length of this great circle arc (in radians).\n"
				"\n"
				"  :rtype: float\n"
				"\n"
				"  To convert to distance, multiply the result by the Earth radius (see :class:`Earth`).\n")
		.def("get_great_circle_normal",
				&GPlatesApi::great_circle_arc_get_great_circle_normal,
				"get_great_circle_normal()\n"
				"  Return the unit vector normal direction of the great circle this arc lies on.\n"
				"\n"
				"  :returns: the unit-length 3D vector\n"
				"  :rtype: Vector3D\n"
				"  :raises IndeterminateGreatCircleArcNormalError: if arc is zero length\n"
				"\n"
				"  ::\n"
				"\n"
				"    if not arc.is_zero_length():\n"
				"        normal = arc.get_great_circle_normal()\n"
				"\n"
				"  .. note:: This returns the same (x, y, z) result as :meth:`get_rotation_axis`, but in the form of a :class:`Vector3D` instead of\n"
				"     an (x, y, z) tuple.\n"
				"\n"
				"  .. note:: The normal to the great circle can be considered to be the tangential direction (to the Earth's surface) at any point\n"
				"     along the great circle arc that is most pointing away from (perpendicular to) the direction of the arc (from start point to\n"
				"     end point - see :meth:`get_arc_direction`).\n"
				"\n"
				"  The normal vector is the same direction as the :meth:`cross product<Vector3D.cross>` of the start point and the end point. In\n"
				"  fact it is equivalent to\n"
				"  ``pygplates.Vector3D(arc.get_start_point().to_xyz()).cross(arc.get_end_point().to_xyz()).to_normalised()``.\n"
				"\n"
				"  If the arc start and end points are the same (if :meth:`is_zero_length` is ``True``) then\n"
				"  *IndeterminateGreatCircleArcNormalError* is raised.\n"
				"\n"
				"  .. seealso:: :meth:`get_rotation_axis`\n")
		.def("get_rotation_axis",
				&GPlatesApi::great_circle_arc_get_rotation_axis,
				"get_rotation_axis()\n"
				"  Return the rotation axis of the arc as a 3D vector.\n"
				"\n"
				"  :returns: the unit-length 3D vector (x,y,z)\n"
				"  :rtype: tuple (float, float, float)\n"
				"  :raises IndeterminateArcRotationAxisError: if arc is zero length\n"
				"\n"
				"  ::\n"
				"\n"
				"    if not arc.is_zero_length():\n"
				"        axis_x, axis_y, axis_z = arc.get_rotation_axis()\n"
				"\n"
				"  .. note:: This returns the same (x, y, z) result as :meth:`get_great_circle_normal`, but in the form of an (x, y, z) tuple\n"
				"     instead of a :class:`Vector3D`.\n"
				"\n"
				"  The rotation axis is the unit-length 3D vector (x,y,z) returned in the tuple.\n"
				"\n"
				"  The rotation axis direction is such that it rotates the start point towards the end point along the arc (assuming a right-handed\n"
				"  coordinate system).\n"
				"\n"
				"  If the arc start and end points are the same (if :meth:`is_zero_length` is ``True``) then *IndeterminateArcRotationAxisError* is\n"
				"  raised.\n"
				"\n"
				"  .. seealso:: :meth:`get_great_circle_normal`\n")
		.def("get_rotation_axis_lat_lon",
				&GPlatesApi::great_circle_arc_get_rotation_axis_lat_lon,
				"get_rotation_axis_lat_lon()\n"
				"  Return the (latitude, longitude) equivalent of :meth:`get_rotation_axis`.\n"
				"\n"
				"  :returns: the axis as (latitude, longitude)\n"
				"  :rtype: tuple (float, float)\n"
				"  :raises IndeterminateArcRotationAxisError: if arc is zero length\n"
				"\n"
				"  ::\n"
				"\n"
				"    if not arc.is_zero_length():\n"
				"        axis_lat, axis_lon = arc.get_rotation_axis_lat_lon()\n"
				"\n"
				"  The rotation axis is the (latitude, longitude) returned in the tuple.\n"
				"\n"
				"  The rotation axis direction is such that it rotates the start point towards the end point along the arc (assuming a right-handed\n"
				"  coordinate system).\n"
				"\n"
				"  If the arc start and end points are the same (if :meth:`is_zero_length` is ``True``) then *IndeterminateArcRotationAxisError* is\n"
				"  raised.\n")
		.def("get_arc_point",
				&GPlatesApi::great_circle_arc_get_arc_point,
				(bp::arg("normalised_distance_from_start_point")),
				"get_arc_point(normalised_distance_from_start_point)\n"
				"  Return a point on this arc.\n"
				"\n"
				"  :param normalised_distance_from_start_point: distance from start point where zero is the start point, one is the end point and\n"
				"    between zero and one are points along the arc\n"
				"  :type normalised_distance_from_start_point: float\n"
				"  :rtype: PointOnSphere\n"
				"  :raises ValueError: if arc *normalised_distance_from_start_point* is not in the "
				"range [0,1]\n"
				"\n"
				"  The midpoint of an arc:\n"
				"  ::\n"
				"\n"
				"    arc_midpoint = arc.get_arc_point(0.5)\n"
				"\n"
				"  If *normalised_distance_from_start_point* is zero then the start point is returned. If *normalised_distance_from_start_point* is\n"
				"  one then the end point is returned. Values of *normalised_distance_from_start_point* between zero and one return points on the\n"
				"  arc. If *normalised_distance_from_start_point* is outside the range from zero to one then then *ValueError* is raised.\n")
		.def("get_arc_direction",
				&GPlatesApi::great_circle_arc_get_arc_direction,
				(bp::arg("normalised_distance_from_start_point")),
				"get_arc_direction(normalised_distance_from_start_point)\n"
				"  Return the direction along the arc at a point on the arc.\n"
				"\n"
				"  :param normalised_distance_from_start_point: distance from start point where zero is the start point, one is the end point and\n"
				"    between zero and one are points along the arc\n"
				"  :type normalised_distance_from_start_point: float\n"
				"  :returns: the unit-length 3D vector\n"
				"  :rtype: Vector3D\n"
				"  :raises ValueError: if arc *normalised_distance_from_start_point* is not in the "
				"range [0,1]\n"
				"  :raises IndeterminateGreatCircleArcDirectionError: if arc is zero length\n"
				"\n"
				"  The returned direction is tangential to the Earth's surface and is aligned with the direction of the great circle arc (in the\n"
				"  direction going from the start point towards the end point). This direction is perpendicular to the great circle normal\n"
				"  direction (see :meth:`get_great_circle_normal`).\n"
				"\n"
				"  The direction at the midpoint of an arc:\n"
				"  ::\n"
				"\n"
				"    if not arc.is_zero_length():\n"
				"        arc_midpoint_direction = arc.get_arc_direction(0.5)\n"
				"\n"
				"  If *normalised_distance_from_start_point* is zero then the direction at start point is returned. If\n"
				"  *normalised_distance_from_start_point* is one then the direction at end point is returned. Values of\n"
				"  *normalised_distance_from_start_point* between zero and one return directions at points on the arc. If\n"
				"  *normalised_distance_from_start_point* is outside the range from zero to one then then *ValueError* is raised.\n")
		.def("to_tessellated",
				&GPlatesApi::great_circle_arc_to_tessellated,
				(bp::arg("tessellate_radians")),
				"to_tessellated(tessellate_radians)\n"
				"  Returns a list of :class:`points<PointOnSphere>` tessellated from this great circle arc such that adjacent points are separated\n"
				"  by no more than *tessellate_radians* on the globe.\n"
				"\n"
				"  :param tessellate_radians: maximum tessellation angle (in radians)\n"
				"  :type tessellate_radians: float\n"
				"  :rtype: list of PointOnSphere\n"
				"  :raises ValueError: if *tessellate_radians* is negative, zero or NaN, or less than about 1.5e-9 (where the number of points\n"
				"    would no longer fit a 32-bit integer)\n"
				"\n"
				"  The number of points grows as *tessellate_radians* shrinks, without limit: 1e-6 gives about 175,000 points for every 10 degrees\n"
				"  of length.\n"
				"\n"
				"  .. note:: If this great circle arc subtends an angle less than *tessellate_radians* then only its\n"
				"     :meth:`start point <get_start_point>` and :meth:`end point <get_end_point>` are returned. For example, this applies to a\n"
				"     :meth:`zero length <is_zero_length>` arc. Otherwise tessellated points *within* this arc are *also* returned.\n"
				"\n"
				"  Tessellate a great circle arc to 2 degrees:\n"
				"  ::\n"
				"\n"
				"    tessellation_points = great_circle_arc.to_tessellated(math.radians(2))\n"
				"\n"
				"  .. note:: Since a *GreatCircleArc* is immutable it cannot be modified. Which is why a tessellated list of *PointOnSphere* is\n"
				"     returned.\n"
				"\n"
				"  .. seealso:: :meth:`to_uniform_points`\n")
		.def("to_uniform_points",
				&GPlatesApi::great_circle_arc_to_uniform_points,
				(bp::arg("point_spacing_radians"),
						bp::arg("first_point_spacing_radians") = 0.0,
						bp::arg("return_segment_interpolations") = false),
				"to_uniform_points(point_spacing_radians, [first_point_spacing_radians=0.0], [return_segment_interpolations=False])\n"
				"  Returns a sequence of points uniformly spaced along this great circle arc.\n"
				"\n"
				"  :param point_spacing_radians: spacing between points (in radians)\n"
				"  :type point_spacing_radians: float\n"
				"  :param first_point_spacing_radians: Spacing of first uniform point from this arc's start point (in radians). By default the\n"
				"    first uniform point *coincides* with this arc's start point. Ideally this is non-negative (but, for example, if it's slightly\n"
				"    negative then the first uniform point will be slightly off this arc near its start point but still on its great circle).\n"
				"  :type first_point_spacing_radians: float\n"
				"  :param return_segment_interpolations: whether to also return where on this arc each uniform point is - "
				"default is ``False``\n"
				"  :type return_segment_interpolations: bool\n"
				"  :returns: list of points, or (if *return_segment_interpolations* is ``True``) a 2-tuple containing a list of points and a list\n"
				"    of segment interpolations (where each uniform point is located, *on* this great circle arc, in the range [0,1], or below 0 for\n"
				"    a first point that a negative *first_point_spacing_radians* puts before the arc's start)\n"
				"  :rtype: list[PointOnSphere], or tuple[list[PointOnSphere], list[float]]\n"
				"  :raises ValueError: if *point_spacing_radians* is not positive (including NaN), or *first_point_spacing_radians* is NaN or\n"
				"    negative infinity\n"
				"\n"
				"  The number of points grows as *point_spacing_radians* shrinks, without limit: 1e-6 gives about 175,000 points for every 10\n"
				"  degrees of length.\n"
				"\n"
				"  .. note:: The distance (along the arc) between the last uniform point and the arc's end point can be less than\n"
				"     *point_spacing_radians* (since the length of the arc minus *first_point_spacing_radians* might not be an integer multiple of\n"
				"     *point_spacing_radians*).\n"
				"\n"
				"  .. note:: | If *first_point_spacing_radians* is greater than the :meth:`arc's length <get_arc_length>` then no uniform points\n"
				"              will be generated.\n"
				"            | And if the arc is :meth:`zero length <is_zero_length>` and *first_point_spacing_radians* is zero then a single\n"
				"              uniform point will be generated.\n"
				"\n"
				"  Create points uniformly spaced by 1 degree along a great circle arc starting 0.5 degrees from its start point:\n"
				"  ::\n"
				"\n"
				"    uniform_points = arc.to_uniform_points(\n"
				"        math.radians(1),\n"
				"        first_point_spacing_radians = math.radians(0.5))\n"
				"\n"
				"  Next, we extend the above example by associating an arc direction, tangential to the globe, at each uniform point:\n"
				"  ::\n"
				"\n"
				"    uniform_points, uniform_point_segment_interpolations = arc.to_uniform_points(\n"
				"        math.radians(1),\n"
				"        first_point_spacing_radians = math.radians(0.5),\n"
				"        return_segment_interpolations = True)\n"
				"\n"
				"    # We end up with a list of 3D direction vectors (with a list length equal to the number of uniform points).\n"
				"    uniform_point_arc_directions = [arc.get_arc_direction(segment_interpolation)\n"
				"        for segment_interpolation in uniform_point_segment_interpolations]\n"
				"\n"
				"  .. seealso:: :meth:`to_tessellated`\n"
				"\n"
				"  .. versionadded:: 0.47\n")
		// Due to the numerical tolerance in comparisons we cannot make hashable.
		// Make unhashable, with no *equality* comparison operators (we explicitly define them)...
		.def(GPlatesApi::NoHashDefVisitor(false, true))
		.def(bp::self == bp::self)
		.def(bp::self != bp::self)
	;

	// Enable boost::optional<GreatCircleArc> to be passed to and from python.
	GPlatesApi::PythonConverterUtils::register_optional_conversion<GPlatesMaths::GreatCircleArc>();
}
