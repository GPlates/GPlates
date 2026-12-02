/* $Id$ */

/**
 * \file 
 * $Revision$
 * $Date$
 * 
 * Copyright (C) 2015 The University of Sydney, Australia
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

#include <algorithm>
#include <limits>
#include <boost/noncopyable.hpp>
#include <boost/optional.hpp>

#include "PyGreatCircleArc.h"
#include "PythonConverterUtils.h"
#include "PythonHashDefVisitor.h"

#include "app-logic/GeometryUtils.h"

#include "global/AssertionFailureException.h"
#include "global/GPlatesAssert.h"
#include "global/python.h"

#include "maths/AngularExtent.h"
#include "maths/DateLineWrapper.h"
#include "maths/LatLonPoint.h"


namespace bp = boost::python;


namespace GPlatesApi
{
	bp::object
	date_line_wrapper_wrap(
			const GPlatesMaths::DateLineWrapper &date_line_wrapper,
			GPlatesMaths::GeometryOnSphere::non_null_ptr_to_const_type geometry,
			boost::optional<double> tessellate_degrees)
	{
		// Convert threshold from degrees to radians (if specified).
		boost::optional<GPlatesMaths::AngularExtent> tessellate;
		if (tessellate_degrees)
		{
			double tessellate_radians = GPlatesMaths::convert_deg_to_rad(tessellate_degrees.get());

			// The smallest threshold used: below this the number of tessellated segments wouldn't fit
			// the integer counting them, either for a great circle arc or (the larger limit) for the
			// 180 degree line along the dateline that wrapping can add. That count is one more than
			// '180 / threshold', so the divisor is one less than the largest unsigned integer.
			const double minimum_tessellate_radians = (std::max)(
					get_minimum_tessellate_radians(),
					180.0 / ((std::numeric_limits<unsigned int>::max)() - 1.0));

			// Not positive (including NaN) means no tessellation, as documented. This leaves 'tessellate'
			// as none rather than a zero threshold, which the DateLineWrapper would divide by.
			// Otherwise clamp to the range [minimum, PI].
			if (tessellate_radians > 0)
			{
				if (tessellate_radians < minimum_tessellate_radians)
				{
					tessellate_radians = minimum_tessellate_radians;
				}
				else if (tessellate_radians > GPlatesMaths::PI)
				{
					tessellate_radians = GPlatesMaths::PI;
				}

				tessellate = GPlatesMaths::AngularExtent::create_from_angle(tessellate_radians);
			}
		}

		const GPlatesMaths::GeometryType::Value geometry_type =
				GPlatesAppLogic::GeometryUtils::get_geometry_type(*geometry);
		switch (geometry_type)
		{
		case GPlatesMaths::GeometryType::POINT:
			{
				GPlatesMaths::PointGeometryOnSphere::non_null_ptr_to_const_type point =
						GPlatesUtils::dynamic_pointer_cast<const GPlatesMaths::PointGeometryOnSphere>(geometry);

				const GPlatesMaths::LatLonPoint lat_lon_point = date_line_wrapper.wrap_point(point->position());

				return bp::object(lat_lon_point);
			}
			break;

		case GPlatesMaths::GeometryType::MULTIPOINT:
			{
				GPlatesMaths::MultiPointOnSphere::non_null_ptr_to_const_type multi_point =
						GPlatesUtils::dynamic_pointer_cast<const GPlatesMaths::MultiPointOnSphere>(geometry);

				const GPlatesMaths::DateLineWrapper::LatLonMultiPoint lat_lon_multi_point =
						date_line_wrapper.wrap_multi_point(multi_point);

				return bp::object(lat_lon_multi_point);
			}
			break;

		case GPlatesMaths::GeometryType::POLYLINE:
			{
				GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type polyline =
						GPlatesUtils::dynamic_pointer_cast<const GPlatesMaths::PolylineOnSphere>(geometry);

				std::vector<GPlatesMaths::DateLineWrapper::LatLonPolyline> lat_lon_polylines;
				date_line_wrapper.wrap_polyline(polyline, lat_lon_polylines, tessellate);

				bp::list lat_lon_polyline_list;

				for (const GPlatesMaths::DateLineWrapper::LatLonPolyline &lat_lon_polyline : lat_lon_polylines)
				{
					lat_lon_polyline_list.append(lat_lon_polyline);
				}

				return lat_lon_polyline_list;
			}
			break;

		case GPlatesMaths::GeometryType::POLYGON:
			{
				GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon =
						GPlatesUtils::dynamic_pointer_cast<const GPlatesMaths::PolygonOnSphere>(geometry);

				std::vector<GPlatesMaths::DateLineWrapper::LatLonPolygon> lat_lon_polygons;
				date_line_wrapper.wrap_polygon(polygon, lat_lon_polygons, tessellate, true/*group_interior_with_exterior_rings*/);

				bp::list lat_lon_polygon_list;

				for (const GPlatesMaths::DateLineWrapper::LatLonPolygon &lat_lon_polygon : lat_lon_polygons)
				{
					lat_lon_polygon_list.append(lat_lon_polygon);
				}

				return lat_lon_polygon_list;
			}
			break;

		case GPlatesMaths::GeometryType::NONE:
		default:
			GPlatesGlobal::Assert<GPlatesGlobal::AssertionFailureException>(
					false,
					GPLATES_ASSERTION_SOURCE);
			break;
		}

		// Shouldn't be able to get here.
		return bp::object()/*Py_None*/;
	}

	bp::list
	date_line_wrapper_polygon_get_exterior_points(
			const GPlatesMaths::DateLineWrapper::LatLonPolygon &lat_lon_polygon)
	{
		bp::list exterior_point_list;

		for (const GPlatesMaths::LatLonPoint &exterior_point : lat_lon_polygon.get_exterior_ring_points())
		{
			exterior_point_list.append(exterior_point);
		}

		return exterior_point_list;
	}

	bp::list
	date_line_wrapper_polygon_get_is_original_exterior_point_flags(
			const GPlatesMaths::DateLineWrapper::LatLonPolygon &lat_lon_polygon)
	{
		bp::list is_original_exterior_point_flags_list;

		std::vector<GPlatesMaths::DateLineWrapper::LatLonPolygon::point_flags_type> exterior_ring_point_flags;
		lat_lon_polygon.get_exterior_ring_point_flags(exterior_ring_point_flags);

		for (const auto &exterior_ring_point_flag : exterior_ring_point_flags)
		{
			is_original_exterior_point_flags_list.append(
					exterior_ring_point_flag.test(GPlatesMaths::DateLineWrapper::LatLonPolygon::ORIGINAL_POINT));
		}

		return is_original_exterior_point_flags_list;
	}

	bp::list
	date_line_wrapper_polygon_get_interior_points(
			const GPlatesMaths::DateLineWrapper::LatLonPolygon &lat_lon_polygon,
			unsigned int interior_ring_index)
	{
		if (interior_ring_index >= lat_lon_polygon.get_num_interior_rings())
		{
			PyErr_SetString(PyExc_IndexError, "Interior ring index out of range");
			bp::throw_error_already_set();
		}

		bp::list interior_point_list;

		for (const GPlatesMaths::LatLonPoint &interior_point : lat_lon_polygon.get_interior_ring_points(interior_ring_index))
		{
			interior_point_list.append(interior_point);
		}

		return interior_point_list;
	}

	bp::list
	date_line_wrapper_polygon_get_is_original_interior_point_flags(
			const GPlatesMaths::DateLineWrapper::LatLonPolygon &lat_lon_polygon,
			unsigned int interior_ring_index)
	{
		if (interior_ring_index >= lat_lon_polygon.get_num_interior_rings())
		{
			PyErr_SetString(PyExc_IndexError, "Interior ring index out of range");
			bp::throw_error_already_set();
		}

		bp::list is_original_interior_point_flags_list;

		std::vector<GPlatesMaths::DateLineWrapper::LatLonPolygon::point_flags_type> interior_ring_point_flags;
		lat_lon_polygon.get_interior_ring_point_flags(interior_ring_point_flags, interior_ring_index);

		for (const auto &interior_ring_point_flag : interior_ring_point_flags)
		{
			is_original_interior_point_flags_list.append(
					interior_ring_point_flag.test(GPlatesMaths::DateLineWrapper::LatLonPolygon::ORIGINAL_POINT));
		}

		return is_original_interior_point_flags_list;
	}

	bp::list
	date_line_wrapper_polygon_get_points(
			const GPlatesMaths::DateLineWrapper::LatLonPolygon &lat_lon_polygon)
	{
		bp::list point_list;

		// Exterior ring.
		for (const GPlatesMaths::LatLonPoint &exterior_point : lat_lon_polygon.get_exterior_ring_points())
		{
			point_list.append(exterior_point);
		}

		// Interior rings.
		for (unsigned int interior_ring_index = 0;
			interior_ring_index < lat_lon_polygon.get_num_interior_rings();
			++interior_ring_index)
		{
			for (const GPlatesMaths::LatLonPoint &interior_point : lat_lon_polygon.get_interior_ring_points(interior_ring_index))
			{
				point_list.append(interior_point);
			}
		}

		return point_list;
	}

	bp::list
	date_line_wrapper_polygon_get_is_original_point_flags(
			const GPlatesMaths::DateLineWrapper::LatLonPolygon &lat_lon_polygon)
	{
		bp::list is_original_point_flags_list;

		// Exterior ring.
		std::vector<GPlatesMaths::DateLineWrapper::LatLonPolygon::point_flags_type> exterior_ring_point_flags;
		lat_lon_polygon.get_exterior_ring_point_flags(exterior_ring_point_flags);
		for (const auto &exterior_ring_point_flag : exterior_ring_point_flags)
		{
			is_original_point_flags_list.append(
					exterior_ring_point_flag.test(GPlatesMaths::DateLineWrapper::LatLonPolygon::ORIGINAL_POINT));
		}

		// Interior rings.
		for (unsigned int interior_ring_index = 0;
			interior_ring_index < lat_lon_polygon.get_num_interior_rings();
			++interior_ring_index)
		{
			std::vector<GPlatesMaths::DateLineWrapper::LatLonPolygon::point_flags_type> interior_ring_point_flags;
			lat_lon_polygon.get_interior_ring_point_flags(interior_ring_point_flags, interior_ring_index);

			for (const auto &interior_ring_point_flag : interior_ring_point_flags)
			{
				is_original_point_flags_list.append(
						interior_ring_point_flag.test(GPlatesMaths::DateLineWrapper::LatLonPolygon::ORIGINAL_POINT));
			}
		}

		return is_original_point_flags_list;
	}

	bp::list
	date_line_wrapper_polyline_get_points(
			const GPlatesMaths::DateLineWrapper::LatLonPolyline &lat_lon_polyline)
	{
		bp::list point_list;

		for (const GPlatesMaths::LatLonPoint &point : lat_lon_polyline.get_points())
		{
			point_list.append(point);
		}

		return point_list;
	}

	bp::list
	date_line_wrapper_polyline_get_is_original_point_flags(
			const GPlatesMaths::DateLineWrapper::LatLonPolyline &lat_lon_polyline)
	{
		bp::list is_original_point_flags_list;

		std::vector<GPlatesMaths::DateLineWrapper::LatLonPolyline::point_flags_type> point_flags;
		lat_lon_polyline.get_point_flags(point_flags);

		for (const auto &point_flag : point_flags)
		{
			is_original_point_flags_list.append(
					point_flag.test(GPlatesMaths::DateLineWrapper::LatLonPolyline::ORIGINAL_POINT));
		}

		return is_original_point_flags_list;
	}

	bp::list
	date_line_wrapper_multi_point_get_points(
			const GPlatesMaths::DateLineWrapper::LatLonMultiPoint &lat_lon_multi_point)
	{
		bp::list point_list;

		for (const GPlatesMaths::LatLonPoint &point : lat_lon_multi_point.get_points())
		{
			point_list.append(point);
		}

		return point_list;
	}
}

void
export_date_line_wrapper()
{
	//
	// DateLineWrapper - docstrings in reStructuredText (see http://sphinx-doc.org/rest.html).
	//
	bp::scope date_line_wrapper_class = bp::class_<
			GPlatesMaths::DateLineWrapper,
			GPlatesMaths::DateLineWrapper::non_null_ptr_type,
			boost::noncopyable>(
					"DateLineWrapper",
					"Wraps geometries to the dateline.\n"
					"\n"
					"The motivation for this class is to remove horizontal lines when polylines and polygons are displayed in 2D map projections.\n"
					"The horizontal lines occur when the longitude of two adjacent points change from approximately ``-180`` degrees to ``180``\n"
					"degrees (or vice versa) causing the line segment between the adjacent points to take the long path right across the map\n"
					"display instead of the short path.\n"
					"\n"
					"Date line wrapping avoids this by splitting a polyline/polygon into multiple "
					"polylines/polygons at the dateline.\n"
					"\n"
					".. seealso:: :ref:`pygplates_primer_date_line_wrapping` in the *Primer* documentation.\n",
					// We need this (even though "__init__" is defined) since
					// there is no publicly-accessible default constructor...
					bp::no_init)
		.def("__init__",
				bp::make_constructor(
						GPlatesMaths::DateLineWrapper::create,
						bp::default_call_policies(),
						(bp::arg("central_meridian") = 0)),
				"__init__([central_meridian=0])\n"
				"  Create a dateline wrapper with a central meridian (longitude).\n"
				"\n"
				"  :param central_meridian: Longitude of the central meridian. Defaults to zero.\n"
				"  :type central_meridian: float\n"
				"\n"
				"  If *central_meridian* is non-zero then the dateline is essentially shifted such that the longitudes of the wrapped points lie in\n"
				"  the range ``[central_meridian - 180, central_meridian + 180]``. If *central_meridian* is zero then the output range becomes\n"
				"  ``[-180, 180]``.\n"
				"\n"
				"  To enable wrapping to the ranges ``[-180, 180]`` and ``[-90, 270]``:\n"
				"  ::\n"
				"\n"
				"    date_line_wrapper = pygplates.DateLineWrapper()\n"
				"    date_line_wrapper_90 = pygplates.DateLineWrapper(90)\n"
				"\n"
				"  .. note:: If *central_meridian* is outside the range ``[-180, 180]`` then it will be wrapped  to be within that range (eg, -200\n"
				"     becomes 160). This ensures that the range of longitudes of wrapped points,\n"
				"     ``[central_meridian - 180, central_meridian + 180]``, will always be within the range ``[-360, 360]`` which is the valid\n"
				"     range for :class:`LatLonPoint`.\n")
		.def("wrap",
				&GPlatesApi::date_line_wrapper_wrap,
				(bp::arg("geometry"),
						bp::arg("tessellate_degrees") = boost::optional<double>()),
				"wrap(geometry, [tessellate_degrees])\n"
				"  Wrap a geometry to the range ``[central_meridian - 180, central_meridian + 180]``.\n"
				"\n"
				"  :param geometry: the geometry to wrap\n"
				"  :type geometry: GeometryOnSphere\n"
				"  :param tessellate_degrees: the tessellation threshold (in degrees) of a polyline or polygon (see below) - zero, negative or NaN\n"
				"    means no tessellation, and a positive threshold is clamped to the range [2.4e-6, 180]\n"
				"  :type tessellate_degrees: float, or None\n"
				"  :returns: the wrapped geometry, whose type depends on the type of *geometry* (see the table below)\n"
				// Note: The ', or' separators are required - 'list of A or list of B' parses as
				//       'list of (A or list of B)' in pygplates/stub/generate_stub.py.
				"  :rtype: LatLonPoint, or DateLineWrapper.LatLonMultiPoint, or list of DateLineWrapper.LatLonPolyline, or list of\n"
				"    DateLineWrapper.LatLonPolygon\n"
				"\n"
				"  =========================== ======================================================\n"
				"  *geometry*                  Returns\n"
				"  =========================== ======================================================\n"
				"  :class:`PointOnSphere`      a :class:`LatLonPoint`\n"
				"  :class:`MultiPointOnSphere` a :class:`DateLineWrapper.LatLonMultiPoint`\n"
				"  :class:`PolylineOnSphere`   a ``list`` of :class:`DateLineWrapper.LatLonPolyline`\n"
				"  :class:`PolygonOnSphere`    a ``list`` of :class:`DateLineWrapper.LatLonPolygon`\n"
				"  =========================== ======================================================\n"
				"\n"
				"  A polyline or polygon that crosses the dateline is cut there, so it can give more than one wrapped polyline or polygon. A point\n"
				"  or multi-point is never cut.\n"
				"  ::\n"
				"\n"
				"    date_line_wrapper = pygplates.DateLineWrapper(90.0)\n"
				"    \n"
				"    # Wrap a point to the range [-90, 270].\n"
				"    point = pygplates.PointOnSphere(...)\n"
				"    wrapped_point = date_line_wrapper.wrap(point)\n"
				"    wrapped_point_lat_lon = wrapped_point.get_latitude(), wrapped_point.get_longitude()\n"
				"    \n"
				"    # Wrap a multi-point to the range [-90, 270].\n"
				"    multi_point = pygplates.MultiPointOnSphere(...)\n"
				"    wrapped_multi_point = date_line_wrapper.wrap(multi_point)\n"
				"    for wrapped_point in wrapped_multi_point.get_points():\n"
				"      wrapped_point_lat_lon = wrapped_point.get_latitude(), wrapped_point.get_longitude()\n"
				"    \n"
				"    # Wrap a polyline to the range [-90, 270].\n"
				"    polyline = pygplates.PolylineOnSphere(...)\n"
				"    wrapped_polylines = date_line_wrapper.wrap(polyline)\n"
				"    for wrapped_polyline in wrapped_polylines:\n"
				"      for wrapped_point in wrapped_polyline.get_points():\n"
				"        wrapped_point_lat_lon = wrapped_point.get_latitude(), wrapped_point.get_longitude()\n"
				"    \n"
				"    # Wrap a polygon to the range [-90, 270].\n"
				"    polygon = pygplates.PolygonOnSphere(...)\n"
				"    wrapped_polygons = date_line_wrapper.wrap(polygon)\n"
				"    for wrapped_polygon in wrapped_polygons:\n"
				"      for wrapped_point in wrapped_polygon.get_points():\n"
				"        wrapped_point_lat_lon = wrapped_point.get_latitude(), wrapped_point.get_longitude()\n"
				"\n"
				"  The points of a wrapped polygon can also be taken one ring at a time:\n"
				"  ::\n"
				"\n"
				"    # Wrap a polygon to the range [-90, 270].\n"
				"    polygon = pygplates.PolygonOnSphere(...)\n"
				"    wrapped_polygons = date_line_wrapper.wrap(polygon)\n"
				"    for wrapped_polygon in wrapped_polygons:\n"
				"      for wrapped_point in wrapped_polygon.get_exterior_points():\n"
				"        wrapped_point_lat_lon = wrapped_point.get_latitude(), wrapped_point.get_longitude()\n"
				"      for interior_ring_index in range(wrapped_polygon.get_number_of_interior_rings()):\n"
				"        for wrapped_point in wrapped_polygon.get_interior_points(interior_ring_index):\n"
				"          wrapped_point_lat_lon = wrapped_point.get_latitude(), wrapped_point.get_longitude()\n"
				"\n"
				"  If *tessellate_degrees* is positive, each :class:`segment<GreatCircleArc>` of a polyline or polygon is also tessellated, so that\n"
				"  adjacent points are no more than *tessellate_degrees* apart on the globe (points and multi-points are not tessellated). The\n"
				"  number of points grows as *tessellate_degrees* shrinks, without limit: 1e-4 gives about 100,000 points for every 10 degrees of a\n"
				"  polyline.\n"
				"\n"
				"  Tessellation is useful whether or not a geometry crosses the dateline. A *great circle arc* segment is generally curved in a 2D\n"
				"  map projection, and tessellating keeps a polyline or polygon close to that curve (rather than a straight line between its\n"
				"  points). It is **especially** useful for wrapped *polygons* in a map projection whose boundary is curved (such as *Mollweide*):\n"
				"  without it, the side of a wrapped polygon that runs along the map boundary is a straight line instead of following the boundary.\n"
				"\n"
				"  Wrapping and tessellating a polyline and a polygon to a central meridian of 90 degrees:\n"
				"  ::\n"
				"\n"
				"    date_line_wrapper = pygplates.DateLineWrapper(90.0)\n"
				"    \n"
				"    # Wrap a polyline to the range [-90, 270], with points at most 2 degrees apart.\n"
				"    polyline = pygplates.PolylineOnSphere(...)\n"
				"    wrapped_and_tessellated_polylines = date_line_wrapper.wrap(polyline, 2.0)\n"
				"    ...\n"
				"    \n"
				"    # Wrap a polygon to the range [-90, 270], with points at most 2 degrees apart.\n"
				"    polygon = pygplates.PolygonOnSphere(...)\n"
				"    wrapped_and_tessellated_polygons = date_line_wrapper.wrap(polygon, 2.0)\n"
				"    ...\n"
				"\n"
				"  Wrapping and tessellating add points to a polyline or polygon. To tell its original points from the added ones (for example, to\n"
				"  draw a symbol at only the original points of a polyline on a 2D map), use\n"
				"  :meth:`DateLineWrapper.LatLonPolyline.get_is_original_point_flags` or\n"
				"  :meth:`DateLineWrapper.LatLonPolygon.get_is_original_point_flags`:\n"
				"  ::\n"
				"\n"
				"    date_line_wrapper = pygplates.DateLineWrapper()\n"
				"    \n"
				"    # Wrap a polyline, with points at most 2 degrees apart.\n"
				"    polyline = pygplates.PolylineOnSphere(...)\n"
				"    wrapped_polylines = date_line_wrapper.wrap(polyline, 2.0)\n"
				"    for wrapped_polyline in wrapped_polylines:\n"
				"      for wrapped_point, is_original_point in zip(\n"
				"          wrapped_polyline.get_points(), wrapped_polyline.get_is_original_point_flags()):\n"
				"        if is_original_point:\n"
				"          wrapped_point_lat, wrapped_point_lon = wrapped_point.to_lat_lon()\n"
				"\n"
				".. versionchanged:: 0.41\n"
				"   tessellation threshold is clamped to the range [0, 180] to avoid an exception.\n")
		// Make hash and comparisons based on C++ object identity (not python object identity)...
		.def(GPlatesApi::ObjectIdentityHashDefVisitor())
	;

	//
	// DateLineWrapper.LatLonPolygon - docstrings in reStructuredText (see http://sphinx-doc.org/rest.html).
	//
	// A nested class within python class DateLineWrapper (due to above 'bp::scope').
	bp::class_<GPlatesMaths::DateLineWrapper::LatLonPolygon>(
					"LatLonPolygon",
					"A polygon wrapped by :meth:`DateLineWrapper.wrap`, with its points in latitude and longitude.\n"
					"\n"
					"Wrapping a :class:`PolygonOnSphere` gives a ``list`` of these: one polygon, or more than one if the dateline cuts it. Their\n"
					"longitudes are in the range ``[central_meridian - 180, central_meridian + 180]``. A *LatLonPolygon* cannot be created\n"
					"directly.\n"
					"\n"
					"An interior ring that the dateline cuts becomes part of the exterior rings of the wrapped polygons. One that it doesn't cut is\n"
					"an interior ring of the wrapped polygon it is in.\n"
					"\n"
					".. note:: The first and last points of a ring (exterior or interior) are generally *not* the same, as in a\n"
					"   :class:`PolygonOnSphere`.\n"
					"\n"
					".. versionchanged:: 0.36\n"
					"   Added :meth:`get_points`, :meth:`get_is_original_point_flags`, :meth:`get_number_of_interior_rings`,\n"
					"   :meth:`get_interior_points` and :meth:`get_is_original_interior_point_flags`.\n",
					bp::no_init)
		.def("get_points",
				&GPlatesApi::date_line_wrapper_polygon_get_points,
				"get_points()\n"
				"  Returns the points of all the rings: the exterior ring, then each interior ring in order of "
				"its index.\n"
				"\n"
				"  :rtype: list of LatLonPoint\n")
		.def("get_is_original_point_flags",
				&GPlatesApi::date_line_wrapper_polygon_get_is_original_point_flags,
				"get_is_original_point_flags()\n"
				"  Returns whether each point of :meth:`get_points` is a point of the original polygon.\n"
				"\n"
				"  :returns: one flag for each point of :meth:`get_points` (the same length): ``True`` for a point of the original polygon,\n"
				"    ``False`` for a point added by wrapping or tessellation\n"
				"  :rtype: list of bool\n")
		.def("get_exterior_points",
				&GPlatesApi::date_line_wrapper_polygon_get_exterior_points,
				"get_exterior_points()\n"
				"  Returns the points of the exterior ring.\n"
				"\n"
				"  :rtype: list of LatLonPoint\n")
		.def("get_is_original_exterior_point_flags",
				&GPlatesApi::date_line_wrapper_polygon_get_is_original_exterior_point_flags,
				"get_is_original_exterior_point_flags()\n"
				"  Returns whether each point of :meth:`get_exterior_points` is a point of the original polygon.\n"
				"\n"
				"  :returns: one flag for each point of :meth:`get_exterior_points` (the same length): ``True`` for a point of the original\n"
				"    polygon, ``False`` for a point added by wrapping or tessellation\n"
				"  :rtype: list of bool\n")
		.def("get_number_of_interior_rings",
				&GPlatesMaths::DateLineWrapper::LatLonPolygon::get_num_interior_rings,
				"get_number_of_interior_rings()\n"
				"  Returns the number of interior rings.\n"
				"\n"
				"  :rtype: int\n")
		.def("get_interior_points",
				&GPlatesApi::date_line_wrapper_polygon_get_interior_points,
				(bp::arg("interior_ring_index")),
				"get_interior_points(interior_ring_index)\n"
				"  Returns the points of an interior ring.\n"
				"\n"
				"  :param interior_ring_index: the index of the interior ring\n"
				"  :type interior_ring_index: int\n"
				"  :rtype: list of LatLonPoint\n"
				"  :raises IndexError: if *interior_ring_index* is not less than :meth:`get_number_of_interior_rings`\n")
		.def("get_is_original_interior_point_flags",
				&GPlatesApi::date_line_wrapper_polygon_get_is_original_interior_point_flags,
				(bp::arg("interior_ring_index")),
				"get_is_original_interior_point_flags(interior_ring_index)\n"
				"  Returns whether each point of :meth:`get_interior_points` is a point of the original polygon.\n"
				"\n"
				"  :param interior_ring_index: the index of the interior ring\n"
				"  :type interior_ring_index: int\n"
				"  :returns: one flag for each point of ``get_interior_points(interior_ring_index)`` (the same length): ``True`` for a point of the\n"
				"    original polygon, ``False`` for a point added by wrapping or tessellation\n"
				"  :rtype: list of bool\n"
				"  :raises IndexError: if *interior_ring_index* is not less than :meth:`get_number_of_interior_rings`\n")
	;

	//
	// DateLineWrapper.LatLonPolyline - docstrings in reStructuredText (see http://sphinx-doc.org/rest.html).
	//
	// A nested class within python class DateLineWrapper (due to above 'bp::scope').
	bp::class_<GPlatesMaths::DateLineWrapper::LatLonPolyline>(
					"LatLonPolyline",
					"A polyline wrapped by :meth:`DateLineWrapper.wrap`, with its points in latitude and longitude.\n"
					"\n"
					"Wrapping a :class:`PolylineOnSphere` gives a ``list`` of these: one polyline, or more than one if the dateline cuts it. Their\n"
					"longitudes are in the range ``[central_meridian - 180, central_meridian + 180]``. A *LatLonPolyline* cannot be created\n"
					"directly.\n",
					bp::no_init)
		.def("get_points",
				&GPlatesApi::date_line_wrapper_polyline_get_points,
				"get_points()\n"
				"  Returns the points of this polyline.\n"
				"\n"
				"  :rtype: list of LatLonPoint\n")
		.def("get_is_original_point_flags",
				&GPlatesApi::date_line_wrapper_polyline_get_is_original_point_flags,
				"get_is_original_point_flags()\n"
				"  Returns whether each point of :meth:`get_points` is a point of the original polyline.\n"
				"\n"
				"  :returns: one flag for each point of :meth:`get_points` (the same length): ``True`` for a point of the original polyline,\n"
				"    ``False`` for a point added by wrapping or tessellation\n"
				"  :rtype: list of bool\n")
	;

	//
	// DateLineWrapper.LatLonMultiPoint - docstrings in reStructuredText (see http://sphinx-doc.org/rest.html).
	//
	// A nested class within python class DateLineWrapper (due to above 'bp::scope').
	bp::class_<GPlatesMaths::DateLineWrapper::LatLonMultiPoint>(
					"LatLonMultiPoint",
					"A multi-point wrapped by :meth:`DateLineWrapper.wrap`, with its points in latitude and longitude.\n"
					"\n"
					"Wrapping a :class:`MultiPointOnSphere` gives one of these, whose longitudes are in the range\n"
					"``[central_meridian - 180, central_meridian + 180]``. A *LatLonMultiPoint* cannot be created directly.\n",
					bp::no_init)
		.def("get_points",
				&GPlatesApi::date_line_wrapper_multi_point_get_points,
				"get_points()\n"
				"  Returns the points of this multi-point, one for each point of the original multi-point, in the same "
				"order.\n"
				"\n"
				"  :rtype: list of LatLonPoint\n")
	;

	// Register to/from Python conversions of non_null_intrusive_ptr<> including const/non-const and boost::optional.
	GPlatesApi::PythonConverterUtils::register_all_conversions_for_non_null_intrusive_ptr<GPlatesMaths::DateLineWrapper>();
}
