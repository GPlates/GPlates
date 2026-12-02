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

#include <algorithm>
#include <cmath>
#include <iterator>
#include <sstream>
#include <utility>
#include <vector>
#include <boost/cast.hpp>
#include <boost/foreach.hpp>
#include <boost/noncopyable.hpp>
#include <boost/optional.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/tuple/tuple.hpp>

#include "PyGeometriesOnSphere.h"
#include "PyGreatCircleArc.h"

#include "PythonConverterUtils.h"
#include "PythonExtractUtils.h"
#include "PythonHashDefVisitor.h"
#include "PythonPickle.h"

#include "app-logic/GeometryUtils.h"

#include "global/AssertionFailureException.h"
#include "global/CompilerWarnings.h"
#include "global/GPlatesAssert.h"
#include "global/python.h"
// This is not included by <boost/python.hpp>.
// Also we must include this after <boost/python.hpp> which means after "global/python.h".
#include <boost/python/slice.hpp>

#include "maths/AngularDistance.h"
#include "maths/AngularExtent.h"
#include "maths/GeometryDistance.h"
#include "maths/GeometryIntersect.h"
#include "maths/GeometryInterpolation.h"
#include "maths/GeometryOnSphere.h"
#include "maths/LatLonPoint.h"
#include "maths/MathsUtils.h"
#include "maths/MultiPointOnSphere.h"
#include "maths/PointOnSphere.h"
#include "maths/PolygonPartitioner.h"
#include "maths/PolygonOnSphere.h"
#include "maths/PolylineOnSphere.h"
#include "maths/UnitVector3D.h"
#include "maths/Vector3D.h"
#include "maths/ViolatedUnitVectorInvariantException.h"

#include "scribe/Scribe.h"

#include "utils/non_null_intrusive_ptr.h"


namespace bp = boost::python;


namespace GPlatesApi
{
	/**
	 * A from-python converter from a sequence of points or a GeometryOnSphere to a
	 * @a PointSequenceFunctionArgument.
	 */
	struct ConversionPointSequenceFunctionArgument :
			private boost::noncopyable
	{
		static
		void *
		convertible(
				PyObject *obj)
		{
			namespace bp = boost::python;

			if (PointSequenceFunctionArgument::is_convertible(
				bp::object(bp::handle<>(bp::borrowed(obj)))))
			{
				return obj;
			}

			return NULL;
		}

		static
		void
		construct(
				PyObject *obj,
				boost::python::converter::rvalue_from_python_stage1_data *data)
		{
			namespace bp = boost::python;

			void *const storage = reinterpret_cast<
					bp::converter::rvalue_from_python_storage<
							PointSequenceFunctionArgument> *>(
									data)->storage.bytes;

			new (storage) PointSequenceFunctionArgument(
					bp::object(bp::handle<>(bp::borrowed(obj))));

			data->convertible = storage;
		}
	};


	/**
	 * Registers converter from a sequence of points or a GeometryOnSphere to a @a PointSequenceFunctionArgument.
	 */
	void
	register_point_sequence_function_argument_conversion()
	{
		// Register function argument types variant.
		PythonConverterUtils::register_variant_conversion<
				PointSequenceFunctionArgument::function_argument_type>();

		// NOTE: We don't define a to-python conversion.

		// From python conversion.
		bp::converter::registry::push_back(
				&ConversionPointSequenceFunctionArgument::convertible,
				&ConversionPointSequenceFunctionArgument::construct,
				bp::type_id<PointSequenceFunctionArgument>());
	}
}


bool
GPlatesApi::PointSequenceFunctionArgument::is_convertible(
		bp::object python_function_argument)
{
	// Test all supported types (in function_argument_type) except the bp::object (since that's a sequence).
	if (bp::extract< GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere> >(python_function_argument).check() ||
		bp::extract< GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::MultiPointOnSphere> >(python_function_argument).check() ||
		bp::extract< GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolylineOnSphere> >(python_function_argument).check() ||
		bp::extract< GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolygonOnSphere> >(python_function_argument).check())
	{
		return true;
	}

	// Else it's a boost::python::object so we're expecting it to be a sequence of
	// points which requires further checking.
	return static_cast<bool>(
			PythonExtractUtils::check_sequence<GPlatesMaths::PointOnSphere>(python_function_argument));
}


GPlatesApi::PointSequenceFunctionArgument::PointSequenceFunctionArgument(
		bp::object python_function_argument) :
	d_points(
			initialise_points(
					bp::extract<function_argument_type>(python_function_argument)))
{
}


GPlatesApi::PointSequenceFunctionArgument::PointSequenceFunctionArgument(
		const function_argument_type &function_argument) :
	d_points(initialise_points(function_argument))
{
}


boost::shared_ptr<GPlatesApi::PointSequenceFunctionArgument::point_seq_type>
GPlatesApi::PointSequenceFunctionArgument::initialise_points(
		const function_argument_type &function_argument)
{
	if (const GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere> *point_function_argument =
		boost::get< GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere> >(&function_argument))
	{
		return boost::shared_ptr<point_seq_type>(new point_seq_type(1, (*point_function_argument)->position()));
	}
	else if (const GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::MultiPointOnSphere> *multi_point_function_argument =
		boost::get< GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::MultiPointOnSphere> >(&function_argument))
	{
		boost::shared_ptr<point_seq_type> points(new point_seq_type());
		GPlatesAppLogic::GeometryUtils::get_geometry_points(**multi_point_function_argument, *points);
		return points;
	}
	else if (const GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolylineOnSphere> *polyline_function_argument =
		boost::get< GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolylineOnSphere> >(&function_argument))
	{
		boost::shared_ptr<point_seq_type> points(new point_seq_type());
		GPlatesAppLogic::GeometryUtils::get_geometry_points(**polyline_function_argument, *points);
		return points;
	}
	else if (const GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolygonOnSphere> *polygon_function_argument =
		boost::get< GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolygonOnSphere> >(&function_argument))
	{
		boost::shared_ptr<point_seq_type> points(new point_seq_type());
		GPlatesAppLogic::GeometryUtils::get_geometry_points(**polygon_function_argument, *points);
		return points;
	}
	else
	{
		boost::shared_ptr<point_seq_type> points(new point_seq_type());

		const bp::object sequence = boost::get<bp::object>(function_argument);
		PythonExtractUtils::extract_sequence(*points, sequence);

		return points;
	}
}


namespace GPlatesApi
{
	/**
	 * Clone a geometry.
	 * 
	 * NOTE: This function is deprecated because a geometry is immutable and hence the Python user
	 *       can just share the same geometry object. In fact this function now just returns the
	 *       geometry object passed in without cloning it.
	 */
	GPlatesMaths::GeometryOnSphere::non_null_ptr_to_const_type
	geometry_on_sphere_clone_deprecated(
			const GPlatesMaths::GeometryOnSphere &geometry)
	{
		return geometry.get_non_null_pointer();
	}

	/**
	 * Calculate the (minimum) distance between two geometries.
	 */
	bp::object
	geometry_on_sphere_distance(
			const GPlatesMaths::GeometryOnSphere &geometry1,
			const GPlatesMaths::GeometryOnSphere &geometry2,
			boost::optional<GPlatesMaths::real_t> distance_threshold_radians,
			bool return_closest_positions,
			bool return_closest_indices,
			bool geometry1_is_solid,
			bool geometry2_is_solid)
	{
		// Specify the distance threshold if requested.
		boost::optional<const GPlatesMaths::AngularExtent &> minimum_distance_threshold;
		GPlatesMaths::AngularExtent threshold_storage = GPlatesMaths::AngularExtent::PI/*dummy value*/;
		if (distance_threshold_radians)
		{
			// A NaN threshold would otherwise be silently ignored (it compares as within any range,
			// and nothing compares as exceeding its NaN cosine).
			if (distance_threshold_radians->is_nan())
			{
				PyErr_SetString(PyExc_ValueError, "Distance threshold must not be NaN.");
				bp::throw_error_already_set();
			}

			// Clamp to the range [0, PI].
			if (distance_threshold_radians->is_precisely_less_than(0))
			{
				distance_threshold_radians.get() = 0;
			}
			else if (distance_threshold_radians->is_precisely_greater_than(GPlatesMaths::PI))
			{
				distance_threshold_radians.get() = GPlatesMaths::PI;
			}

			// The threshold given to GPlatesMaths::minimum_distance() is slightly larger than the
			// caller's, and the caller's threshold is applied exactly to the returned distance
			// (below).
			//
			// minimum_distance() compares cosines exactly, but the caller sees the distance in
			// radians: the cosine of a threshold in radians can differ from the cosine of the same
			// distance by a few ULPs, so a distance passed back as a threshold could be excluded by
			// itself. Also, a distance within epsilon of zero is returned as exactly 0.0 (below),
			// and must not exceed a threshold of 0.0.
			// The margin covers both (epsilon is 1e-12 on the cosine).
			const double generous_threshold_cosine =
					std::cos(distance_threshold_radians->dval()) - 2 * GPlatesMaths::EPSILON;
			threshold_storage = GPlatesMaths::AngularExtent::create_from_cosine(
					(generous_threshold_cosine < -1.0) ? -1.0 : generous_threshold_cosine);
			minimum_distance_threshold = threshold_storage;
		}

		// Reference closest points on each geometry if requested.
		boost::optional<
				boost::tuple<
						GPlatesMaths::UnitVector3D &/*geometry1*/,
						GPlatesMaths::UnitVector3D &/*geometry2*/>
						> closest_positions;
		GPlatesMaths::UnitVector3D closest_point1 = GPlatesMaths::UnitVector3D::xBasis()/*dummy value*/;
		GPlatesMaths::UnitVector3D closest_point2 = GPlatesMaths::UnitVector3D::xBasis()/*dummy value*/;
		if (return_closest_positions)
		{
			closest_positions = boost::make_tuple(boost::ref(closest_point1), boost::ref(closest_point2));
		}

		// Reference closest point or segment indices on each geometry if requested.
		boost::optional< boost::tuple<unsigned int &/*geometry1*/, unsigned int &/*geometry2*/> > closest_indices;
		unsigned int closest_index1 = 0/*dummy value*/;
		unsigned int closest_index2 = 0/*dummy value*/;
		if (return_closest_indices)
		{
			closest_indices = boost::make_tuple(boost::ref(closest_index1), boost::ref(closest_index2));
		}

		const boost::optional<GPlatesMaths::AngularDistance> angular_distance =
				GPlatesMaths::minimum_distance(
						geometry1,
						geometry2,
						geometry1_is_solid,
						geometry2_is_solid,
						minimum_distance_threshold,
						closest_positions,
						closest_indices);

		// If a threshold was requested and was exceeded then return Py_None.
		if (!angular_distance)
		{
			return bp::object()/*Py_None*/;
		}

		// The distance (in radians).
		//
		// NOTE: We clamp to zero if the angular distance is equal to zero within epsilon (a cosine
		// within 1e-12 of 1, about 1.4e-6 radians). Python code typically tests exactly for 0.0,
		// but geometries that touch (eg, share a vertex) can come out a tiny non-zero distance when
		// rounding hides the contact (the smallest non-zero distance from a cosine is about 1.5e-8
		// radians). Intersections, and geometries inside a solid polygon, are exactly zero already.
		// The clamp is user-visible (pyGPlates 1.0 had it).
		const GPlatesMaths::real_t distance =
				(angular_distance.get() != GPlatesMaths::AngularDistance::ZERO /*epsilon test*/)
				? angular_distance->calculate_angle()
				: 0.0;

		// Apply the caller's threshold exactly, to the distance the caller sees
		// (minimum_distance() was given a slightly larger threshold, above).
		if (distance_threshold_radians &&
			distance.is_precisely_greater_than(distance_threshold_radians->dval()))
		{
			return bp::object()/*Py_None*/;
		}

		//
		// If returning closest positions and/or closest indices then return a python tuple.
		//

		if (return_closest_positions)
		{
			if (return_closest_indices)
			{
				return bp::make_tuple(
								distance,
								GPlatesMaths::PointOnSphere(closest_point1),
								GPlatesMaths::PointOnSphere(closest_point2),
								closest_index1,
								closest_index2);
			}

			return bp::make_tuple(
							distance,
							GPlatesMaths::PointOnSphere(closest_point1),
							GPlatesMaths::PointOnSphere(closest_point2));
		}

		if (return_closest_indices)
		{
			return bp::make_tuple(
							distance,
							closest_index1,
							closest_index2);
		}

		// Just return the distance.
		return bp::object(distance);
	}
}

void
export_geometry_on_sphere()
{
	/*
	 * GeometryOnSphere - docstrings in reStructuredText (see http://sphinx-doc.org/rest.html).
	 *
	 * Base geometry-on-sphere wrapper class.
	 */
	bp::class_<
			GPlatesMaths::GeometryOnSphere,
			// This wrapped type is immutable so it's desireable to wrap it as a *const* object.
			// However boost-python currently does not compile when wrapping *const* objects
			// (eg, 'GeometryOnSphere::non_null_ptr_to_const_type') - see:
			//   https://svn.boost.org/trac/boost/ticket/857
			//   https://mail.python.org/pipermail/cplusplus-sig/2006-November/011354.html
			//
			// ...so the current solution for that is to wrap *non-const* objects (to keep boost-python happy)
			// and register python to/from converter that convert const to non-const and back again.
			GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::GeometryOnSphere>,
			boost::noncopyable>(
					"GeometryOnSphere",
					"The base class inherited by all derived classes representing geometries on the sphere.\n"
					"\n"
					"The list of derived geometry on sphere classes is:\n"
					"\n"
					"* :class:`PointOnSphere`\n"
					"* :class:`MultiPointOnSphere`\n"
					"* :class:`PolylineOnSphere`\n"
					"* :class:`PolygonOnSphere`\n"
					"\n"
					".. seealso:: :ref:`pygplates_primer_geometries` in the *Primer* documentation.\n",
					bp::no_init)
		.def("clone",
				&GPlatesApi::geometry_on_sphere_clone_deprecated,
				"clone()\n"
				"  Create a duplicate of this geometry (derived) instance.\n"
				"\n"
				"  :rtype: GeometryOnSphere\n"
				"\n"
				"  .. deprecated:: 0.30\n"
				"     Geometry is immutable so there's no need to clone (instead you can just share the geometry).\n")
		// Define the deprecated 'distance' overload first since we want it to have lowest priority
		// (later definitions get higher priority). It differs from the overload below only in its
		// argument names (the names it had as a static method), so it's chosen only when called
		// with those old keyword names.
		// Also exclude a docstring for it, since we don't want it documented anymore...
		.def("distance",
				&GPlatesApi::geometry_on_sphere_distance,
				(bp::arg("geometry1"), bp::arg("geometry2"),
						bp::arg("distance_threshold_radians") = boost::optional<GPlatesMaths::real_t>(),
						bp::arg("return_closest_positions") = false,
						bp::arg("return_closest_indices") = false,
						bp::arg("geometry1_is_solid") = false,
						bp::arg("geometry2_is_solid") = false))
		// Not a static method, so it can be called on a geometry
		// ('geometry.distance(other_geometry)') and also, as before, on the class
		// ('GeometryOnSphere.distance(geometry, other_geometry)').
		//
		// The geometry it's called on is named ('geometry'), although that name is undocumented.
		// That once also kept a call with the old keyword names, which reaches this overload first,
		// from crashing Boost.Python; 'UnnamedArgumentPatcher' (PyGPlatesModule.cc) now prevents
		// that crash for every function.
		.def("distance",
				&GPlatesApi::geometry_on_sphere_distance,
				(bp::arg("geometry"), bp::arg("other_geometry"),
						bp::arg("distance_threshold_radians") =
								boost::optional<GPlatesMaths::real_t>(),
						bp::arg("return_closest_positions") = false,
						bp::arg("return_closest_indices") = false,
						bp::arg("geometry_is_solid") = false,
						bp::arg("other_geometry_is_solid") = false),
				"distance(other_geometry, [distance_threshold_radians], "
				"[return_closest_positions=False], [return_closest_indices=False], "
				"[geometry_is_solid=False], [other_geometry_is_solid=False])\n"
				"  Returns the (minimum) distance between this geometry and another geometry "
				"(in radians).\n"
				"\n"
				"  :param other_geometry: the other geometry\n"
				"  :type other_geometry: GeometryOnSphere\n"
				"  :param distance_threshold_radians: optional distance threshold in radians - threshold is clamped to the range [0, PI] if\n"
				"    specified\n"
				"  :type distance_threshold_radians: float, or None\n"
				"  :param return_closest_positions: whether to also return the closest point on each "
				"geometry - default is ``False``\n"
				"  :type return_closest_positions: bool\n"
				"  :param return_closest_indices: whether to also return the index of the closest :class:`point<PointOnSphere>` (for multi-points)\n"
				"    or the index of the closest :class:`segment<GreatCircleArc>` (for polylines and polygons) - default is ``False``\n"
				"  :type return_closest_indices: bool\n"
				"  :param geometry_is_solid: whether the interior of this geometry is solid or not - this parameter is ignored if this geometry is\n"
				"    not a :class:`PolygonOnSphere` - default is ``False``\n"
				"  :type geometry_is_solid: bool\n"
				"  :param other_geometry_is_solid: whether the interior of *other_geometry* is solid or not - this parameter is ignored if\n"
				"    *other_geometry* is not a :class:`PolygonOnSphere` - default is ``False``\n"
				"  :type other_geometry_is_solid: bool\n"
				"  :returns: distance (in radians), or a tuple containing distance and the closest point on this geometry and on *other_geometry*\n"
				"    if *return_closest_positions* is ``True``, or a tuple containing distance and the indices of the closest\n"
				"    :class:`point<PointOnSphere>` (for multi-points) or :class:`segment<GreatCircleArc>` (for polylines and polygons) on this\n"
				"    geometry and on *other_geometry* if *return_closest_indices* is ``True``, or a tuple containing distance and the closest point\n"
				"    on each geometry and the indices of the closest :class:`point<PointOnSphere>` (for multi-points) or\n"
				"    :class:`segment<GreatCircleArc>` (for polylines and polygons) on each geometry if both *return_closest_positions* and\n"
				"    *return_closest_indices* are ``True``, or ``None`` if *distance_threshold_radians* is specified and exceeded\n"
				"  :rtype: float, or tuple[float, PointOnSphere, PointOnSphere], or tuple[float, int, int], or tuple[float, PointOnSphere,\n"
				"    PointOnSphere, int, int], or None\n"
				"  :raises ValueError: if *distance_threshold_radians* is NaN\n"
				"\n"
				"  The returned distance is the shortest path between this geometry and *other_geometry* along the surface of the sphere (great\n"
				"  circle arc path). To convert the distance from radians (distance on a unit radius sphere) to real distance you will need to\n"
				"  multiply it by the Earth's radius (see :class:`Earth`).\n"
				"\n"
				"  This geometry and *other_geometry* can each be any of the four geometry types (:class:`PointOnSphere`,\n"
				"  :class:`MultiPointOnSphere`, :class:`PolylineOnSphere` and :class:`PolygonOnSphere`) allowing all combinations of distance\n"
				"  calculations. For example:\n"
				"  ::\n"
				"\n"
				"    distance_radians = point.distance(other_point)\n"
				"    distance_radians = point.distance(polygon)\n"
				"    distance_radians = multi_point.distance(polyline)\n"
				"    distance_radians = polygon.distance(other_polygon)\n"
				"\n"
				"  This method can also be called on the :class:`GeometryOnSphere` class, passing this geometry as the first argument. So the\n"
				"  following two calls are equivalent:\n"
				"  ::\n"
				"\n"
				"    distance_radians = polyline.distance(polygon)\n"
				"    distance_radians = pygplates.GeometryOnSphere.distance(polyline, polygon)\n"
				"\n"
				"  If *distance_threshold_radians* is specified and the (minimum) distance between the two geometries exceeds this threshold then\n"
				"  ``None`` is returned.\n"
				"  ::\n"
				"\n"
				"    # Perform a region-of-interest query between two geometries to see if\n"
				"    # they are within 1 degree of each other.\n"
				"    #\n"
				"    # Note that we explicitly test against None because a distance of zero is "
				"equivalent to False.\n"
				"    if geometry.distance(other_geometry, math.radians(1)) is not None:\n"
				"        ...\n"
				"\n"
				"  Note that it is more efficient to specify a distance threshold parameter (as shown in the above example) than it is to\n"
				"  explicitly compare the returned distance to a threshold yourself. This is because internally each polyline/polygon geometry has\n"
				"  an inbuilt spatial tree that optimises distance queries.\n"
				"\n"
				"  The minimum distance between two geometries is zero (and hence does not exceed any "
				"distance threshold) **if**:\n"
				"\n"
				"  * both geometries are a polyline/polygon and they intersect each other, or\n"
				"  * *geometry_is_solid* is ``True`` and this geometry is a :class:`PolygonOnSphere` and *other_geometry* overlaps the interior of\n"
				"    the polygon (even if it doesn't intersect the polygon boundary) - similarly for *other_geometry_is_solid*. However note that\n"
				"    *geometry_is_solid* is ignored if this geometry is not a :class:`PolygonOnSphere` - similarly for *other_geometry_is_solid*,\n"
				"    or\n"
				"  * the two geometries are within about 1.4e-6 radians (9 metres on the Earth) of each other, the distance within which two\n"
				"    :class:`points <PointOnSphere>` compare equal.\n"
				"\n"
				"  If *return_closest_positions* is ``True`` then the closest point on each geometry is returned (unless the distance threshold is\n"
				"  exceeded, if specified). Note that for polygons the closest point is always on the polygon boundary regardless of whether the\n"
				"  polygon is solid or not (see *geometry_is_solid* and *other_geometry_is_solid*). Also note that the closest position on a\n"
				"  polyline/polygon can be anywhere along any of its :class:`segments<GreatCircleArc>`. In other words it's not the nearest vertex\n"
				"  of the polyline/polygon - it's the nearest point *on* the polyline/polygon itself. If both geometries are polyline/polygon and\n"
				"  they intersect then the intersection point is returned (same point for both geometries). If both geometries are polyline/polygon\n"
				"  and they intersect more than once then any intersection point can be returned (but the same point is returned for both\n"
				"  geometries). If one geometry is a solid :class:`PolygonOnSphere` and the other geometry is a :class:`MultiPointOnSphere` with\n"
				"  more than one of its points inside the interior of the polygon then the closest point in the multi-point could be any of those\n"
				"  inside points.\n"
				"  ::\n"
				"\n"
				"    distance_radians, closest_point_on_geometry, closest_point_on_other_geometry "
				"= \\\n"
				"        geometry.distance(other_geometry, return_closest_positions=True)\n"
				"\n"
				"  If *return_closest_indices* is ``True`` then the index of the closest :class:`point<PointOnSphere>` (for multi-points) or the\n"
				"  index of the closest :class:`segment<GreatCircleArc>` (for polylines and polygons) is returned (unless the threshold is\n"
				"  exceeded, if specified). Note that for :class:`point<PointOnSphere>` geometries the index will always be zero. The point indices\n"
				"  can be used to index directly into :class:`MultiPointOnSphere` and the segment indices can be used with\n"
				"  :meth:`PolylineOnSphere.get_segments` or :meth:`PolygonOnSphere.get_segments` as shown in the following example:\n"
				"  ::\n"
				"\n"
				"    distance_radians, closest_point_index_on_multipoint, closest_segment_index_on_polyline = \\\n"
				"        multipoint.distance(polyline, return_closest_indices=True)\n"
				"\n"
				"    closest_point_on_multipoint = multipoint[closest_point_index_on_multipoint]\n"
				"    closest_segment_on_polyline = polyline.get_segments()[closest_segment_index_on_polyline]\n"
				"    closest_segment_normal_vector = closest_segment_on_polyline.get_great_circle_normal()\n"
				"\n"
				"  If both *return_closest_positions* and *return_closest_indices* are ``True``:\n"
				"  ::\n"
				"\n"
				"    # Distance between a polyline and a solid polygon.\n"
				"    distance_radians, polyline_point, polygon_point, polyline_segment_index, polygon_segment_index = \\\n"
				"        polyline.distance(\n"
				"            polygon,\n"
				"            return_closest_positions=True,\n"
				"            return_closest_indices=True,\n"
				"            other_geometry_is_solid=True)\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_distances` in the *Primer* documentation.\n"
				"\n"
				".. versionchanged:: 0.41\n"
				"   distance threshold is clamped to the range [0, PI] to avoid an exception.\n"
				"\n"
				".. versionchanged:: 1.1\n"
				"   ``None`` is returned only if the distance that would be returned is greater than *distance_threshold_radians*, so a distance\n"
				"   equal to the threshold is returned (eg, PI for antipodal points with a threshold of PI, or zero for intersecting polylines and\n"
				"   polygons with a threshold of zero). A NaN threshold raises ``ValueError`` (it was ignored). The closest positions and indices\n"
				"   always belong to the same closest pair.\n"
				"\n"
				".. versionchanged:: 1.1\n"
				"   Can be called on a geometry (``geometry.distance(other_geometry)``), as well as on the :class:`GeometryOnSphere` class (it was\n"
				"   a static method). Renamed the arguments *geometry2*, *geometry1_is_solid* and *geometry2_is_solid* to *other_geometry*,\n"
				"   *geometry_is_solid* and *other_geometry_is_solid* (the old names, including *geometry1*, still work, but cannot be mixed with\n"
				"   the new names in the same call).\n")
	;

	// Register to/from Python conversions of non_null_intrusive_ptr<> including const/non-const and boost::optional.
	GPlatesApi::PythonConverterUtils::register_all_conversions_for_non_null_intrusive_ptr<GPlatesMaths::GeometryOnSphere>();

	// Register converter from a sequence of points or a GeometryOnSphere to a @a PointSequenceFunctionArgument.
	GPlatesApi::register_point_sequence_function_argument_conversion();
}


namespace GPlatesApi
{
	//
	// The following to/from Python conversions are handled:
	//
	// To Python    GPlatesMaths::PointGeometryOnSphere  GPlatesMaths::LatLonPoint  XYZOrLatLonSequence
	//     /\                      /\                               |                      |
	//     |                       |                                |                      |
	//     |                       ---------------------------------+-----------------------
	//     |      		                                            |
	//     \/                                                       \/
	// From Python                                     GPlatesMaths::PointOnSphere
	//

	/**
	 * Enables GPlatesMaths::PointOnSphere to be passed to and from python
	 * (as GPlatesMaths::PointGeometryOnSphere which is the HeldType, of bp::class_, of Python PointOnSphere).
	 *
	 * For more information on boost python to/from conversions, see:
	 *   http://misspent.wordpress.com/2009/09/27/how-to-write-boost-python-converters/
	 */
	struct ConversionPointOnSphereToFromPointGeometryOnSphere :
			private boost::noncopyable
	{
		explicit
		ConversionPointOnSphereToFromPointGeometryOnSphere()
		{
			// To python conversion.
			bp::to_python_converter<GPlatesMaths::PointOnSphere, Conversion>();

			// From python conversion.
			bp::converter::registry::push_back(
					&convertible,
					&construct,
					bp::type_id<GPlatesMaths::PointOnSphere>());
		}

		struct Conversion
		{
			static
			PyObject *
			convert(
					const GPlatesMaths::PointOnSphere &point_on_sphere)
			{
				// 'GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere>' is the
				// HeldType of the 'bp::class_' wrapper of GPlatesMaths::PointGeometryOnSphere, so
				// it will be used to complete the conversion to the final 'pygplates.PointOnSphere' object.
				// This is why the 'const' cast is used. We don't actually need it though - we could
				// return a *const* intrusive pointer because a to-python converter from 'const' to 'non-const'
				// intrusive pointer is also registered. But by returning 'non-const' we require one less conversion
				// so it's a little faster.
				GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere> point_geometry_on_sphere =
						GPlatesUtils::const_pointer_cast<GPlatesMaths::PointGeometryOnSphere>(
								point_on_sphere.get_point_geometry_on_sphere());

				return bp::incref(bp::object(point_geometry_on_sphere).ptr());
			};
		};

		static
		void *
		convertible(
				PyObject *obj)
		{
			return bp::extract<const GPlatesMaths::PointGeometryOnSphere &>(obj).check() ? obj : NULL;
		}

		static
		void
		construct(
				PyObject *obj,
				boost::python::converter::rvalue_from_python_stage1_data *data)
		{
			void *const storage = reinterpret_cast<
					bp::converter::rvalue_from_python_storage<GPlatesMaths::Real> *>(
							data)->storage.bytes;

			// Note: The extractor is kept as a named local (rather than a temporary) to avoid a
			// spurious '-Wdangling-reference' warning from GCC when binding the reference below.
			bp::extract<const GPlatesMaths::PointGeometryOnSphere &> extract_point_geometry_on_sphere(obj);
			const GPlatesMaths::PointGeometryOnSphere &point_geometry_on_sphere =
					extract_point_geometry_on_sphere;

			new (storage) GPlatesMaths::PointOnSphere(point_geometry_on_sphere.position());

			data->convertible = storage;
		}
	};


	/**
	 * Enables LatLonPoint to be passed from python (to a PointOnSphere).
	 *
	 * For more information on boost python to/from conversions, see:
	 *   http://misspent.wordpress.com/2009/09/27/how-to-write-boost-python-converters/
	 */
	struct ConversionPointOnSphereFromLatLonPoint :
			private boost::noncopyable
	{
		explicit
		ConversionPointOnSphereFromLatLonPoint()
		{
			namespace bp = boost::python;

			// From python conversion.
			bp::converter::registry::push_back(
					&convertible,
					&construct,
					bp::type_id<GPlatesMaths::PointOnSphere>());
		}

		static
		void *
		convertible(
				PyObject *obj)
		{
			namespace bp = boost::python;

			// PointOnSphere is created from a LatLonPoint.
			return bp::extract<GPlatesMaths::LatLonPoint>(obj).check() ? obj : NULL;
		}

		static
		void
		construct(
				PyObject *obj,
				boost::python::converter::rvalue_from_python_stage1_data *data)
		{
			namespace bp = boost::python;

			void *const storage = reinterpret_cast<
					bp::converter::rvalue_from_python_storage<GPlatesMaths::PointOnSphere> *>(
							data)->storage.bytes;

			new (storage) GPlatesMaths::PointOnSphere(
					make_point_on_sphere(bp::extract<GPlatesMaths::LatLonPoint>(obj)));

			data->convertible = storage;
		}
	};


	/**
	 * Throws 'ViolatedUnitVectorInvariantException' if any of @a x, @a y and @a z is NaN, as for
	 * any other (x,y,z) that is not of unit magnitude.
	 *
	 * 'UnitVector3D' checks the magnitude within a tolerance, and NaN compares as within any
	 * tolerance, so a NaN coordinate would otherwise silently give a point at (NaN, NaN, NaN).
	 * It is checked here, in the bindings, so that GPlates' own unit vectors (and their cost) are
	 * unchanged. (An infinite coordinate already fails the magnitude check, and a NaN latitude or
	 * longitude raises 'InvalidLatLonError'.)
	 *
	 * It's a C++ exception, not a Python 'ValueError', because
	 * 'PythonExtractUtils::extract_iterable' turns a Python error raised while converting an item
	 * into its caller's 'TypeError' (eg, for a NaN point in 'PolylineOnSphere(points)').
	 */
	void
	throw_if_nan_xyz(
			const double &x,
			const double &y,
			const double &z)
	{
		if (std::isnan(x) || std::isnan(y) || std::isnan(z))
		{
			throw GPlatesMaths::ViolatedUnitVectorInvariantException(
					GPLATES_ASSERTION_SOURCE,
					"Point (x,y,z) has a NaN coordinate, so it is not of unit magnitude");
		}
	}


	/**
	 * Enables a sequence, such as tuple or list, of (x,y,z) or (latitude,longitude) to be passed
	 * from python (to a PointOnSphere).
	 *
	 * For more information on boost python to/from conversions, see:
	 *   http://misspent.wordpress.com/2009/09/27/how-to-write-boost-python-converters/
	 */
	struct ConversionPointOnSphereFromXYZOrLatLonSequence :
			private boost::noncopyable
	{
		explicit
		ConversionPointOnSphereFromXYZOrLatLonSequence()
		{
			namespace bp = boost::python;

			// From python conversion.
			bp::converter::registry::push_back(
					&convertible,
					&construct,
					bp::type_id<GPlatesMaths::PointOnSphere>());
		}

		static
		void *
		convertible(
				PyObject *obj)
		{
			namespace bp = boost::python;

			bp::object py_obj = bp::object(bp::handle<>(bp::borrowed(obj)));

			// Is a sequence containing floats ?
			//
			// An iterator gives "not convertible" rather than raising, since a raise here would stop
			// Boost.Python's overload resolution (rather than trying the next overload).
			boost::optional<unsigned int> sequence_size = PythonExtractUtils::check_sequence<double>(
					py_obj,
					PythonExtractUtils::NOT_A_SEQUENCE_IF_ITERATOR);
			if (!sequence_size)
			{
				return NULL;
			}

			if (sequence_size.get() != 2 && // (lat,lon)
				sequence_size.get() != 3)   // (x,y,z)
			{
				return NULL;
			}

			return obj;
		}

		static
		void
		construct(
				PyObject *obj,
				boost::python::converter::rvalue_from_python_stage1_data *data)
		{
			namespace bp = boost::python;

			bp::object py_obj = bp::object(bp::handle<>(bp::borrowed(obj)));

			// Copy into a vector.
			std::vector<double> float_vector;
			PythonExtractUtils::extract_sequence(float_vector, py_obj);

			void *const storage = reinterpret_cast<
					bp::converter::rvalue_from_python_storage<GPlatesMaths::PointOnSphere> *>(
							data)->storage.bytes;

			if (float_vector.size() == 2)
			{
				// (lat,lon) sequence.
				new (storage) GPlatesMaths::PointOnSphere(
						make_point_on_sphere(
								GPlatesMaths::LatLonPoint(float_vector[0], float_vector[1])));
			}
			else
			{
				// Note that 'convertible' has checked for the correct size of the vector (size either 2 or 3).
				GPlatesGlobal::Assert<GPlatesGlobal::AssertionFailureException>(
						float_vector.size() == 3,
						GPLATES_ASSERTION_SOURCE);

				// (x,y,z) sequence.
				throw_if_nan_xyz(float_vector[0], float_vector[1], float_vector[2]);
				new (storage) GPlatesMaths::PointOnSphere(
						GPlatesMaths::UnitVector3D(float_vector[0], float_vector[1], float_vector[2]));
			}

			data->convertible = storage;
		}
	};


	// North and south poles.
	const GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere> point_on_sphere_north_pole =
			GPlatesUtils::const_pointer_cast<GPlatesMaths::PointGeometryOnSphere>(
					GPlatesMaths::PointGeometryOnSphere::create(
							// Note that we can't use 'GPlatesMaths::PointOnSphere::north_pole' here because
							// it might not yet be initialised when this static variable is initialised...
							GPlatesMaths::PointOnSphere(GPlatesMaths::UnitVector3D::zBasis())));
	const GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere> point_on_sphere_south_pole =
			GPlatesUtils::const_pointer_cast<GPlatesMaths::PointGeometryOnSphere>(
					GPlatesMaths::PointGeometryOnSphere::create(
							// Note that we can't use 'GPlatesMaths::PointOnSphere::south_pole' here because
							// it might not yet be initialised when this static variable is initialised...
							GPlatesMaths::PointOnSphere(-GPlatesMaths::UnitVector3D::zBasis())));


	// Convenience constructor to create from (x,y,z).
	//
	// We can't use bp::make_constructor with a function that returns a non-pointer, so instead we
	// return 'non_null_intrusive_ptr'.
	//
	// With boost 1.42 we get the following compile error...
	//   pointer_holder.hpp:145:66: error: invalid conversion from 'const void*' to 'void*'
	// ...if we return 'GPlatesMaths::PointGeometryOnSphere::non_null_ptr_to_const_type' and rely on
	// 'PythonConverterUtils::register_conversion_const_non_null_intrusive_ptr'
	// to convert for us - despite the fact that this conversion works successfully for python bindings
	// in other source files. It's possibly due to 'bp::make_constructor' which isn't used for
	// MultiPointOnSphere which has no problem with 'const'.
	//
	// So we avoid it by using returning a pointer to 'non-const' PointOnSphere.
	GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere>
	point_on_sphere_create_xyz(
			const GPlatesMaths::real_t &x,
			const GPlatesMaths::real_t &y,
			const GPlatesMaths::real_t &z,
			bool normalise)
	{
		if (normalise)
		{
			// A NaN or infinite coordinate normalises to NaN without an error.
			if (!std::isfinite(x.dval()) || !std::isfinite(y.dval()) || !std::isfinite(z.dval()))
			{
				PyErr_SetString(PyExc_ValueError, "Point (x,y,z) coordinates must be finite");
				bp::throw_error_already_set();
			}
		}
		else
		{
			throw_if_nan_xyz(x.dval(), y.dval(), z.dval());
		}

		return GPlatesUtils::const_pointer_cast<GPlatesMaths::PointGeometryOnSphere>(
				GPlatesMaths::PointGeometryOnSphere::create(
						GPlatesMaths::PointOnSphere(
								normalise
								? GPlatesMaths::Vector3D(x, y, z).get_normalisation()
								: GPlatesMaths::UnitVector3D(x, y, z))));
	}

	GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere>
	point_on_sphere_create_lat_lon(
			const GPlatesMaths::real_t &latitude,
			const GPlatesMaths::real_t &longitude)
	{
		return GPlatesUtils::const_pointer_cast<GPlatesMaths::PointGeometryOnSphere>(
				GPlatesMaths::PointGeometryOnSphere::create(
						GPlatesMaths::PointOnSphere(
								make_point_on_sphere(
										GPlatesMaths::LatLonPoint(latitude.dval(), longitude.dval())))));
	}

	GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere>
	point_on_sphere_create(
			bp::object point_object)
	{
		// There are from-python converters from LatLonPoint and sequence(latitude,longitude) and
		// sequence(x,y,z) so they will also get matched by this...
		bp::extract<GPlatesMaths::PointOnSphere> extract_point_on_sphere(point_object);
		if (extract_point_on_sphere.check())
		{
			return GPlatesUtils::const_pointer_cast<GPlatesMaths::PointGeometryOnSphere>(
					GPlatesMaths::PointGeometryOnSphere::create(
								extract_point_on_sphere()));
		}

		PyErr_SetString(PyExc_TypeError, "Expected PointOnSphere or LatLonPoint or "
				"sequence (latitude,longitude) or sequence (x,y,z)");
		bp::throw_error_already_set();

		// Shouldn't be able to get here.
		return GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere>(NULL);
	}

	GPlatesMaths::Real
	point_on_sphere_get_x(
			const GPlatesMaths::PointGeometryOnSphere &point_on_sphere)
	{
		return point_on_sphere.position().position_vector().x();
	}

	GPlatesMaths::Real
	point_on_sphere_get_y(
			const GPlatesMaths::PointGeometryOnSphere &point_on_sphere)
	{
		return point_on_sphere.position().position_vector().y();
	}

	GPlatesMaths::Real
	point_on_sphere_get_z(
			const GPlatesMaths::PointGeometryOnSphere &point_on_sphere)
	{
		return point_on_sphere.position().position_vector().z();
	}

	bp::tuple
	point_on_sphere_to_xyz(
			const GPlatesMaths::PointGeometryOnSphere &point_on_sphere)
	{
		const GPlatesMaths::UnitVector3D &position_vector = point_on_sphere.position().position_vector();

		return bp::make_tuple(position_vector.x(), position_vector.y(), position_vector.z());
	}

	GPlatesMaths::LatLonPoint
	point_on_sphere_to_lat_lon_point(
			const GPlatesMaths::PointGeometryOnSphere &point_on_sphere)
	{
		return GPlatesMaths::make_lat_lon_point(point_on_sphere.position());
	}

	bp::tuple
	point_on_sphere_to_lat_lon(
			const GPlatesMaths::PointGeometryOnSphere &point_on_sphere)
	{
		const GPlatesMaths::LatLonPoint lat_lon_point = make_lat_lon_point(point_on_sphere.position());

		return bp::make_tuple(lat_lon_point.latitude(), lat_lon_point.longitude());
	}

	GPlatesMaths::PointOnSphere
	point_on_sphere_get_centroid(
			const GPlatesMaths::PointGeometryOnSphere &point_on_sphere)
	{
		return point_on_sphere.position();
	}
}

void
export_point_on_sphere()
{
	//
	// PointOnSphere - docstrings in reStructuredText (see http://sphinx-doc.org/rest.html).
	//
	bp::class_<
			GPlatesMaths::PointGeometryOnSphere,
			// This wrapped type is immutable so it's desireable to wrap it as a *const* object.
			// However boost-python currently does not compile when wrapping *const* objects
			// (eg, 'GeometryOnSphere::non_null_ptr_to_const_type') - see:
			//   https://svn.boost.org/trac/boost/ticket/857
			//   https://mail.python.org/pipermail/cplusplus-sig/2006-November/011354.html
			//
			// ...so the current solution for that is to wrap *non-const* objects (to keep boost-python happy)
			// and register python to/from converter that convert const to non-const and back again.
			GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere>,
			bp::bases<GPlatesMaths::GeometryOnSphere>,
			boost::noncopyable
			>(
					"PointOnSphere",
					"Represents a point on the surface of the unit length sphere in 3D cartesian coordinates.\n"
					"\n"
					"Points are equality (``==``, ``!=``) comparable (but not hashable - cannot be used as a key in a ``dict``).\n"
					"Two points are equal if they are within about 1.4e-6 radians (9 metres on the Earth) of each other. That is wide\n"
					"enough for a point calculated in two different ways to equal itself, and it means that two different points\n"
					"closer than that are equal too. The same test decides whether a point is ``in`` a geometry, and whether two\n"
					"geometries are equal. To ask whether two points are close on any other scale, compare the\n"
					":meth:`distance <GeometryOnSphere.distance>` between them.\n"
					"\n"
					"A point compares equal only to another *PointOnSphere* (it compares unequal to a :class:`LatLonPoint` or a tuple,\n"
					"for example).\n"
					"\n"
					".. seealso:: :ref:`pygplates_primer_geometry_types` in the *Primer* documentation.\n"
					"\n"
					".. note:: Since a *PointOnSphere* is **immutable** it contains no operations or "
					"methods that modify its state.\n"
					"\n"
					"The North and South poles are available as class attributes, :attr:`north_pole` and :attr:`south_pole`.\n"
					"\n"
					"A *PointOnSphere* can also be `pickled <https://docs.python.org/3/library/pickle.html>`_.\n"
					"\n"
					".. versionchanged:: 0.42\n"
					"   Added pickle support.\n",
					// We need this (even though "__init__" is defined) since
					// there is no publicly-accessible default constructor...
					bp::no_init)
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::point_on_sphere_create,
						bp::default_call_policies(),
						(bp::arg("point"))),
				// General overloaded signature (must be in first overloaded 'def' - used by Sphinx)...
				"__init__(...)\n"
				"A *PointOnSphere* object can be constructed in more than one way...\n"
				"\n"
				// Specific overload signature...
				"__init__(point)\n"
				"  Create a *PointOnSphere* instance from a (x,y,z) or (latitude,longitude) point.\n"
				"\n"
				"  :param point: (x,y,z) point, or (latitude,longitude) point (in degrees)\n"
				"  :type point: PointOnSphere, or LatLonPoint, or sequence (latitude,longitude) in degrees or (x,y,z)\n"
				"  :raises InvalidLatLonError: if *latitude* or *longitude* is invalid\n"
				"  :raises ViolatedUnitVectorInvariantError: if (x,y,z) is not unit magnitude (including a NaN coordinate)\n"
				"\n"
				"  The following example shows a few different ways to use this method:\n"
				"  ::\n"
				"\n"
				"    point = pygplates.PointOnSphere((x,y,z))\n"
				"    point = pygplates.PointOnSphere([x,y,z])\n"
				"    point = pygplates.PointOnSphere(numpy.array([x,y,z]))\n"
				"    point = pygplates.PointOnSphere(pygplates.LatLonPoint(latitude,longitude))\n"
				"    point = pygplates.PointOnSphere((latitude,longitude))\n"
				"    point = pygplates.PointOnSphere([latitude,longitude])\n"
				"    point = pygplates.PointOnSphere(numpy.array([latitude,longitude]))\n"
				"    point = pygplates.PointOnSphere(pygplates.PointOnSphere(x,y,z))\n")
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::point_on_sphere_create_lat_lon,
						bp::default_call_policies(),
						(bp::arg("latitude"), bp::arg("longitude"))),
				// Specific overload signature...
				"__init__(latitude, longitude)\n"
				"  Create a *PointOnSphere* instance from a *latitude* and *longitude*.\n"
				"\n"
				"  :param latitude: the latitude (in degrees)\n"
				"  :type latitude: float\n"
				"  :param longitude: the longitude (in degrees)\n"
				"  :type longitude: float\n"
				"  :raises InvalidLatLonError: if *latitude* or *longitude* is invalid\n"
				"\n"
				"  .. note:: *latitude* must satisfy :meth:`LatLonPoint.is_valid_latitude` and *longitude* must satisfy\n"
				"     :meth:`LatLonPoint.is_valid_longitude`, otherwise *InvalidLatLonError* will be raised.\n"
				"\n"
				"  ::\n"
				"\n"
				"    point = pygplates.PointOnSphere(latitude, longitude)\n")
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::point_on_sphere_create_xyz,
						bp::default_call_policies(),
						(bp::arg("x"), bp::arg("y"), bp::arg("z"), bp::arg("normalise") = false)),
				// Specific overload signature...
				"__init__(x, y, z, [normalise=False])\n"
				"  Create a *PointOnSphere* instance from a 3D cartesian coordinate consisting of "
				"floating-point coordinates *x*, *y* and *z*.\n"
				"\n"
				"  :param x: the *x* component of the 3D unit vector\n"
				"  :type x: float\n"
				"  :param y: the *y* component of the 3D unit vector\n"
				"  :type y: float\n"
				"  :param z: the *z* component of the 3D unit vector\n"
				"  :type z: float\n"
				"  :param normalise: whether to normalise (to unit-length magnitude) the "
				"vector (x,y,z) - defaults to ``False``\n"
				"  :type normalise: bool\n"
				"  :raises ViolatedUnitVectorInvariantError: if *normalise* is ``False`` and the resulting vector does not have unit magnitude\n"
				"    (including a NaN coordinate)\n"
				"  :raises UnableToNormaliseZeroVectorError: if *normalise* is ``True`` and the vector (x,y,z)\n"
				"    :meth:`has zero magnitude<Vector3D.is_zero_magnitude>` (a magnitude of about 1e-6 or less)\n"
				"  :raises ValueError: if *normalise* is ``True`` and *x*, *y* or *z* is NaN or infinite\n"
				"\n"
				"  **NOTE:** If the length of the 3D vector (x,y,z) is not 1.0 then you should set *normalise* to ``True`` (to normalise the vector\n"
				"  components such that the 3D vector has unit magnitude). Otherwise if (x,y,z) is not unit magnitude then\n"
				"  *ViolatedUnitVectorInvariantError* is raised.\n"
				"  ::\n"
				"\n"
				"    # If you know that (x,y,z) has unit magnitude (is on the unit globe).\n"
				"    point = pygplates.PointOnSphere(x, y, z)\n"
				"\n"
				"    # If (x,y,z) might not be on the unit globe.\n"
				"    point = pygplates.PointOnSphere(x, y, z, normalise=True)\n")
		// Pickle support...
		//
		// Note: This adds an __init__ method accepting a single argument (of type 'bytes') that supports pickling.
		//       So we define this *after* (higher priority) the other __init__ methods in case one of them accepts a single argument
		//       of type bp::object (which, being more general, would otherwise obscure the __init__ that supports pickling).
		.def(GPlatesApi::PythonPickle::PickleDefVisitor<GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere>>())
		// Boost.Python can't document these (see *Class attributes* in docs/pygplates/README.md).
		// Static property 'pygplates.PointOnSphere.north_pole'...
		.def_readonly("north_pole", GPlatesApi::point_on_sphere_north_pole.get())
		// Static property 'pygplates.PointOnSphere.south_pole'...
		.def_readonly("south_pole", GPlatesApi::point_on_sphere_south_pole.get())
		.def("get_x",
				&GPlatesApi::point_on_sphere_get_x,
				"get_x()\n"
				"  Returns the *x* coordinate.\n"
				"\n"
				"  :rtype: float\n")
		.def("get_y",
				&GPlatesApi::point_on_sphere_get_y,
				"get_y()\n"
				"  Returns the *y* coordinate.\n"
				"\n"
				"  :rtype: float\n")
		.def("get_z",
				&GPlatesApi::point_on_sphere_get_z,
				"get_z()\n"
				"  Returns the *z* coordinate.\n"
				"\n"
				"  :rtype: float\n")
		.def("to_xyz",
				&GPlatesApi::point_on_sphere_to_xyz,
				"to_xyz()\n"
				"  Returns the cartesian coordinates as the tuple (x,y,z).\n"
				"\n"
				"  :rtype: tuple (float, float, float)\n"
				"\n"
				"  ::\n"
				"\n"
				"    x, y, z = point.to_xyz()\n"
				"\n"
				"  This is also useful for performing vector dot and cross products:\n"
				"  ::\n"
				"\n"
				"    dot_product = pygplates.Vector3D(point1.to_xyz()).dot(point2.to_xyz())\n"
				"    cross_product = pygplates.Vector3D(point1.to_xyz()).cross(point2.to_xyz())\n")
		.def("to_lat_lon_point",
				&GPlatesApi::point_on_sphere_to_lat_lon_point,
				"to_lat_lon_point()\n"
				"  Returns the (latitude,longitude) equivalent of this :class:`PointOnSphere`.\n"
				"\n"
				"  :rtype: LatLonPoint\n")
		.def("to_lat_lon",
				&GPlatesApi::point_on_sphere_to_lat_lon,
				"to_lat_lon()\n"
				"  Returns the tuple (latitude,longitude) in degrees.\n"
				"\n"
				"  :rtype: tuple (float, float)\n"
				"\n"
				"  ::\n"
				"\n"
				"    latitude, longitude = point.to_lat_lon()\n"
				"\n"
				"  This is similar to :meth:`LatLonPoint.to_lat_lon`.\n")
		.def("get_centroid",
				&GPlatesApi::point_on_sphere_get_centroid,
				"get_centroid()\n"
				"  Simply returns this point.\n"
				"\n"
				"  :rtype: PointOnSphere\n"
				"\n"
				"  .. note:: This method is only here so that ``get_centroid()`` can be called for all :class:`geometry types<GeometryOnSphere>`\n"
				"     (points, multi-points, polylines and polygons).\n"
				"\n"
				"  .. versionadded:: 0.36\n")
		// Due to the numerical tolerance in comparisons we cannot make hashable.
		// Make unhashable, with no *equality* comparison operators (we explicitly define them)...
		.def(GPlatesApi::NoHashDefVisitor(false, true))
		.def(bp::self == bp::self)
		.def(bp::self != bp::self)
		// Generate '__str__' from 'operator<<'...
		// Note: Seems we need to qualify with 'self_ns::' to avoid MSVC compile error.
		.def(bp::self_ns::str(bp::self))
	;

	// Register to/from Python conversions of non_null_intrusive_ptr<> including const/non-const and boost::optional.
	GPlatesApi::PythonConverterUtils::register_all_conversions_for_non_null_intrusive_ptr<GPlatesMaths::PointGeometryOnSphere>();

	// Registers a from-python converter from GPlatesMaths::PointGeometryOnSphere to GPlatesMaths::PointOnSphere and
	// a to-python converter from GPlatesMaths::PointOnSphere to GPlatesMaths::PointGeometryOnSphere.
	GPlatesApi::ConversionPointOnSphereToFromPointGeometryOnSphere();

	// Enable boost::optional<GPlatesMaths::PointOnSphere> to be passed to and from python.
	GPlatesApi::PythonConverterUtils::register_optional_conversion<GPlatesMaths::PointOnSphere>();

	// Registers the from-python converter from GPlatesMaths::LatLonPoint to GPlatesMaths::PointOnSphere.
	GPlatesApi::ConversionPointOnSphereFromLatLonPoint();

	// Registers the from-python converter from a (x,y,z) or (lat,lon) sequence to GPlatesMaths::PointOnSphere.
	GPlatesApi::ConversionPointOnSphereFromXYZOrLatLonSequence();
}


namespace GPlatesApi
{
	// Create a multi-point from a sequence of points.
	GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::MultiPointOnSphere>
	multi_point_on_sphere_create_from_points(
			bp::object points) // Any python sequence (eg, list, tuple).
	{
		// Copy into a vector.
		// Note: We can't pass the iterators directly to 'MultiPointOnSphere::create'
		// because they are *input* iterators (ie, one pass only) and 'MultiPointOnSphere' expects
		// forward iterators (it actually makes two passes over the points).
 		std::vector<GPlatesMaths::PointOnSphere> points_vector;
		PythonExtractUtils::extract_iterable(points_vector, points, "Expected an iterable of points");

		// With boost 1.42 we get the following compile error...
		//   pointer_holder.hpp:145:66: error: invalid conversion from 'const void*' to 'void*'
		// ...if we return 'GPlatesMaths::MultiPointOnSphere::non_null_ptr_to_const_type' and rely on
		// 'PythonConverterUtils::register_conversion_const_non_null_intrusive_ptr'
		// to convert for us - despite the fact that this conversion works successfully for python bindings
		// in other source files. It's likely due to 'bp::make_constructor'.
		//
		// So we avoid it by using returning a pointer to 'non-const' MultiPointOnSphere.
		return GPlatesUtils::const_pointer_cast<GPlatesMaths::MultiPointOnSphere>(
				GPlatesMaths::MultiPointOnSphere::create(
						points_vector.begin(),
						points_vector.end()));
	}

	// Create a MultiPointOnSphere from a GeometryOnSphere.
	GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::MultiPointOnSphere>
	multi_point_on_sphere_create_from_geometry(
			const GPlatesMaths::GeometryOnSphere &geometry)
	{
		// With boost 1.42 we get the following compile error...
		//   pointer_holder.hpp:145:66: error: invalid conversion from 'const void*' to 'void*'
		// ...if we return 'GPlatesMaths::MultiPointOnSphere::non_null_ptr_to_const_type' and rely on
		// 'PythonConverterUtils::register_conversion_const_non_null_intrusive_ptr'
		// to convert for us - despite the fact that this conversion works successfully for python bindings
		// in other source files. It's likely due to 'bp::make_constructor'.
		//
		// So we avoid it by returning a pointer to 'non-const' MultiPointOnSphere.
		return GPlatesUtils::const_pointer_cast<GPlatesMaths::MultiPointOnSphere>(
				GPlatesAppLogic::GeometryUtils::convert_geometry_to_multi_point(
						geometry,
						true/*include_polygon_interior_ring_points*/));
	}

	bool
	multi_point_on_sphere_contains_point(
			const GPlatesMaths::MultiPointOnSphere &multi_point_on_sphere,
			// There are from-python converters from LatLonPoint and sequence(latitude,longitude) and
			// sequence(x,y,z) to PointOnSphere so they will also get matched by this...
			const GPlatesMaths::PointOnSphere &point_on_sphere)
	{
		return std::find(
				multi_point_on_sphere.begin(),
				multi_point_on_sphere.end(),
				point_on_sphere)
						!= multi_point_on_sphere.end();
	}

	//
	// Support for "__getitem__".
	//
	boost::python::object
	multi_point_on_sphere_get_item(
			const GPlatesMaths::MultiPointOnSphere &multi_point_on_sphere,
			boost::python::object i)
	{
		namespace bp = boost::python;

		// Set if the index is a slice object.
		bp::extract<bp::slice> extract_slice(i);
		if (extract_slice.check())
		{
			bp::list slice_list;

			try
			{
				// Use boost::python::slice to manage index variations such as negative indices or
				// indices that are None.
				bp::slice slice = extract_slice();
				bp::slice::range<GPlatesMaths::MultiPointOnSphere::const_iterator> slice_range =
						slice.get_indicies(multi_point_on_sphere.begin(), multi_point_on_sphere.end());

				GPlatesMaths::MultiPointOnSphere::const_iterator iter = slice_range.start;
				for ( ; iter != slice_range.stop; std::advance(iter, slice_range.step))
				{
					slice_list.append(*iter);
				}
				slice_list.append(*iter);
			}
			catch (const std::invalid_argument &)
			{
				// Invalid slice - return empty list.
				return bp::list();
			}

			return slice_list;
		}

		// See if the index is an integer.
		bp::extract<long> extract_index(i);
		if (extract_index.check())
		{
			long index = extract_index();
			if (index < 0)
			{
				index += multi_point_on_sphere.number_of_points();
			}

			if (index >= boost::numeric_cast<long>(multi_point_on_sphere.number_of_points()) ||
				index < 0)
			{
				PyErr_SetString(PyExc_IndexError, "Index out of range");
				bp::throw_error_already_set();
			}

			GPlatesMaths::MultiPointOnSphere::const_iterator iter = multi_point_on_sphere.begin();
			std::advance(iter, index); // Should be fast since 'iter' is random access.
			const GPlatesMaths::PointOnSphere &point = *iter;

			return bp::object(point);
		}

		PyErr_SetString(PyExc_TypeError, "Invalid index type");
		bp::throw_error_already_set();

		return bp::object();
	}

	GPlatesMaths::PointOnSphere
	multi_point_on_sphere_get_centroid(
			const GPlatesMaths::MultiPointOnSphere &multi_point_on_sphere)
	{
		return GPlatesMaths::PointOnSphere(multi_point_on_sphere.get_centroid());
	}
}

void
export_multi_point_on_sphere()
{
	//
	// MultiPointOnSphere - docstrings in reStructuredText (see http://sphinx-doc.org/rest.html).
	//
	bp::class_<
			GPlatesMaths::MultiPointOnSphere,
			// This wrapped type is immutable so it's desireable to wrap it as a *const* object.
			// However boost-python currently does not compile when wrapping *const* objects
			// (eg, 'GeometryOnSphere::non_null_ptr_to_const_type') - see:
			//   https://svn.boost.org/trac/boost/ticket/857
			//   https://mail.python.org/pipermail/cplusplus-sig/2006-November/011354.html
			//
			// ...so the current solution for that is to wrap *non-const* objects (to keep boost-python happy)
			// and register python to/from converter that convert const to non-const and back again.
			GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::MultiPointOnSphere>,
			bp::bases<GPlatesMaths::GeometryOnSphere>,
			boost::noncopyable>(
					"MultiPointOnSphere",
					"Represents a multi-point (collection of points) on the surface of the unit length sphere. Multi-points are equality (``==``,\n"
					"``!=``) comparable (but not hashable - cannot be used as a key in a ``dict``). See :class:`PointOnSphere` for an overview of\n"
					"equality in the presence of limited floating-point precision.\n"
					"\n"
					"A multi-point instance is iterable over its points:\n"
					"::\n"
					"\n"
					"  multi_point = pygplates.MultiPointOnSphere(points)\n"
					"  for point in multi_point:\n"
					"      ...\n"
					"\n"
					"The following operations for accessing the points are supported:\n"
					"\n"
					"=========================== ==========================================================\n"
					"Operation                   Result\n"
					"=========================== ==========================================================\n"
					"``len(mp)``                 number of points in *mp*\n"
					"``for p in mp``             iterates over the points *p* of multi-point *mp*\n"
					"``p in mp``                 ``True`` if *p* is equal to a point in *mp*\n"
					"``p not in mp``             ``False`` if *p* is equal to a point in *mp*\n"
					"``mp[i]``                   the point of *mp* at index *i*\n"
					"``mp[i:j]``                 slice of *mp* from *i* to *j* (a ``list``)\n"
					"``mp[i:j:k]``               slice of *mp* from *i* to *j* with step *k* (a ``list``)\n"
					"=========================== ==========================================================\n"
					"\n"
					"In ``p in mp``, *p* can be a :class:`PointOnSphere`, a :class:`LatLonPoint`, or a (latitude,longitude) "
					"or (x,y,z) sequence.\n"
					"\n"
					".. note:: Since a *MultiPointOnSphere* is **immutable** it contains no operations or methods that modify its state (such as\n"
					"   adding or removing points).\n"
					"\n"
					"There are also methods that return the sequence of points as (latitude,longitude) values and (x,y,z) values contained in lists\n"
					"and numpy arrays (:meth:`GeometryOnSphere.to_lat_lon_list`, :meth:`GeometryOnSphere.to_lat_lon_array`,\n"
					":meth:`GeometryOnSphere.to_xyz_list` and :meth:`GeometryOnSphere.to_xyz_array`).\n"
					"\n"
					"A *MultiPointOnSphere* can also be `pickled <https://docs.python.org/3/library/pickle.html>`_.\n"
					"\n"
					".. versionchanged:: 0.42\n"
					"   Added pickle support.\n",
					// We need this (even though "__init__" is defined) since
					// there is no publicly-accessible default constructor...
					bp::no_init)
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::multi_point_on_sphere_create_from_points,
						bp::default_call_policies(),
						(bp::arg("points"))),
				// General overloaded signature (must be in first overloaded 'def' - used by Sphinx)...
				"__init__(...)\n"
				"A *MultiPointOnSphere* object can be constructed in more than one way...\n"
				"\n"
				// Specific overload signature...
				"__init__(points)\n"
				"  Create a multi-point from an iterable of (x,y,z) or (latitude,longitude) points.\n"
				"\n"
				"  :param points: An iterable of (x,y,z) points, or (latitude,longitude) points (in degrees).\n"
				"  :type points: iterable of PointOnSphere or LatLonPoint or sequence (latitude,longitude) in degrees or (x,y,z)\n"
				"  :raises InvalidLatLonError: if any *latitude* or *longitude* is invalid\n"
				"  :raises ViolatedUnitVectorInvariantError: if any (x,y,z) is not unit magnitude\n"
				"  :raises InsufficientPointsForMultiPointConstructionError: if *points* is empty\n"
				"\n"
				"  .. note:: *points* must contain at least one point, otherwise "
				"*InsufficientPointsForMultiPointConstructionError* will be raised.\n"
				"\n"
				"  The following example shows a few different ways to create a :class:`multi-point<MultiPointOnSphere>`:\n"
				"  ::\n"
				"\n"
				"    points = []\n"
				"    points.append(pygplates.PointOnSphere(...))\n"
				"    points.append(pygplates.PointOnSphere(...))\n"
				"    points.append(pygplates.PointOnSphere(...))\n"
				"    multi_point = pygplates.MultiPointOnSphere(points)\n"
				"    \n"
				"    points = []\n"
				"    points.append((lat1,lon1))\n"
				"    points.append((lat2,lon2))\n"
				"    points.append((lat3,lon3))\n"
				"    multi_point = pygplates.MultiPointOnSphere(points)\n"
				"    \n"
				"    points = []\n"
				"    points.append([x1,y1,z1])\n"
				"    points.append([x2,y2,z2])\n"
				"    points.append([x3,y3,z3])\n"
				"    multi_point = pygplates.MultiPointOnSphere(points)\n"
				"\n"
				"  If you have latitude/longitude values but they are not a sequence of tuples or if the latitude/longitude order is swapped then\n"
				"  the following examples demonstrate how you could restructure them:\n"
				"  ::\n"
				"\n"
				"    # Flat lat/lon array.\n"
				"    points = numpy.array([lat1, lon1, lat2, lon2, lat3, lon3])\n"
				"    multi_point = pygplates.MultiPointOnSphere(zip(points[::2],points[1::2]))\n"
				"    \n"
				"    # Flat lon/lat list (ie, different latitude/longitude order).\n"
				"    points = [lon1, lat1, lon2, lat2, lon3, lat3]\n"
				"    multi_point = pygplates.MultiPointOnSphere(zip(points[1::2],points[::2]))\n"
				"    \n"
				"    # Separate lat/lon arrays.\n"
				"    lats = numpy.array([lat1, lat2, lat3])\n"
				"    lons = numpy.array([lon1, lon2, lon3])\n"
				"    multi_point = pygplates.MultiPointOnSphere(zip(lats,lons))\n"
				"    \n"
				"    # Lon/lat list of tuples (ie, different latitude/longitude order).\n"
				"    points = [(lon1, lat1), (lon2, lat2), (lon3, lat3)]\n"
				"    multi_point = pygplates.MultiPointOnSphere([(lat,lon) for lon, lat in points])\n")
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::multi_point_on_sphere_create_from_geometry,
						bp::default_call_policies(),
						(bp::arg("geometry"))),
				// Specific overload signature...
				"__init__(geometry)\n"
				"  Create a multipoint from a :class:`GeometryOnSphere`.\n"
				"\n"
				"  :param geometry: The point, multi-point, polyline or polygon geometry to convert from.\n"
				"  :type geometry: GeometryOnSphere\n"
				"\n"
				"  To create a MultiPointOnSphere from any geometry type:\n"
				"  ::\n"
				"\n"
				"    multipoint = pygplates.MultiPointOnSphere(geometry)\n"
				"\n"
				"  .. note:: If *geometry* is a polygon then points from both its exterior and "
				"interior rings are added to the multipoint.\n")
		// Pickle support...
		//
		// Note: This adds an __init__ method accepting a single argument (of type 'bytes') that supports pickling.
		//       So we define this *after* (higher priority) the other __init__ methods in case one of them accepts a single argument
		//       of type bp::object (which, being more general, would otherwise obscure the __init__ that supports pickling).
		.def(GPlatesApi::PythonPickle::PickleDefVisitor<GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::MultiPointOnSphere>>())
		.def("get_centroid",
				&GPlatesApi::multi_point_on_sphere_get_centroid,
				"get_centroid()\n"
				"  Returns the centroid of this multi-point.\n"
				"\n"
				"  :rtype: PointOnSphere\n"
				"\n"
				"  The centroid is calculated as the sum of the points of the multi-point with the result normalized to a vector of unit length. If\n"
				"  the points sum to zero (for example, two antipodal points) then the first point is returned.\n")
		.def("__iter__", bp::iterator<const GPlatesMaths::MultiPointOnSphere>())
		.def("__len__", &GPlatesMaths::MultiPointOnSphere::number_of_points)
		.def("__contains__", &GPlatesApi::multi_point_on_sphere_contains_point)
		.def("__getitem__", &GPlatesApi::multi_point_on_sphere_get_item)
		// Due to the numerical tolerance in comparisons we cannot make hashable.
		// Make unhashable, with no *equality* comparison operators (we explicitly define them)...
		.def(GPlatesApi::NoHashDefVisitor(false, true))
		.def(bp::self == bp::self)
		.def(bp::self != bp::self)
	;

	// Register to/from Python conversions of non_null_intrusive_ptr<> including const/non-const and boost::optional.
	GPlatesApi::PythonConverterUtils::register_all_conversions_for_non_null_intrusive_ptr<GPlatesMaths::MultiPointOnSphere>();
}


namespace GPlatesApi
{
	//
	// Function to support "__getitem__" for a view into the internal points/arcs of a PolylineOnSphere/PolygonOnSphere.
	//
	template <typename ItemIteratorType>
	boost::python::object
	poly_geometry_view_get_item(
			boost::python::object i,
			ItemIteratorType item_begin,
			ItemIteratorType item_end,
			unsigned int number_of_items)
	{
		namespace bp = boost::python;

		// Set if the index is a slice object.
		bp::extract<bp::slice> extract_slice(i);
		if (extract_slice.check())
		{
			bp::list slice_list;

			try
			{
				// Use boost::python::slice to manage index variations such as negative indices or
				// indices that are None.
				bp::slice slice = extract_slice();
				bp::slice::range<ItemIteratorType> slice_range = slice.get_indicies(item_begin, item_end);

				ItemIteratorType iter = slice_range.start;
				for ( ; iter != slice_range.stop; std::advance(iter, slice_range.step))
				{
					slice_list.append(*iter);
				}
				slice_list.append(*iter);
			}
			catch (const std::invalid_argument &)
			{
				// Invalid slice - return empty list.
				return bp::list();
			}

			return slice_list;
		}

		// See if the index is an integer.
		bp::extract<long> extract_index(i);
		if (extract_index.check())
		{
			long index = extract_index();
			if (index < 0)
			{
				index += number_of_items;
			}

			if (index >= boost::numeric_cast<long>(number_of_items) ||
				index < 0)
			{
				PyErr_SetString(PyExc_IndexError, "Index out of range");
				bp::throw_error_already_set();
			}

			ItemIteratorType iter = item_begin;
			std::advance(iter, index); // Should be fast since 'iter' is random access.

			return bp::object(*iter);
		}

		PyErr_SetString(PyExc_TypeError, "Invalid index type");
		bp::throw_error_already_set();

		return bp::object();
	}


	/**
	 * 'transcribe_construct_data()' helper function for views of PolylineOnSphere/PolygonOnSphere.
	 */
	template <
			class PolyGeometryViewType,
			class PolyGeometryType,
			PolyGeometryType (PolyGeometryViewType::*poly_geometry)>
	GPlatesScribe::TranscribeResult
	poly_geometry_view_transcribe_construct_data(
			GPlatesScribe::Scribe &scribe,
			GPlatesScribe::ConstructObject<PolyGeometryViewType> &poly_geometry_view)
	{
		if (scribe.is_saving())
		{
			scribe.save(TRANSCRIBE_SOURCE, poly_geometry_view.get_object().*poly_geometry, "poly_geometry");
		}
		else // loading
		{
			GPlatesScribe::LoadRef<PolyGeometryType> poly_geometry_ =
					scribe.load<PolyGeometryType>(TRANSCRIBE_SOURCE, "poly_geometry");
			if (!poly_geometry_.is_valid())
			{
				return scribe.get_transcribe_result();
			}

			poly_geometry_view.construct_object(poly_geometry_);
		}

		return GPlatesScribe::TRANSCRIBE_SUCCESS;
	}

	/**
	 * 'transcribe()' helper function for views of PolylineOnSphere/PolygonOnSphere.
	 */
	template <
			class PolyGeometryViewType,
			class PolyGeometryType,
			PolyGeometryType (PolyGeometryViewType::*poly_geometry)>
	GPlatesScribe::TranscribeResult
	poly_geometry_view_transcribe(
			GPlatesScribe::Scribe &scribe,
			bool transcribed_construct_data,
			PolyGeometryViewType &poly_geometry_view)
	{
		if (!transcribed_construct_data)
		{
			if (!scribe.transcribe(TRANSCRIBE_SOURCE, poly_geometry_view.*poly_geometry, "poly_geometry"))
			{
				return scribe.get_transcribe_result();
			}
		}

		return GPlatesScribe::TRANSCRIBE_SUCCESS;
	}
}


namespace GPlatesApi
{
	// Create a PolylineOnSphere from a sequence of points.
	GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolylineOnSphere>
	polyline_on_sphere_create_from_points(
			bp::object points) // Any python sequence (eg, list, tuple).
	{
		// Copy into a vector.
		// Note: We can't pass the iterators directly to 'PolylineOnSphere::create' because they
		// are *input* iterators (ie, one pass only) and 'PolylineOnSphere' expects forward iterators
		// (they actually make two passes over the points).
 		std::vector<GPlatesMaths::PointOnSphere> points_vector;
		PythonExtractUtils::extract_iterable(points_vector, points, "Expected an iterable of points");

		// With boost 1.42 we get the following compile error...
		//   pointer_holder.hpp:145:66: error: invalid conversion from 'const void*' to 'void*'
		// ...if we return 'PolylineOnSphere::non_null_ptr_to_const_type' and rely on
		// 'PythonConverterUtils::register_conversion_const_non_null_intrusive_ptr'
		// to convert for us - despite the fact that this conversion works successfully for python bindings
		// in other source files. It's likely due to 'bp::make_constructor'.
		//
		// So we avoid it by using returning a pointer to 'non-const' PolylineOnSphere.
		return GPlatesUtils::const_pointer_cast<GPlatesMaths::PolylineOnSphere>(
				GPlatesMaths::PolylineOnSphere::create(points_vector.begin(), points_vector.end()));
	}

	// Create a PolylineOnSphere from a GeometryOnSphere.
	GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolylineOnSphere>
	polyline_on_sphere_create_from_geometry(
			const GPlatesMaths::GeometryOnSphere &geometry,
			bool allow_one_point)
	{
		boost::optional<GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type> polyline =
				GPlatesAppLogic::GeometryUtils::convert_geometry_to_polyline(
						geometry,
						// When false then only polygon exterior ring is converted to a polyline (interior rings are ignored).
						// We don't set to true since none is returned and the next step would assume geometry has less than two points...
						false/*exclude_polygons_with_interior_rings*/);
		if (!polyline)
		{
			// There were less than two points.
			// 
			// Retrieve the point.
			std::vector<GPlatesMaths::PointOnSphere> geometry_points;
			GPlatesAppLogic::GeometryUtils::get_geometry_points(geometry, geometry_points);

			// There should be a single point.
			GPlatesGlobal::Assert<GPlatesGlobal::AssertionFailureException>(
					!geometry_points.empty(),
					GPLATES_ASSERTION_SOURCE);

			// Duplicate the point if caller allows one point, otherwise let
			// 'PolylineOnSphere::create()' throw InvalidPointsForPolylineConstructionError.
			if (allow_one_point)
			{
				geometry_points.push_back(geometry_points.back());
			}

			// Note that this raises an exception (converted to Python) if 'allow_one_point'
			// is false - because there is only one point.
			polyline = GPlatesMaths::PolylineOnSphere::create(geometry_points);
		}

		// With boost 1.42 we get the following compile error...
		//   pointer_holder.hpp:145:66: error: invalid conversion from 'const void*' to 'void*'
		// ...if we return 'GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type' and rely on
		// 'PythonConverterUtils::register_conversion_const_non_null_intrusive_ptr'
		// to convert for us - despite the fact that this conversion works successfully for python bindings
		// in other source files. It's likely due to 'bp::make_constructor'.
		//
		// So we avoid it by returning a pointer to 'non-const' PolylineOnSphere.
		return GPlatesUtils::const_pointer_cast<GPlatesMaths::PolylineOnSphere>(polyline.get());
	}


	/**
	 * Wrapper class for functions accessing the *points* of a PolylineOnSphere.
	 *
	 * This is a view into the internal points in a PolylineOnSphere in that an
	 * iterator can be obtained from the view and the view supports indexing.
	 */
	class PolylineOnSpherePointsView
	{
	public:

		typedef GPlatesMaths::PolylineOnSphere::vertex_const_iterator const_iterator;

		explicit
		PolylineOnSpherePointsView(
				GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type polyline_on_sphere) :
			d_polyline_on_sphere(polyline_on_sphere)
		{  }

		const_iterator
		begin() const
		{
			return d_polyline_on_sphere->vertex_begin();
		}

		const_iterator
		end() const
		{
			return d_polyline_on_sphere->vertex_end();
		}

		unsigned int
		get_number_of_points() const
		{
			return d_polyline_on_sphere->number_of_vertices();
		}

		bool
		contains_point(
				const GPlatesMaths::PointOnSphere &point_on_sphere) const
		{
			return std::find(begin(), end(), point_on_sphere) != end();
		}

		//
		// Support for "__getitem__".
		//
		boost::python::object
		get_item(
				boost::python::object i) const
		{
			return poly_geometry_view_get_item(i, begin(), end(), get_number_of_points());
		}

		bool
		operator==(
				const PolylineOnSpherePointsView &other) const
		{
			return get_number_of_points() == other.get_number_of_points() &&
					std::equal(begin(), end(), other.begin());
		}

		bool
		operator!=(
				const PolylineOnSpherePointsView &other) const
		{
			return !operator==(other);
		}

	private:

		GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type d_polyline_on_sphere;

	private: // Transcribe...

		friend class GPlatesScribe::Access;

		static
		GPlatesScribe::TranscribeResult
		transcribe_construct_data(
				GPlatesScribe::Scribe &scribe,
				GPlatesScribe::ConstructObject<PolylineOnSpherePointsView> &points_view)
		{
			return poly_geometry_view_transcribe_construct_data<
					PolylineOnSpherePointsView,
					GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type,
					&PolylineOnSpherePointsView::d_polyline_on_sphere>(
							scribe, points_view);
		}

		GPlatesScribe::TranscribeResult
		transcribe(
				GPlatesScribe::Scribe &scribe,
				bool transcribed_construct_data)
		{
			return poly_geometry_view_transcribe<
					PolylineOnSpherePointsView,
					GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type,
					&PolylineOnSpherePointsView::d_polyline_on_sphere>(
							scribe, transcribed_construct_data, *this);
		}
	};


	PolylineOnSpherePointsView
	polyline_on_sphere_get_points_view(
			GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type polyline_on_sphere)
	{
		return PolylineOnSpherePointsView(polyline_on_sphere);
	}

	bool
	polyline_on_sphere_contains_point(
			GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type polyline_on_sphere,
			// There are from-python converters from LatLonPoint and sequence(latitude,longitude) and
			// sequence(x,y,z) to PointOnSphere so they will also get matched by this...
			const GPlatesMaths::PointOnSphere &point_on_sphere)
	{
		return polyline_on_sphere_get_points_view(polyline_on_sphere).contains_point(point_on_sphere);
	}

	boost::python::object
	polyline_on_sphere_get_item(
			GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type polyline_on_sphere,
			boost::python::object i)
	{
		return polyline_on_sphere_get_points_view(polyline_on_sphere).get_item(i);
	}


	/**
	 * Wrapper class for functions accessing the *great circle arcs* of a PolylineOnSphere.
	 *
	 * This is a view into the internal arcs in a PolylineOnSphere in that an
	 * iterator can be obtained from the view and the view supports indexing.
	 */
	class PolylineOnSphereArcsView
	{
	public:

		typedef GPlatesMaths::PolylineOnSphere::const_iterator const_iterator;

		explicit
		PolylineOnSphereArcsView(
				GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type polyline_on_sphere) :
			d_polyline_on_sphere(polyline_on_sphere)
		{  }

		const_iterator
		begin() const
		{
			return d_polyline_on_sphere->begin();
		}

		const_iterator
		end() const
		{
			return d_polyline_on_sphere->end();
		}

		unsigned int
		get_number_of_arcs() const
		{
			return d_polyline_on_sphere->number_of_segments();
		}

		bool
		contains_arc(
				const GPlatesMaths::GreatCircleArc &gca) const
		{
			return std::find(begin(), end(), gca) != end();
		}

		//
		// Support for "__getitem__".
		//
		boost::python::object
		get_item(
				boost::python::object i) const
		{
			return poly_geometry_view_get_item(i, begin(), end(), get_number_of_arcs());
		}

		bool
		operator==(
				const PolylineOnSphereArcsView &other) const
		{
			return get_number_of_arcs() == other.get_number_of_arcs() &&
					std::equal(begin(), end(), other.begin());
		}

		bool
		operator!=(
				const PolylineOnSphereArcsView &other) const
		{
			return !operator==(other);
		}

	private:

		GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type d_polyline_on_sphere;

	private: // Transcribe...

		friend class GPlatesScribe::Access;

		static
		GPlatesScribe::TranscribeResult
		transcribe_construct_data(
				GPlatesScribe::Scribe &scribe,
				GPlatesScribe::ConstructObject<PolylineOnSphereArcsView> &arcs_view)
		{
			return poly_geometry_view_transcribe_construct_data<
					PolylineOnSphereArcsView,
					GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type,
					&PolylineOnSphereArcsView::d_polyline_on_sphere>(
							scribe, arcs_view);
		}

		GPlatesScribe::TranscribeResult
		transcribe(
				GPlatesScribe::Scribe &scribe,
				bool transcribed_construct_data)
		{
			return poly_geometry_view_transcribe<
					PolylineOnSphereArcsView,
					GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type,
					&PolylineOnSphereArcsView::d_polyline_on_sphere>(
							scribe, transcribed_construct_data, *this);
		}
	};


	PolylineOnSphereArcsView
	polyline_on_sphere_get_arcs_view(
			GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type polyline_on_sphere)
	{
		return PolylineOnSphereArcsView(polyline_on_sphere);
	}


	GPlatesMaths::PointOnSphere
	polyline_on_sphere_get_centroid(
			const GPlatesMaths::PolylineOnSphere &polyline_on_sphere)
	{
		return GPlatesMaths::PointOnSphere(polyline_on_sphere.get_centroid());
	}

	GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolylineOnSphere>
	polyline_on_sphere_to_tessellated(
			const GPlatesMaths::PolylineOnSphere &polyline_on_sphere,
			const double &tessellate_radians)
	{
		raise_value_error_if_invalid_tessellate_radians(tessellate_radians);

		// With boost 1.42 we get the following compile error...
		//   pointer_holder.hpp:145:66: error: invalid conversion from 'const void*' to 'void*'
		// ...if we return 'GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type' and rely on
		// 'PythonConverterUtils::register_conversion_const_non_null_intrusive_ptr'
		// to convert for us - despite the fact that this conversion works successfully for python bindings
		// in other source files. It's likely due to 'bp::make_constructor'.
		//
		// So we avoid it by using returning a pointer to 'non-const' GPlatesMaths::PolylineOnSphere.
		return GPlatesUtils::const_pointer_cast<GPlatesMaths::PolylineOnSphere>(
				tessellate(polyline_on_sphere, tessellate_radians));
	}

	bp::object
	polyline_on_sphere_to_uniform_points(
			const GPlatesMaths::PolylineOnSphere &polyline_on_sphere,
			const double &point_spacing_radians,
			const double &first_point_spacing_radians,
			bool return_segment_informations)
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

		// Whether to query the segment information for each uniform point, or not.
		boost::optional<std::vector<std::pair<unsigned int, double>> &> segment_informations_ref;
		std::vector<std::pair<unsigned int, double>> segment_informations;
		if (return_segment_informations)
		{
			segment_informations_ref = segment_informations;
		}

		std::vector<GPlatesMaths::PointOnSphere> uniform_points;
		uniformly_spaced_points(
				uniform_points,
				polyline_on_sphere,
				point_spacing_radians,
				first_point_spacing_radians,
				segment_informations_ref);

		bp::list uniform_points_list;
		for (const auto &point : uniform_points)
		{
			uniform_points_list.append(point);
		}

		if (return_segment_informations)
		{
			// List of 2-tuples (segment index, segment interpolation).
			// One tuple for each uniform point.
			bp::list segment_informations_list;
			for (const auto &segment_information : segment_informations)
			{
				segment_informations_list.append(
						bp::make_tuple(
								segment_information.first,    // segment index
								segment_information.second)); // segment interpolation
			}

			return bp::make_tuple(uniform_points_list, segment_informations_list);
		}

		return uniform_points_list;
	}

	bp::object
	polyline_on_sphere_rotation_interpolate(
			const GPlatesMaths::GeometryOnSphere::non_null_ptr_to_const_type &from_geometry_on_sphere,
			const GPlatesMaths::GeometryOnSphere::non_null_ptr_to_const_type &to_geometry_on_sphere,
			// There are from-python converters from LatLonPoint and sequence(latitude,longitude) and
			// sequence(x,y,z) to PointOnSphere so they will also get matched by this...
			const GPlatesMaths::PointOnSphere &rotation_axis,
			bp::object interpolate_object,
			const double &minimum_latitude_overlap_radians,
			const double &maximum_latitude_non_overlap_radians,
			boost::optional<double> maximum_distance_threshold_radians,
			GPlatesMaths::FlattenLongitudeOverlaps::Value flatten_longitude_overlaps,
			PolylineConversion::Value polyline_conversion)
	{
		// Bad arguments raise ValueError, rather than failing a precondition in GPlatesMaths::interpolate()
		// (whose PreconditionViolationError means a bug in pyGPlates).
		// Note: '!(x >= 0)' also catches NaN.
		if (!(minimum_latitude_overlap_radians >= 0))
		{
			PyErr_SetString(PyExc_ValueError, "Minimum latitude overlap must not be negative or NaN");
			bp::throw_error_already_set();
		}
		if (!(maximum_latitude_non_overlap_radians >= 0))
		{
			PyErr_SetString(PyExc_ValueError, "Maximum latitude non-overlap must not be negative or NaN");
			bp::throw_error_already_set();
		}
		if (maximum_distance_threshold_radians)
		{
			if (!(maximum_distance_threshold_radians.get() >= 0))
			{
				PyErr_SetString(PyExc_ValueError, "Maximum distance threshold must not be negative or NaN");
				bp::throw_error_already_set();
			}

			// No two points are further apart than PI, so a larger threshold is the same as PI
			// (as in 'GeometryOnSphere.distance()').
			if (maximum_distance_threshold_radians.get() > GPlatesMaths::PI)
			{
				maximum_distance_threshold_radians = GPlatesMaths::PI;
			}
		}

		boost::optional<GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type> from_polyline_on_sphere;
		boost::optional<GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type> to_polyline_on_sphere;

		if (polyline_conversion == PolylineConversion::CONVERT_TO_POLYLINE)
		{
			from_polyline_on_sphere = GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type(
					polyline_on_sphere_create_from_geometry(
							*from_geometry_on_sphere,
							/*allow_one_point*/true));
			to_polyline_on_sphere = GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type(
					polyline_on_sphere_create_from_geometry(
							*to_geometry_on_sphere,
							/*allow_one_point*/true));
		}
		else
		{
			from_polyline_on_sphere = GPlatesAppLogic::GeometryUtils::get_polyline_on_sphere(*from_geometry_on_sphere);
			to_polyline_on_sphere = GPlatesAppLogic::GeometryUtils::get_polyline_on_sphere(*to_geometry_on_sphere);

			if (polyline_conversion == PolylineConversion::IGNORE_NON_POLYLINE)
			{
				// If either or both are not polylines then there is no overlap - return Py_None.
				if (!from_polyline_on_sphere ||
					!to_polyline_on_sphere)
				{
					return bp::object()/*Py_None*/;
				}
			}
			else // ...raise 'GeometryTypeError' if geometries are not polylines...
			{
				// Doing this enables user to try/except in case they don't know the types of the geometries.
				GPlatesGlobal::Assert<GeometryTypeException>(
						from_polyline_on_sphere && to_polyline_on_sphere,
						GPLATES_ASSERTION_SOURCE,
						"Expected PolylineOnSphere geometries");
			}
		}

		std::vector<GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type> interpolated_polylines;

		// Attempt to extract a single interpolate interval parameter.
		bp::extract<double> extract_interpolate_resolution_radians(interpolate_object);
		if (extract_interpolate_resolution_radians.check())
		{
			const double interpolate_resolution_radians =
					extract_interpolate_resolution_radians();

			// Note: '!(x > 0)' also catches NaN.
			if (!(interpolate_resolution_radians > 0))
			{
				PyErr_SetString(PyExc_ValueError, "Interpolate resolution must be positive");
				bp::throw_error_already_set();
			}

			if (!GPlatesMaths::interpolate(
					interpolated_polylines,
					from_polyline_on_sphere.get(),
					to_polyline_on_sphere.get(),
					rotation_axis.position_vector(),
					interpolate_resolution_radians,
					minimum_latitude_overlap_radians,
					maximum_latitude_non_overlap_radians,
					maximum_distance_threshold_radians,
					flatten_longitude_overlaps))
			{
				return bp::object()/*Py_None*/;
			}
		}
		else
		{
			// Attempt to extract a sequence of interpolate ratios.
			std::vector<double> interpolate_ratios;
			PythonExtractUtils::extract_iterable(
					interpolate_ratios,
					interpolate_object,
					"Expected an interpolate resolution (float) or "
					"an iterable of interpolate ratios (eg, list or tuple of float)");

			// Each ratio must be in the range [0, 1] (which also rejects NaN).
			for (const double &interpolate_ratio : interpolate_ratios)
			{
				if (!(interpolate_ratio >= 0 && interpolate_ratio <= 1))
				{
					std::ostringstream error_message;
					error_message << "Interpolate ratio " << interpolate_ratio << " is not in the range [0, 1]";
					PyErr_SetString(PyExc_ValueError, error_message.str().c_str());
					bp::throw_error_already_set();
				}
			}

			if (!GPlatesMaths::interpolate(
					interpolated_polylines,
					from_polyline_on_sphere.get(),
					to_polyline_on_sphere.get(),
					rotation_axis.position_vector(),
					interpolate_ratios,
					minimum_latitude_overlap_radians,
					maximum_latitude_non_overlap_radians,
					maximum_distance_threshold_radians,
					flatten_longitude_overlaps))
			{
				return bp::object()/*Py_None*/;
			}
		}

		bp::list interpolated_polylines_list;

		BOOST_FOREACH(
				GPlatesMaths::PolylineOnSphere::non_null_ptr_to_const_type interpolated_polyline,
				interpolated_polylines)
		{
			interpolated_polylines_list.append(interpolated_polyline);
		}

		return interpolated_polylines_list;
	}
}


void
export_polyline_on_sphere()
{
	// An enumeration nested within 'pygplates' (ie, current) module.
	bp::enum_<GPlatesMaths::FlattenLongitudeOverlaps::Value>(
			"FlattenLongitudeOverlaps",
			"Whether, and how, to remove longitude overlaps between the two polylines interpolated by\n"
			"  :meth:`PolylineOnSphere.rotation_interpolate`.\n"
			"\n"
			"  Longitudes are measured in the reference frame in which the rotation pole is the North pole. Where a point in *from_polyline* and\n"
			"  the point at the same latitude in *to_polyline* overlap in longitude, one is copied over the other:\n"
			"\n"
			"  ================================= ==============\n"
			"  Value                             Description\n"
			"  ================================= ==============\n"
			"  FlattenLongitudeOverlaps.no       Do not flatten overlaps (the default).\n"
			"  FlattenLongitudeOverlaps.use_from Copy the *from_polyline* points over the overlapping *to_polyline* points.\n"
			"  FlattenLongitudeOverlaps.use_to   Copy the *to_polyline* points over the overlapping *from_polyline* points.\n"
			"  ================================= ==============\n"
			"\n"
			"  .. seealso:: :meth:`PolylineOnSphere.rotation_interpolate`, and :ref:`pygplates_primer_rotation_interpolation` in the *Primer*\n"
			"     documentation for a diagram of longitude flattening.\n")
			.value("no", GPlatesMaths::FlattenLongitudeOverlaps::NO)
			.value("use_from", GPlatesMaths::FlattenLongitudeOverlaps::USE_FROM)
			.value("use_to", GPlatesMaths::FlattenLongitudeOverlaps::USE_TO);

	// An enumeration nested within 'pygplates' (ie, current) module.
	bp::enum_<GPlatesApi::PolylineConversion::Value>(
			"PolylineConversion",
			"What to do with a geometry that is not a :class:`PolylineOnSphere` when a polyline is required.\n"
			"\n"
			"  Accepted by :meth:`PolylineOnSphere.join` and :meth:`PolylineOnSphere.rotation_interpolate`.\n"
			"\n"
			"  ======================================== ==============\n"
			"  Value                                    Description\n"
			"  ======================================== ==============\n"
			"  PolylineConversion.convert_to_polyline   Convert the geometry to a polyline from its points (as if by\n"
			"                                           ``pygplates.PolylineOnSphere(geometry)``).\n"
			"  PolylineConversion.ignore_non_polyline   Silently ignore the geometry (the default). For\n"
			"                                           :meth:`PolylineOnSphere.rotation_interpolate` this means returning ``None``.\n"
			"  PolylineConversion.raise_if_non_polyline Raise :class:`GeometryTypeError`.\n"
			"  ======================================== ==============\n")
			.value("convert_to_polyline", GPlatesApi::PolylineConversion::CONVERT_TO_POLYLINE)
			.value("ignore_non_polyline", GPlatesApi::PolylineConversion::IGNORE_NON_POLYLINE)
			.value("raise_if_non_polyline", GPlatesApi::PolylineConversion::RAISE_IF_NON_POLYLINE);

	//
	// A wrapper around view access to the *points* of a PolylineOnSphere.
	//
	// We don't document this wrapper (using docstrings) since it's documented in "PolylineOnSphere".
	bp::class_<GPlatesApi::PolylineOnSpherePointsView>(
			// Prefix with '_' so users know it's an implementation detail (they should not be accessing it directly).
			"_PolylineOnSpherePointsView",
			bp::no_init)
		.def("__iter__",
				bp::iterator< const GPlatesApi::PolylineOnSpherePointsView >())
		.def("__len__",
				&GPlatesApi::PolylineOnSpherePointsView::get_number_of_points)
		.def("__contains__",
				&GPlatesApi::PolylineOnSpherePointsView::contains_point)
		.def("__getitem__",
				&GPlatesApi::PolylineOnSpherePointsView::get_item)
		// Due to the numerical tolerance in comparisons we cannot make hashable.
		// Make unhashable, with no *equality* comparison operators (we explicitly define them)...
		.def(GPlatesApi::NoHashDefVisitor(false, true))
		.def(bp::self == bp::self)
		.def(bp::self != bp::self)
		// Pickle support...
		.def(GPlatesApi::PythonPickle::PickleDefVisitor<boost::shared_ptr<GPlatesApi::PolylineOnSpherePointsView>>())
	;

	//
	// A wrapper around view access to the *great circle arcs* of a PolylineOnSphere.
	//
	// We don't document this wrapper (using docstrings) since it's documented in "PolylineOnSphere".
	bp::class_<GPlatesApi::PolylineOnSphereArcsView>(
			// Prefix with '_' so users know it's an implementation detail (they should not be accessing it directly).
			"_PolylineOnSphereArcsView",
			bp::no_init)
		.def("__iter__",
				bp::iterator< const GPlatesApi::PolylineOnSphereArcsView >())
		.def("__len__",
				&GPlatesApi::PolylineOnSphereArcsView::get_number_of_arcs)
		.def("__contains__",
				&GPlatesApi::PolylineOnSphereArcsView::contains_arc)
		.def("__getitem__",
				&GPlatesApi::PolylineOnSphereArcsView::get_item)
		// Due to the numerical tolerance in comparisons we cannot make hashable.
		// Make unhashable, with no *equality* comparison operators (we explicitly define them)...
		.def(GPlatesApi::NoHashDefVisitor(false, true))
		.def(bp::self == bp::self)
		.def(bp::self != bp::self)
		// Pickle support...
		.def(GPlatesApi::PythonPickle::PickleDefVisitor<boost::shared_ptr<GPlatesApi::PolylineOnSphereArcsView>>())
	;

	//
	// PolylineOnSphere - docstrings in reStructuredText (see http://sphinx-doc.org/rest.html).
	//
	bp::class_<
			GPlatesMaths::PolylineOnSphere,
			// This wrapped type is immutable so it's desireable to wrap it as a *const* object.
			// However boost-python currently does not compile when wrapping *const* objects
			// (eg, 'GeometryOnSphere::non_null_ptr_to_const_type') - see:
			//   https://svn.boost.org/trac/boost/ticket/857
			//   https://mail.python.org/pipermail/cplusplus-sig/2006-November/011354.html
			//
			// ...so the current solution for that is to wrap *non-const* objects (to keep boost-python happy)
			// and register python to/from converter that convert const to non-const and back again.
			GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolylineOnSphere>,
			bp::bases<GPlatesMaths::GeometryOnSphere>,
			boost::noncopyable>(
					"PolylineOnSphere",
					"Represents a polyline on the surface of the unit length sphere. Polylines are equality (``==``, ``!=``) comparable (but not\n"
					"hashable - cannot be used as a key in a ``dict``). See :class:`PointOnSphere` for an overview of equality in the presence of\n"
					"limited floating-point precision.\n"
					"\n"
					"A polyline instance is both:\n"
					"\n"
					"* a sequence of :class:`points<PointOnSphere>` - see :meth:`get_points<GeometryOnSphere.get_points>`, and\n"
					"* a sequence of :class:`segments<GreatCircleArc>` (between adjacent points) "
					"- see :meth:`get_segments`.\n"
					"\n"
					"In addition a polyline instance is *directly* iterable over its points (without having to use\n"
					":meth:`get_points<GeometryOnSphere.get_points>`):\n"
					"::\n"
					"\n"
					"  polyline = pygplates.PolylineOnSphere(points)\n"
					"  for point in polyline:\n"
					"      ...\n"
					"\n"
					"...and so the following operations for accessing the points are supported:\n"
					"\n"
					"=========================== ==============================================================\n"
					"Operation                   Result\n"
					"=========================== ==============================================================\n"
					"``len(polyline)``           number of vertices in *polyline*\n"
					"``for p in polyline``       iterates over the vertices *p* of *polyline*\n"
					"``p in polyline``           ``True`` if *p* is equal to a **vertex** of *polyline*\n"
					"``p not in polyline``       ``False`` if *p* is equal to a **vertex** of *polyline*\n"
					"``polyline[i]``             the vertex of *polyline* at index *i*\n"
					"``polyline[i:j]``           slice of *polyline* from *i* to *j* (a ``list``)\n"
					"``polyline[i:j:k]``         slice of *polyline* from *i* to *j* with step *k* (a ``list``)\n"
					"=========================== ==============================================================\n"
					"\n"
					"In ``p in polyline``, *p* can be a :class:`PointOnSphere`, a :class:`LatLonPoint`, or a (latitude,longitude) or (x,y,z)\n"
					"sequence.\n"
					"\n"
					"| Since a *PolylineOnSphere* is **immutable** it contains no operations or methods that modify its state (such as adding or\n"
					"  removing points). This is similar to other immutable types in python such as ``str``.\n"
					"| So instead of modifying an existing polyline you will need to create a new :class:`PolylineOnSphere` instance as the\n"
					"  following example demonstrates:\n"
					"\n"
					"::\n"
					"\n"
					"  # Get a list of points from an existing PolylineOnSphere 'polyline'.\n"
					"  points = list(polyline)\n"
					"\n"
					"  # Modify the points list somehow.\n"
					"  points[0] = pygplates.PointOnSphere(...)\n"
					"  points.append(pygplates.PointOnSphere(...))\n"
					"\n"
					"  # 'polyline' now references a new PolylineOnSphere instance.\n"
					"  polyline = pygplates.PolylineOnSphere(points)\n"
					"\n"
					"A *PolylineOnSphere* can also be `pickled <https://docs.python.org/3/library/pickle.html>`_.\n"
					"\n"
					".. versionchanged:: 0.42\n"
					"   Added pickle support.\n",
					// We need this (even though "__init__" is defined) since
					// there is no publicly-accessible default constructor...
					bp::no_init)
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::polyline_on_sphere_create_from_points,
						bp::default_call_policies(),
						(bp::arg("points"))),
				// General overloaded signature (must be in first overloaded 'def' - used by Sphinx)...
				"__init__(...)\n"
				"A *PolylineOnSphere* object can be constructed in more than one way...\n"
				"\n"
				// Specific overload signature...
				"__init__(points)\n"
				"  Create a polyline from an iterable of (x,y,z) or (latitude,longitude) points.\n"
				"\n"
				"  :param points: An iterable of (x,y,z) points, or (latitude,longitude) points (in degrees).\n"
				"  :type points: iterable of PointOnSphere or LatLonPoint or sequence (latitude,longitude) in degrees or (x,y,z)\n"
				"  :raises InvalidLatLonError: if any *latitude* or *longitude* is invalid\n"
				"  :raises ViolatedUnitVectorInvariantError: if any (x,y,z) is not unit magnitude\n"
				"  :raises InvalidPointsForPolylineConstructionError: if *points* has less than two points or if any two points (adjacent in\n"
				"    *points*) are antipodal to each other (on opposite sides of the globe)\n"
				"\n"
				"  .. note:: *points* must contain at least two points in order to be a valid polyline, otherwise\n"
				"     *InvalidPointsForPolylineConstructionError* will be raised.\n"
				"\n"
				"  During creation, a :class:`GreatCircleArc` is created between each adjacent pair of points in *points* - see\n"
				"  :meth:`get_segments`.\n"
				"\n"
				"  It is *not* an error for adjacent points in *points* to be coincident. In this case each :class:`GreatCircleArc` between two\n"
				"  such adjacent points will have zero length (:meth:`GreatCircleArc.is_zero_length` will return ``True``) and will have no\n"
				"  rotation axis (:meth:`GreatCircleArc.get_rotation_axis` will raise an error). However if two such adjacent points are antipodal\n"
				"  (on opposite sides of the globe) then InvalidPointsForPolylineConstructionError will be raised.\n"
				"\n"
				"  The following example shows a few different ways to create a :class:`polyline<PolylineOnSphere>`:\n"
				"  ::\n"
				"\n"
				"    points = []\n"
				"    points.append(pygplates.PointOnSphere(...))\n"
				"    points.append(pygplates.PointOnSphere(...))\n"
				"    points.append(pygplates.PointOnSphere(...))\n"
				"    polyline = pygplates.PolylineOnSphere(points)\n"
				"    \n"
				"    points = []\n"
				"    points.append((lat1,lon1))\n"
				"    points.append((lat2,lon2))\n"
				"    points.append((lat3,lon3))\n"
				"    polyline = pygplates.PolylineOnSphere(points)\n"
				"    \n"
				"    points = []\n"
				"    points.append([x1,y1,z1])\n"
				"    points.append([x2,y2,z2])\n"
				"    points.append([x3,y3,z3])\n"
				"    polyline = pygplates.PolylineOnSphere(points)\n"
				"\n"
				"  If you have latitude/longitude values but they are not a sequence of tuples or if the latitude/longitude order is swapped then\n"
				"  the following examples demonstrate how you could restructure them:\n"
				"  ::\n"
				"\n"
				"    # Flat lat/lon array.\n"
				"    points = numpy.array([lat1, lon1, lat2, lon2, lat3, lon3])\n"
				"    polyline = pygplates.PolylineOnSphere(zip(points[::2],points[1::2]))\n"
				"    \n"
				"    # Flat lon/lat list (ie, different latitude/longitude order).\n"
				"    points = [lon1, lat1, lon2, lat2, lon3, lat3]\n"
				"    polyline = pygplates.PolylineOnSphere(zip(points[1::2],points[::2]))\n"
				"    \n"
				"    # Separate lat/lon arrays.\n"
				"    lats = numpy.array([lat1, lat2, lat3])\n"
				"    lons = numpy.array([lon1, lon2, lon3])\n"
				"    polyline = pygplates.PolylineOnSphere(zip(lats,lons))\n"
				"    \n"
				"    # Lon/lat list of tuples (ie, different latitude/longitude order).\n"
				"    points = [(lon1, lat1), (lon2, lat2), (lon3, lat3)]\n"
				"    polyline = pygplates.PolylineOnSphere([(lat,lon) for lon, lat in points])\n")
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::polyline_on_sphere_create_from_geometry,
						bp::default_call_policies(),
						(bp::arg("geometry"),
								bp::arg("allow_one_point") = true)),
				// Specific overload signature...
				"__init__(geometry, [allow_one_point=True])\n"
				"  Create a polyline from a :class:`GeometryOnSphere`.\n"
				"\n"
				"  :param geometry: The point, multi-point, polyline or polygon geometry to convert from.\n"
				"  :type geometry: GeometryOnSphere\n"
				"  :param allow_one_point: Whether *geometry* is allowed to be a :class:`PointOnSphere` or a :class:`MultiPointOnSphere` containing\n"
				"    only a single point - if allowed then that single point is duplicated since a PolylineOnSphere requires at least two points -\n"
				"    default is ``True``.\n"
				"  :type allow_one_point: bool\n"
				"  :raises InvalidPointsForPolylineConstructionError: if *geometry* is a :class:`PointOnSphere` (and *allow_one_point* is\n"
				"    ``False``), or a :class:`MultiPointOnSphere` with one point (and *allow_one_point* is ``False``), or if any two consecutive\n"
				"    points in a :class:`MultiPointOnSphere` are antipodal to each other (on opposite sides of the globe)\n"
				"\n"
				"  If *allow_one_point* is ``True`` then *geometry* can be :class:`PointOnSphere`, :class:`MultiPointOnSphere`,\n"
				"  :class:`PolylineOnSphere` or :class:`PolygonOnSphere`. However if *allow_one_point* is ``False`` then *geometry* must be a\n"
				"  :class:`PolylineOnSphere`, or a :class:`PolygonOnSphere`, or a :class:`MultiPointOnSphere` containing at least two points to\n"
				"  avoid raising *InvalidPointsForPolylineConstructionError*.\n"
				"\n"
				"  During creation, a :class:`GreatCircleArc` is created between each adjacent pair of "
				"geometry points - see :meth:`get_segments`.\n"
				"\n"
				"  It is *not* an error for adjacent points in a geometry sequence to be coincident. In this case each :class:`GreatCircleArc`\n"
				"  between two such adjacent points will have zero length (:meth:`GreatCircleArc.is_zero_length` will return ``True``) and will\n"
				"  have no rotation axis (:meth:`GreatCircleArc.get_rotation_axis` will raise an error). However if two such adjacent points are\n"
				"  antipodal (on opposite sides of the globe) then InvalidPointsForPolylineConstructionError will be raised.\n"
				"\n"
				"  To create a PolylineOnSphere from any geometry type:\n"
				"  ::\n"
				"\n"
				"    polyline = pygplates.PolylineOnSphere(geometry)\n"
				"\n"
				"  To create a PolylineOnSphere from any geometry containing at least two points:\n"
				"  ::\n"
				"\n"
				"    try:\n"
				"        polyline = pygplates.PolylineOnSphere(geometry, allow_one_point=False)\n"
				"    except pygplates.InvalidPointsForPolylineConstructionError:\n"
				"        ... # Handle failure to convert 'geometry' to a PolylineOnSphere.\n"
				"\n"
				"  .. note:: | If *geometry* is a polygon then only its exterior ring is converted "
				"(interior rings are ignored).\n"
				"            | And the last point in the created polyline matches the first point to "
				"ensure the polyline forms a closed ring.\n")
		// Pickle support...
		//
		// Note: This adds an __init__ method accepting a single argument (of type 'bytes') that supports pickling.
		//       So we define this *after* (higher priority) the other __init__ methods in case one of them accepts a single argument
		//       of type bp::object (which, being more general, would otherwise obscure the __init__ that supports pickling).
		.def(GPlatesApi::PythonPickle::PickleDefVisitor<GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolylineOnSphere>>())
		.def("rotation_interpolate",
				&GPlatesApi::polyline_on_sphere_rotation_interpolate,
				(bp::arg("from_polyline"), bp::arg("to_polyline"),
						bp::arg("rotation_pole"),
						bp::arg("interpolate"),
						bp::arg("minimum_latitude_overlap_radians") = 0,
						bp::arg("maximum_latitude_non_overlap_radians") = 0,
						bp::arg("maximum_distance_threshold_radians") = boost::optional<double>(),
						bp::arg("flatten_longitude_overlaps") = GPlatesMaths::FlattenLongitudeOverlaps::NO,
						bp::arg("polyline_conversion") = GPlatesApi::PolylineConversion::IGNORE_NON_POLYLINE),
				"rotation_interpolate(from_polyline, to_polyline, rotation_pole, "
				"interpolate, "
				"[minimum_latitude_overlap_radians=0], "
				"[maximum_latitude_non_overlap_radians=0], "
				"[maximum_distance_threshold_radians], "
				"[flatten_longitude_overlaps=FlattenLongitudeOverlaps.no], "
				"[polyline_conversion=PolylineConversion.ignore_non_polyline])\n"
				"  Interpolates between two polylines about a rotation pole.\n"
				"\n"
				"  :param from_polyline: the polyline to interpolate *from*\n"
				"  :type from_polyline: GeometryOnSphere\n"
				"  :param to_polyline: the polyline to interpolate *to*\n"
				"  :type to_polyline: GeometryOnSphere\n"
				"  :param rotation_pole: the rotation axis to interpolate around\n"
				"  :type rotation_pole: PointOnSphere, or LatLonPoint, or sequence (latitude,longitude) in degrees or (x,y,z)\n"
				"  :param interpolate: if a single number then *interpolate* is the interval spacing, in radians, between *from_polyline* and\n"
				"    *to_polyline* at which to generate interpolated polylines - otherwise if an iterable of numbers (eg, list or tuple) then those\n"
				"    numbers are the interpolate ratios, in the range [0,1], at which to generate interpolated polylines (with 0 meaning\n"
				"    *from_polyline* and 1 meaning *to_polyline*)\n"
				"  :type interpolate: float, or iterable of float\n"
				"  :param minimum_latitude_overlap_radians: required amount of latitude overlap of polylines - defaults to zero\n"
				"  :type minimum_latitude_overlap_radians: float\n"
				"  :param maximum_latitude_non_overlap_radians: allowed non-overlapping latitude region - defaults to zero\n"
				"  :type maximum_latitude_non_overlap_radians: float\n"
				"  :param maximum_distance_threshold_radians: maximum distance (in radians) between *from_polyline* and *to_polyline* - if\n"
				"    specified and if exceeded then ``None`` is returned (a threshold larger than pi is the same as pi)\n"
				"  :type maximum_distance_threshold_radians: float, or None\n"
				"  :param flatten_longitude_overlaps: whether or not to ensure *from_polyline* and *to_polyline* do not overlap in longitude (in\n"
				"    North pole reference frame of *rotation_pole*) and how to correct the overlap (defaults to *FlattenLongitudeOverlaps.no*)\n"
				"  :type flatten_longitude_overlaps: FlattenLongitudeOverlaps\n"
				"  :param polyline_conversion: whether to raise error, convert to :class:`PolylineOnSphere` or ignore *from_polyline* and\n"
				"    *to_polyline* if they are not :class:`PolylineOnSphere` (ignoring equates to returning ``None``) - defaults to\n"
				"    *PolylineConversion.ignore_non_polyline*\n"
				"  :type polyline_conversion: PolylineConversion\n"
				"  :returns: list of interpolated polylines - or ``None`` if polylines do not have overlapping latitude ranges or if maximum\n"
				"    distance threshold exceeded or if either polyline is not a :class:`PolylineOnSphere` (and *polyline_conversion* is\n"
				"    *PolylineConversion.ignore_non_polyline*)\n"
				"  :rtype: list of PolylineOnSphere, or None\n"
				"  :raises GeometryTypeError: if *from_polyline* or *to_polyline* are not of type :class:`PolylineOnSphere` (and\n"
				"    *polyline_conversion* is *PolylineConversion.raise_if_non_polyline*)\n"
				"  :raises ValueError: if *interpolate* is a single number that is not positive (or is so small that the number of interpolated\n"
				"    polylines doesn't fit a 32-bit unsigned integer), or is an iterable containing a ratio outside the range [0,1], or if\n"
				"    *minimum_latitude_overlap_radians*, *maximum_latitude_non_overlap_radians* or *maximum_distance_threshold_radians* is negative\n"
				"    or NaN\n"
				"\n"
				"  If *interpolate* is a single number then modified versions of *from_polyline* and *to_polyline* are returned along with the\n"
				"  interpolated polylines between them. The number of polylines grows as *interpolate* shrinks, without limit: 1e-5 gives about\n"
				"  17,500 polylines for two polylines 10 degrees apart.\n"
				"\n"
				"  The points in the returned polylines are ordered from closest (latitude) to *rotation_pole* to furthest (which may be different\n"
				"  than the order in the original polylines). And the returned polylines are clipped to the range of latitudes that *from_polyline*\n"
				"  and *to_polyline* have in common (in North pole reference frame of *rotation_pole*), extended by up to\n"
				"  *maximum_latitude_non_overlap_radians* at each end.\n"
				"\n"
				"  Returns ``None`` if:\n"
				"\n"
				"  * the polylines do not overlap in latitude by at least *minimum_latitude_overlap_radians* (which is also the case if the range\n"
				"    of latitudes of either polyline is smaller than that), or\n"
				"  * any corresponding pair of points (same latitude) of the polylines are separated by a distance of more than\n"
				"    *maximum_distance_threshold_radians* (if specified), or\n"
				"  * either polyline is not a :class:`PolylineOnSphere` and *polyline_conversion* is "
				"*PolylineConversion.ignore_non_polyline*.\n"
				"\n"
				"  .. note:: All returned polylines have the same number of points.\n"
				"\n"
				"  .. note:: Corresponding points in returned polylines (points at same indices) have the same latitude (in North pole reference\n"
				"     frame of *rotation_pole*) except those points in the non-overlapping latitude ranges (if\n"
				"     *maximum_latitude_non_overlap_radians* is specified).\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_rotation_interpolation` in the *Primer* documentation, for how the polylines are\n"
				"     interpolated and what each optional argument is for.\n"
				"\n"
				"  To interpolate polylines with a spacing of 2 minutes (with a minimum required latitude overlap of 1 degree and with an allowed\n"
				"  latitude non-overlap of up to 3 degrees and with no distance threshold and with no longitude overlaps flattened):\n"
				"  ::\n"
				"\n"
				"    interpolated_polylines = pygplates.PolylineOnSphere.rotation_interpolate(\n"
				"        from_polyline, to_polyline, rotation_pole, math.radians(2.0/60), "
				"math.radians(1), math.radians(3))\n"
				"\n"
				"  To interpolate polylines at interpolate ratios between 0 and 1 at 0.1 intervals (with a minimum required latitude overlap of 1\n"
				"  degree and with an allowed latitude non-overlap of up to 3 degrees and with no distance threshold and with no longitude overlaps\n"
				"  flattened):\n"
				"  ::\n"
				"\n"
				"    interpolated_polylines = pygplates.PolylineOnSphere.rotation_interpolate(\n"
				"        from_polyline, to_polyline, rotation_pole, [0.1 * i for i in range(11)], "
				"math.radians(1), math.radians(3))\n"
				"\n"
				"  An easy way to test whether two polylines can possibly be interpolated without actually interpolating anything is to specify an\n"
				"  empty list of interpolate ratios:\n"
				"  ::\n"
				"\n"
				"    if pygplates.PolylineOnSphere.rotation_interpolate(\n"
				"            from_polyline, to_polyline, rotation_pole, [], ...) is not None:\n"
				"        # 'from_polyline' and 'to_polyline' can be interpolated (ie, they overlap\n"
				"        # and don't exceed the maximum distance threshold)\n"
				"        ...\n")
		.staticmethod("rotation_interpolate")
		.def("get_segments",
				&GPlatesApi::polyline_on_sphere_get_arcs_view,
				"get_segments()\n"
				"  Returns a *read-only* sequence of :class:`segments<GreatCircleArc>` in this polyline.\n"
				"\n"
				"  :rtype: a read-only sequence of GreatCircleArc\n"
				"\n"
				"  The following operations for accessing the great circle arcs in the returned "
				"read-only sequence are supported:\n"
				"\n"
				"  =========================== ============================================================================\n"
				"  Operation                   Result\n"
				"  =========================== ============================================================================\n"
				"  ``len(seq)``                number of segments of the polyline\n"
				"  ``for s in seq``            iterates over the segments *s* of the polyline\n"
				"  ``s in seq``                ``True`` if *s* is a segment of the polyline\n"
				"  ``s not in seq``            ``False`` if *s* is a segment of the polyline\n"
				"  ``seq[i]``                  the segment of the polyline at index *i*\n"
				"  ``seq[i:j]``                slice of segments of the polyline from *i* to *j* (a ``list``)\n"
				"  ``seq[i:j:k]``              slice of segments of the polyline from *i* to *j* with step *k* (a ``list``)\n"
				"  =========================== ============================================================================\n"
				"\n"
				"  .. note:: Between each adjacent pair of :class:`points<PointOnSphere>` there is a :class:`segment<GreatCircleArc>` such that the\n"
				"     number of points exceeds the number of segments by one.\n"
				"\n"
				"  The following example demonstrates some uses of the above operations:\n"
				"  ::\n"
				"\n"
				"    polyline = pygplates.PolylineOnSphere(points)\n"
				"    ...\n"
				"    segments = polyline.get_segments()\n"
				"    for segment in segments:\n"
				"        if not segment.is_zero_length():\n"
				"            segment_midpoint_direction = segment.get_arc_direction(0.5)\n"
				"    first_segment = segments[0]\n"
				"    last_segment = segments[-1]\n"
				"\n"
				"  .. note:: The returned sequence is *read-only* and cannot be modified.\n"
				"\n"
				"  .. note:: If you want a modifiable sequence consider wrapping the returned sequence in a ``list`` using something like\n"
				"     ``segments = list(polyline.get_segments())`` **but** note that modifying the ``list`` (eg, appending a new segment) will\n"
				"     **not** modify the original polyline.\n")
		.def("get_arc_length",
				&GPlatesMaths::PolylineOnSphere::get_arc_length,
				bp::return_value_policy<bp::copy_const_reference>(),
				"get_arc_length()\n"
				"  Returns the total arc length of this polyline (in radians).\n"
				"\n"
				"  :rtype: float\n"
				"\n"
				"  | This is the sum of the arc lengths of the :meth:`segments<get_segments>` of this polyline.\n"
				"  | To convert to distance, multiply the result by the Earth radius (see :class:`Earth`).\n")
		.def("get_centroid",
				&GPlatesApi::polyline_on_sphere_get_centroid,
				"get_centroid()\n"
				"  Returns the centroid of this polyline.\n"
				"\n"
				"  :rtype: PointOnSphere\n"
				"\n"
				"  The centroid is calculated as a weighted average of the mid-points of the :class:`great circle arcs<GreatCircleArc>` of this\n"
				"  polyline with weighting proportional to the individual arc lengths. If that average is zero (for example, for a polyline around\n"
				"  a whole great circle) then the first point of the polyline is returned.\n")
		.def("to_tessellated",
				&GPlatesApi::polyline_on_sphere_to_tessellated,
				(bp::arg("tessellate_radians")),
				"to_tessellated(tessellate_radians)\n"
				"  Returns a new polyline that is a tessellated version of this polyline.\n"
				"\n"
				"  :param tessellate_radians: maximum tessellation angle (in radians)\n"
				"  :type tessellate_radians: float\n"
				"  :rtype: PolylineOnSphere\n"
				"  :raises ValueError: if *tessellate_radians* is negative, zero or NaN, or less than about 1.5e-9 (where the number of points\n"
				"    would no longer fit a 32-bit integer)\n"
				"\n"
				"  Adjacent points (in the returned tessellated polyline) are separated by no more than *tessellate_radians* on the globe. The\n"
				"  number of points grows as *tessellate_radians* shrinks, without limit: 1e-6 gives about 175,000 points for every 10 degrees of\n"
				"  length.\n"
				"\n"
				"  Create a polyline tessellated to 2 degrees:\n"
				"  ::\n"
				"\n"
				"    tessellated_polyline = polyline.to_tessellated(math.radians(2))\n"
				"\n"
				"  .. note:: Since a *PolylineOnSphere* is immutable it cannot be modified. Which is why a new (tessellated) *PolylineOnSphere* is\n"
				"     returned.\n"
				"\n"
				"  .. note:: The distance between adjacent points (in the tessellated polyline) will not be exactly *uniform*. This is because each\n"
				"     :class:`segment<GreatCircleArc>` in the original polyline is tessellated to the nearest integer number of points (that keeps\n"
				"     that segment under the threshold) and hence each original *segment* will have a slightly different tessellation angle.\n"
				"\n"
				"  .. seealso:: :meth:`to_uniform_points`\n")
		.def("to_uniform_points",
				&GPlatesApi::polyline_on_sphere_to_uniform_points,
				(bp::arg("point_spacing_radians"),
						bp::arg("first_point_spacing_radians") = 0.0,
						bp::arg("return_segment_informations") = false),
				"to_uniform_points(point_spacing_radians, [first_point_spacing_radians=0.0], [return_segment_informations=False])\n"
				"  Returns a sequence of points uniformly spaced along this polyline.\n"
				"\n"
				"  :param point_spacing_radians: spacing between points (in radians)\n"
				"  :type point_spacing_radians: float\n"
				"  :param first_point_spacing_radians: Spacing of first uniform point from this polyline's first vertex (in radians). By default\n"
				"    the first uniform point *coincides* with this polyline's first vertex. Ideally this is non-negative (but, for example, if it's\n"
				"    slightly negative then the first uniform point will be slightly off the first arc near its start point but still on its great\n"
				"    circle).\n"
				"  :type first_point_spacing_radians: float\n"
				"  :param return_segment_informations: whether to also return information about the polyline segment that each uniform point is\n"
				"    on - default is ``False``\n"
				"  :type return_segment_informations: bool\n"
				"  :returns: list of points, or (if *return_segment_informations* is ``True``) a 2-tuple containing a list of points and a list of\n"
				"    segment informations (which are 2-tuples identifying the index of the :class:`segment <GreatCircleArc>` containing the point,\n"
				"    and where the point is located *on* that segment in the range [0,1], or below 0 for a first point that a negative\n"
				"    *first_point_spacing_radians* puts before its segment's start)\n"
				"  :rtype: list[PointOnSphere], or tuple[list[PointOnSphere], list[tuple[int, float]]]\n"
				"  :raises ValueError: if *point_spacing_radians* is not positive (including NaN), or *first_point_spacing_radians* is NaN or\n"
				"    negative infinity\n"
				"\n"
				"  The number of points grows as *point_spacing_radians* shrinks, without limit: 1e-6 gives about 175,000 points for every 10\n"
				"  degrees of length.\n"
				"\n"
				"  .. note:: The distance (along the polyline) between the last uniform point and the last vertex of the polyline can be less than\n"
				"     *point_spacing_radians* (since the length of the polyline minus *first_point_spacing_radians* might not be an integer\n"
				"     multiple of *point_spacing_radians*).\n"
				"\n"
				"  .. note:: | If *first_point_spacing_radians* is greater than the :meth:`polyline's length <get_arc_length>` then no uniform\n"
				"              points will be generated.\n"
				"            | And if the polyline length is zero and *first_point_spacing_radians* is zero then a single uniform point will be\n"
				"              generated.\n"
				"\n"
				"  Create points uniformly spaced by 1 degree along a polyline starting 0.5 degrees from the first polyline vertex:\n"
				"  ::\n"
				"\n"
				"    uniform_points = polyline.to_uniform_points(\n"
				"        math.radians(1),\n"
				"        first_point_spacing_radians = math.radians(0.5))\n"
				"\n"
				"  Next, we extend the above example by associating a segment normal (from great circle arc) with each uniform point:\n"
				"  ::\n"
				"\n"
				"    uniform_points, uniform_point_segment_informations = polyline.to_uniform_points(\n"
				"        math.radians(1),\n"
				"        first_point_spacing_radians = math.radians(0.5),\n"
				"        return_segment_informations = True)\n"
				"\n"
				"    # Each uniform point is on a segment, so retrieve a segment normal for each point.\n"
				"    # We end up with a list of normals (with a list length equal to the number of uniform points).\n"
				"    polyline_segments = polyline.get_segments()\n"
				"    uniform_point_normals = [polyline_segments[segment_index].get_great_circle_normal()\n"
				"        for segment_index, _ in uniform_point_segment_informations]\n"
				"\n"
				"  .. seealso:: :meth:`to_tessellated`\n"
				"\n"
				"  .. versionadded:: 0.47\n")
		.def("__iter__",
				bp::range(
						&GPlatesMaths::PolylineOnSphere::vertex_begin,
						&GPlatesMaths::PolylineOnSphere::vertex_end))
		.def("__len__", &GPlatesMaths::PolylineOnSphere::number_of_vertices)
		.def("__contains__", &GPlatesApi::polyline_on_sphere_contains_point)
		.def("__getitem__", &GPlatesApi::polyline_on_sphere_get_item)
		// Due to the numerical tolerance in comparisons we cannot make hashable.
		// Make unhashable, with no *equality* comparison operators (we explicitly define them)...
		.def(GPlatesApi::NoHashDefVisitor(false, true))
		.def(bp::self == bp::self)
		.def(bp::self != bp::self)
	;

	// Register to/from Python conversions of non_null_intrusive_ptr<> including const/non-const and boost::optional.
	GPlatesApi::PythonConverterUtils::register_all_conversions_for_non_null_intrusive_ptr<GPlatesMaths::PolylineOnSphere>();
}


namespace GPlatesApi
{
	// Create a PolygonOnSphere from a sequence of points.
	GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolygonOnSphere>
	polygon_on_sphere_create_from_points(
			bp::object exterior_ring,  // Any python sequence (eg, list, tuple).
			bp::object interior_rings) // Any python sequence (eg, list, tuple) or Py_None.
	{
		// The polygon to return.
		boost::optional<GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type> polygon;

		// Copy exterior ring points into a vector.
		// Note: We can't pass the iterators directly to 'PolygonOnSphere::create'  because they
		// are *input* iterators (ie, one pass only) and 'PolygonOnSphere' expects forward iterators
		// (they actually make two passes over the points).
 		std::vector<GPlatesMaths::PointOnSphere> exterior_ring_points;
		PythonExtractUtils::extract_iterable(
				exterior_ring_points, exterior_ring, "Expected an iterable of exterior ring points");

		// Read the interior rings (if any).
		// Compare the pointer: '!=' would call Python, which a numpy array answers element-wise.
		if (interior_rings.ptr() != Py_None)
		{
			// Extract the interior rings.
			std::vector<bp::object/*ring*/> interior_rings_seq;
			PythonExtractUtils::extract_iterable(
					interior_rings_seq, interior_rings, "Expected an iterable of interior rings");
			const unsigned int num_interior_rings = interior_rings_seq.size();

			// A vector of interior rings (each ring being a vector of points).
			std::vector<std::vector<GPlatesMaths::PointOnSphere>> interior_rings_points;
			interior_rings_points.resize(num_interior_rings);

			// Extract points from each interior ring.
			for (unsigned int interior_ring_index = 0; interior_ring_index < num_interior_rings; ++interior_ring_index)
			{
				bp::object interior_ring = interior_rings_seq[interior_ring_index];

				// Copy interior ring points into a vector.
				// Note: We can't pass the iterators directly to 'PolygonOnSphere::create'  because they
				// are *input* iterators (ie, one pass only) and 'PolygonOnSphere' expects forward iterators
				// (they actually make two passes over the points).
 				std::vector<GPlatesMaths::PointOnSphere> &interior_ring_points = interior_rings_points[interior_ring_index];
				PythonExtractUtils::extract_iterable(
						interior_ring_points, interior_ring, "Expected an iterable of interior ring points");
			}

			polygon = GPlatesMaths::PolygonOnSphere::create(exterior_ring_points, interior_rings_points);
		}
		else // just create with an exterior ring (no interior rings)...
		{
			polygon = GPlatesMaths::PolygonOnSphere::create(exterior_ring_points);
		}

		// With boost 1.42 we get the following compile error...
		//   pointer_holder.hpp:145:66: error: invalid conversion from 'const void*' to 'void*'
		// ...if we return 'PolygonOnSphere::non_null_ptr_to_const_type' and rely on
		// 'PythonConverterUtils::register_conversion_const_non_null_intrusive_ptr'
		// to convert for us - despite the fact that this conversion works successfully for python bindings
		// in other source files. It's likely due to 'bp::make_constructor'.
		//
		// So we avoid it by using returning a pointer to 'non-const' PolygonOnSphere.
		return GPlatesUtils::const_pointer_cast<GPlatesMaths::PolygonOnSphere>(polygon.get());
	}

	// Create a PolygonOnSphere from a sequence of points.
	//
	// This is a deprecated overload of 'PolygonOnSphere.__init__()' that accepts only
	// exterior ring points (new version accepts both an exterior ring and zero or more interior rings).
	// Also it uses the deprecated argument 'points' (which is renamed to 'exterior_ring' in new version).
	GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolygonOnSphere>
	polygon_on_sphere_create_from_points_deprecated(
			bp::object points) // Any python sequence (eg, list, tuple).
	{
		return polygon_on_sphere_create_from_points(points, bp::object()/*Py_None*/);
	}

	// Create a PolygonOnSphere from a GeometryOnSphere.
	GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolygonOnSphere>
	polygon_on_sphere_create_from_geometry(
			const GPlatesMaths::GeometryOnSphere &geometry,
			bool allow_one_or_two_points)
	{
		boost::optional<GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type> polygon =
				GPlatesAppLogic::GeometryUtils::convert_geometry_to_polygon(geometry);
		if (!polygon)
		{
			// There were less than three points.
			// 
			// Retrieve the points.
			std::vector<GPlatesMaths::PointOnSphere> geometry_points;
			GPlatesAppLogic::GeometryUtils::get_geometry_points(geometry, geometry_points);

			// There should be one or two points.
			GPlatesGlobal::Assert<GPlatesGlobal::AssertionFailureException>(
					!geometry_points.empty(),
					GPLATES_ASSERTION_SOURCE);

			// Duplicate the last point until we have three points if caller allows one or two points,
			// otherwise let 'PolygonOnSphere::create()' throw InvalidPointsForPolygonConstructionError.
			if (allow_one_or_two_points)
			{
				while (geometry_points.size() < 3)
				{
					geometry_points.push_back(geometry_points.back());
				}
			}

			// Note that this raises an exception (converted to Python) if 'allow_one_or_two_points'
			// is false - because there is only one or two points.
			polygon = GPlatesMaths::PolygonOnSphere::create(geometry_points);
		}

		// With boost 1.42 we get the following compile error...
		//   pointer_holder.hpp:145:66: error: invalid conversion from 'const void*' to 'void*'
		// ...if we return 'GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type' and rely on
		// 'PythonConverterUtils::register_conversion_const_non_null_intrusive_ptr'
		// to convert for us - despite the fact that this conversion works successfully for python bindings
		// in other source files. It's likely due to 'bp::make_constructor'.
		//
		// So we avoid it by returning a pointer to 'non-const' PolygonOnSphere.
		return GPlatesUtils::const_pointer_cast<GPlatesMaths::PolygonOnSphere>(polygon.get());
	}


	/**
	 * Wrapper class for functions accessing the *points* of a PolygonOnSphere.
	 *
	 * This is a view into the internal points in a PolygonOnSphere in that an
	 * iterator can be obtained from the view and the view supports indexing.
	 */
	class PolygonOnSpherePointsView
	{
	public:

		typedef GPlatesMaths::PolygonOnSphere::vertex_const_iterator const_iterator;

		explicit
		PolygonOnSpherePointsView(
				GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere) :
			d_polygon_on_sphere(polygon_on_sphere)
		{  }

		const_iterator
		begin() const
		{
			return d_polygon_on_sphere->vertex_begin();
		}

		const_iterator
		end() const
		{
			return d_polygon_on_sphere->vertex_end();
		}

		unsigned int
		get_number_of_points() const
		{
			return d_polygon_on_sphere->number_of_vertices();
		}

		bool
		contains_point(
				const GPlatesMaths::PointOnSphere &point_on_sphere) const
		{
			return std::find(begin(), end(), point_on_sphere) != end();
		}

		//
		// Support for "__getitem__".
		//
		boost::python::object
		get_item(
				boost::python::object i) const
		{
			return poly_geometry_view_get_item(i, begin(), end(), get_number_of_points());
		}

		bool
		operator==(
				const PolygonOnSpherePointsView &other) const
		{
			return get_number_of_points() == other.get_number_of_points() &&
					std::equal(begin(), end(), other.begin());
		}

		bool
		operator!=(
				const PolygonOnSpherePointsView &other) const
		{
			return !operator==(other);
		}

	private:

		GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type d_polygon_on_sphere;

	private: // Transcribe...

		friend class GPlatesScribe::Access;

		static
		GPlatesScribe::TranscribeResult
		transcribe_construct_data(
				GPlatesScribe::Scribe &scribe,
				GPlatesScribe::ConstructObject<PolygonOnSpherePointsView> &points_view)
		{
			return poly_geometry_view_transcribe_construct_data<
					PolygonOnSpherePointsView,
					GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type,
					&PolygonOnSpherePointsView::d_polygon_on_sphere>(
							scribe, points_view);
		}

		GPlatesScribe::TranscribeResult
		transcribe(
				GPlatesScribe::Scribe &scribe,
				bool transcribed_construct_data)
		{
			return poly_geometry_view_transcribe<
					PolygonOnSpherePointsView,
					GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type,
					&PolygonOnSpherePointsView::d_polygon_on_sphere>(
							scribe, transcribed_construct_data, *this);
		}
	};


	PolygonOnSpherePointsView
	polygon_on_sphere_get_points_view(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere)
	{
		return PolygonOnSpherePointsView(polygon_on_sphere);
	}


	/**
	 * Wrapper class for functions accessing the *ring points* of a PolygonOnSphere.
	 *
	 * This is a view into the internal points in a PolygonOnSphere in that an
	 * iterator can be obtained from the view and the view supports indexing.
	 */
	class PolygonOnSphereRingPointsView
	{
	public:

		typedef GPlatesMaths::PolygonOnSphere::ring_vertex_const_iterator const_iterator;

		explicit
		PolygonOnSphereRingPointsView(
				GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere,
				boost::optional<unsigned int> interior_ring = boost::none) :
			d_polygon_on_sphere(polygon_on_sphere),
			d_interior_ring(interior_ring)
		{  }

		const_iterator
		begin() const
		{
			return d_interior_ring
					? d_polygon_on_sphere->interior_ring_vertex_begin(d_interior_ring.get())
					: d_polygon_on_sphere->exterior_ring_vertex_begin();
		}

		const_iterator
		end() const
		{
			return d_interior_ring
					? d_polygon_on_sphere->interior_ring_vertex_end(d_interior_ring.get())
					: d_polygon_on_sphere->exterior_ring_vertex_end();
		}

		unsigned int
		get_number_of_points() const
		{
			return d_interior_ring
					? d_polygon_on_sphere->number_of_vertices_in_interior_ring(d_interior_ring.get())
					: d_polygon_on_sphere->number_of_vertices_in_exterior_ring();
		}

		bool
		contains_point(
				const GPlatesMaths::PointOnSphere &point_on_sphere) const
		{
			return std::find(begin(), end(), point_on_sphere) != end();
		}

		//
		// Support for "__getitem__".
		//
		boost::python::object
		get_item(
				boost::python::object i) const
		{
			return poly_geometry_view_get_item(i, begin(), end(), get_number_of_points());
		}

		bool
		operator==(
				const PolygonOnSphereRingPointsView &other) const
		{
			return get_number_of_points() == other.get_number_of_points() &&
					std::equal(begin(), end(), other.begin());
		}

		bool
		operator!=(
				const PolygonOnSphereRingPointsView &other) const
		{
			return !operator==(other);
		}

	private:

		GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type d_polygon_on_sphere;
		boost::optional<unsigned int> d_interior_ring;

	private: // Transcribe...

		friend class GPlatesScribe::Access;

		static
		GPlatesScribe::TranscribeResult
		transcribe_construct_data(
				GPlatesScribe::Scribe &scribe,
				GPlatesScribe::ConstructObject<PolygonOnSphereRingPointsView> &ring_points_view)
		{
			return poly_geometry_view_transcribe_construct_data<
					PolygonOnSphereRingPointsView,
					GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type,
					&PolygonOnSphereRingPointsView::d_polygon_on_sphere>(
							scribe, ring_points_view);
		}

		GPlatesScribe::TranscribeResult
		transcribe(
				GPlatesScribe::Scribe &scribe,
				bool transcribed_construct_data)
		{
			GPlatesScribe::TranscribeResult result = poly_geometry_view_transcribe<
					PolygonOnSphereRingPointsView,
					GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type,
					&PolygonOnSphereRingPointsView::d_polygon_on_sphere>(
							scribe, transcribed_construct_data, *this);
			if (result != GPlatesScribe::TRANSCRIBE_SUCCESS)
			{
				return result;
			}

			if (!scribe.transcribe(TRANSCRIBE_SOURCE, d_interior_ring, "interior_ring"))
			{
				return scribe.get_transcribe_result();
			}

			return GPlatesScribe::TRANSCRIBE_SUCCESS;
		}
	};


	PolygonOnSphereRingPointsView
	polygon_on_sphere_get_exterior_ring_points_view(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere)
	{
		return PolygonOnSphereRingPointsView(polygon_on_sphere);
	}

	PolygonOnSphereRingPointsView
	polygon_on_sphere_get_interior_ring_points_view(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere,
			unsigned int interior_ring_index)
	{
		if (interior_ring_index >= polygon_on_sphere->number_of_interior_rings())
		{
			PyErr_SetString(PyExc_IndexError, "Interior ring index out of range");
			bp::throw_error_already_set();
		}

		return PolygonOnSphereRingPointsView(polygon_on_sphere, interior_ring_index);
	}


	/**
	 * Wrapper class for functions accessing the *great circle arcs* of a PolygonOnSphere.
	 *
	 * This is a view into the internal arcs in a PolygonOnSphere in that an
	 * iterator can be obtained from the view and the view supports indexing.
	 */
	class PolygonOnSphereArcsView
	{
	public:

		typedef GPlatesMaths::PolygonOnSphere::const_iterator const_iterator;

		explicit
		PolygonOnSphereArcsView(
				GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere) :
			d_polygon_on_sphere(polygon_on_sphere)
		{  }

		const_iterator
		begin() const
		{
			return d_polygon_on_sphere->begin();
		}

		const_iterator
		end() const
		{
			return d_polygon_on_sphere->end();
		}

		unsigned int
		get_number_of_arcs() const
		{
			return d_polygon_on_sphere->number_of_segments();
		}

		bool
		contains_arc(
				const GPlatesMaths::GreatCircleArc &gca) const
		{
			return std::find(begin(), end(), gca) != end();
		}

		//
		// Support for "__getitem__".
		//
		boost::python::object
		get_item(
				boost::python::object i) const
		{
			return poly_geometry_view_get_item(i, begin(), end(), get_number_of_arcs());
		}

		bool
		operator==(
				const PolygonOnSphereArcsView &other) const
		{
			return get_number_of_arcs() == other.get_number_of_arcs() &&
					std::equal(begin(), end(), other.begin());
		}

		bool
		operator!=(
				const PolygonOnSphereArcsView &other) const
		{
			return !operator==(other);
		}

	private:

		GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type d_polygon_on_sphere;

	private: // Transcribe...

		friend class GPlatesScribe::Access;

		static
		GPlatesScribe::TranscribeResult
		transcribe_construct_data(
				GPlatesScribe::Scribe &scribe,
				GPlatesScribe::ConstructObject<PolygonOnSphereArcsView> &arcs_view)
		{
			return poly_geometry_view_transcribe_construct_data<
					PolygonOnSphereArcsView,
					GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type,
					&PolygonOnSphereArcsView::d_polygon_on_sphere>(
							scribe, arcs_view);
		}

		GPlatesScribe::TranscribeResult
		transcribe(
				GPlatesScribe::Scribe &scribe,
				bool transcribed_construct_data)
		{
			return poly_geometry_view_transcribe<
					PolygonOnSphereArcsView,
					GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type,
					&PolygonOnSphereArcsView::d_polygon_on_sphere>(
							scribe, transcribed_construct_data, *this);
		}
	};


	PolygonOnSphereArcsView
	polygon_on_sphere_get_arcs_view(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere)
	{
		return PolygonOnSphereArcsView(polygon_on_sphere);
	}


	/**
	 * Wrapper class for functions accessing the *ring great circle arcs* of a PolygonOnSphere.
	 *
	 * This is a view into the internal arcs in a PolygonOnSphere in that an
	 * iterator can be obtained from the view and the view supports indexing.
	 */
	class PolygonOnSphereRingArcsView
	{
	public:

		typedef GPlatesMaths::PolygonOnSphere::ring_const_iterator const_iterator;

		explicit
		PolygonOnSphereRingArcsView(
				GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere,
				boost::optional<unsigned int> interior_ring = boost::none) :
			d_polygon_on_sphere(polygon_on_sphere),
			d_interior_ring(interior_ring)
		{  }

		const_iterator
		begin() const
		{
			return d_interior_ring
					? d_polygon_on_sphere->interior_ring_begin(d_interior_ring.get())
					: d_polygon_on_sphere->exterior_ring_begin();
		}

		const_iterator
		end() const
		{
			return d_interior_ring
					? d_polygon_on_sphere->interior_ring_end(d_interior_ring.get())
					: d_polygon_on_sphere->exterior_ring_end();
		}

		unsigned int
		get_number_of_arcs() const
		{
			return d_interior_ring
					? d_polygon_on_sphere->number_of_segments_in_interior_ring(d_interior_ring.get())
					: d_polygon_on_sphere->number_of_segments_in_exterior_ring();
		}

		bool
		contains_arc(
				const GPlatesMaths::GreatCircleArc &gca) const
		{
			return std::find(begin(), end(), gca) != end();
		}

		//
		// Support for "__getitem__".
		//
		boost::python::object
		get_item(
				boost::python::object i) const
		{
			return poly_geometry_view_get_item(i, begin(), end(), get_number_of_arcs());
		}

		bool
		operator==(
				const PolygonOnSphereRingArcsView &other) const
		{
			return get_number_of_arcs() == other.get_number_of_arcs() &&
					std::equal(begin(), end(), other.begin());
		}

		bool
		operator!=(
				const PolygonOnSphereRingArcsView &other) const
		{
			return !operator==(other);
		}

	private:

		GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type d_polygon_on_sphere;
		boost::optional<unsigned int> d_interior_ring;

	private: // Transcribe...

		friend class GPlatesScribe::Access;

		static
		GPlatesScribe::TranscribeResult
		transcribe_construct_data(
				GPlatesScribe::Scribe &scribe,
				GPlatesScribe::ConstructObject<PolygonOnSphereRingArcsView> &ring_arcs_view)
		{
			return poly_geometry_view_transcribe_construct_data<
					PolygonOnSphereRingArcsView,
					GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type,
					&PolygonOnSphereRingArcsView::d_polygon_on_sphere>(
							scribe, ring_arcs_view);
		}

		GPlatesScribe::TranscribeResult
		transcribe(
				GPlatesScribe::Scribe &scribe,
				bool transcribed_construct_data)
		{
			GPlatesScribe::TranscribeResult result = poly_geometry_view_transcribe<
					PolygonOnSphereRingArcsView,
					GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type,
					&PolygonOnSphereRingArcsView::d_polygon_on_sphere>(
							scribe, transcribed_construct_data, *this);
			if (result != GPlatesScribe::TRANSCRIBE_SUCCESS)
			{
				return result;
			}

			if (!scribe.transcribe(TRANSCRIBE_SOURCE, d_interior_ring, "interior_ring"))
			{
				return scribe.get_transcribe_result();
			}

			return GPlatesScribe::TRANSCRIBE_SUCCESS;
		}
	};


	PolygonOnSphereRingArcsView
	polygon_on_sphere_get_exterior_ring_arcs_view(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere)
	{
		return PolygonOnSphereRingArcsView(polygon_on_sphere);
	}

	PolygonOnSphereRingArcsView
	polygon_on_sphere_get_interior_ring_arcs_view(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere,
			unsigned int interior_ring_index)
	{
		if (interior_ring_index >= polygon_on_sphere->number_of_interior_rings())
		{
			PyErr_SetString(PyExc_IndexError, "Interior ring index out of range");
			bp::throw_error_already_set();
		}

		return PolygonOnSphereRingArcsView(polygon_on_sphere, interior_ring_index);
	}


	bool
	polygon_on_sphere_contains_point(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere,
			// There are from-python converters from LatLonPoint and sequence(latitude,longitude) and
			// sequence(x,y,z) to PointOnSphere so they will also get matched by this...
			const GPlatesMaths::PointOnSphere &point_on_sphere)
	{
		return polygon_on_sphere_get_points_view(polygon_on_sphere).contains_point(point_on_sphere);
	}

	boost::python::object
	polygon_on_sphere_get_item(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere,
			boost::python::object i)
	{
		return polygon_on_sphere_get_points_view(polygon_on_sphere).get_item(i);
	}

	bool
	polygon_on_sphere_is_point_in_polygon(
			const GPlatesMaths::PolygonOnSphere &polygon_on_sphere,
			// There are from-python converters from LatLonPoint and sequence(latitude,longitude) and
			// sequence(x,y,z) to PointOnSphere so they will also get matched by this...
			const GPlatesMaths::PointOnSphere &point)
	{
		return polygon_on_sphere.is_point_in_polygon(point);
	}

	GPlatesMaths::PointOnSphere
	polygon_on_sphere_get_boundary_centroid(
			const GPlatesMaths::PolygonOnSphere &polygon_on_sphere)
	{
		return GPlatesMaths::PointOnSphere(polygon_on_sphere.get_boundary_centroid());
	}

	GPlatesMaths::PointOnSphere
	polygon_on_sphere_get_interior_centroid(
			const GPlatesMaths::PolygonOnSphere &polygon_on_sphere)
	{
		return GPlatesMaths::PointOnSphere(polygon_on_sphere.get_interior_centroid());
	}

	GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolygonOnSphere>
	polygon_on_sphere_to_tessellated(
			const GPlatesMaths::PolygonOnSphere &polygon_on_sphere,
			const double &tessellate_radians)
	{
		raise_value_error_if_invalid_tessellate_radians(tessellate_radians);

		// With boost 1.42 we get the following compile error...
		//   pointer_holder.hpp:145:66: error: invalid conversion from 'const void*' to 'void*'
		// ...if we return 'GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type' and rely on
		// 'PythonConverterUtils::register_conversion_const_non_null_intrusive_ptr'
		// to convert for us - despite the fact that this conversion works successfully for python bindings
		// in other source files. It's likely due to 'bp::make_constructor'.
		//
		// So we avoid it by using returning a pointer to 'non-const' GPlatesMaths::PolygonOnSphere.
		return GPlatesUtils::const_pointer_cast<GPlatesMaths::PolygonOnSphere>(
				tessellate(polygon_on_sphere, tessellate_radians));
	}

	bp::object
	polygon_on_sphere_to_uniform_points(
			const GPlatesMaths::PolygonOnSphere &polygon_on_sphere,
			const double &point_spacing_radians,
			const double &first_point_spacing_radians,
			bool return_segment_informations)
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

		// Whether to query the segment information for each uniform point, or not.
		boost::optional<std::vector<std::pair<unsigned int, double>> &> segment_informations_ref;
		std::vector<std::pair<unsigned int, double>> segment_informations;
		if (return_segment_informations)
		{
			segment_informations_ref = segment_informations;
		}

		std::vector<GPlatesMaths::PointOnSphere> uniform_points;
		uniformly_spaced_points(
				uniform_points,
				polygon_on_sphere,
				point_spacing_radians,
				first_point_spacing_radians,
				segment_informations_ref);

		bp::list uniform_points_list;
		for (const auto &point : uniform_points)
		{
			uniform_points_list.append(point);
		}

		if (return_segment_informations)
		{
			// List of 2-tuples (segment index, segment interpolation).
			// One tuple for each uniform point.
			bp::list segment_informations_list;
			for (const auto &segment_information : segment_informations)
			{
				segment_informations_list.append(
						bp::make_tuple(
								segment_information.first,    // segment index
								segment_information.second)); // segment interpolation
			}

			return bp::make_tuple(uniform_points_list, segment_informations_list);
		}

		return uniform_points_list;
	}

	/**
	 * The sliver filter's width (spherical-geometry.md section 5.5) from the
	 * *sliver_width_threshold_radians* argument of PolygonOnSphere's partition and Boolean
	 * methods: none if the filter is off (zero keeps every piece).
	 *
	 * @throws ValueError (to Python) if the argument is negative or NaN.
	 */
	boost::optional<double>
	get_sliver_min_width(
			boost::optional<double> sliver_width_threshold_radians_argument)
	{
		// None: the default width, the overlay's thickness h (about 9 metres on the Earth), under
		// which two outlines count as touching, so that a ring narrower than it on average has
		// collapsed by the overlay's own rule (spherical-geometry.md section 5.5: a ring of an
		// input that overlaps itself along a stretch has no area at all). Zero keeps every piece.
		const double sliver_width_threshold_radians = sliver_width_threshold_radians_argument
				? *sliver_width_threshold_radians_argument
				: GPlatesMaths::GeometryIntersect::Intersection::get_on_segment_start_threshold_sine();
		if (!(sliver_width_threshold_radians >= 0))  // negative, or NaN
		{
			PyErr_SetString(PyExc_ValueError, "The sliver width threshold cannot be negative or NaN.");
			bp::throw_error_already_set();
		}

		return (sliver_width_threshold_radians > 0)
				? boost::optional<double>(sliver_width_threshold_radians)
				: boost::none;
	}

	GPlatesMaths::PolygonPartitioner::Result
	polygon_on_sphere_partition(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere,
			GPlatesMaths::GeometryOnSphere::non_null_ptr_to_const_type geometry,
			bp::object partitioned_geometries_inside_object,
			bp::object partitioned_geometries_outside_object,
			boost::optional<double> sliver_width_threshold_radians_argument)
	{
		const boost::optional<double> sliver_min_width =
				get_sliver_min_width(sliver_width_threshold_radians_argument);

		// Partitioned inside/outside lists may or may not get used.
		boost::optional<GPlatesMaths::PolygonPartitioner::partitioned_geometry_seq_type> partitioned_geometries_inside_storage;
		boost::optional<GPlatesMaths::PolygonPartitioner::partitioned_geometry_seq_type> partitioned_geometries_outside_storage;
		boost::optional<GPlatesMaths::PolygonPartitioner::partitioned_geometry_seq_type &> partitioned_geometries_inside;
		boost::optional<GPlatesMaths::PolygonPartitioner::partitioned_geometry_seq_type &> partitioned_geometries_outside;
		boost::optional<bp::list> partitioned_geometries_inside_list;
		boost::optional<bp::list> partitioned_geometries_outside_list;

		if (partitioned_geometries_inside_object != bp::object()/*Py_None*/)
		{
			bp::extract<bp::list> extract_partitioned_geometries_inside_list(partitioned_geometries_inside_object);
			if (!extract_partitioned_geometries_inside_list.check())
			{
				PyErr_SetString(PyExc_TypeError, "Expecting a list or None for 'partitioned_geometries_inside'");
				bp::throw_error_already_set();
			}
			partitioned_geometries_inside_storage = GPlatesMaths::PolygonPartitioner::partitioned_geometry_seq_type();
			partitioned_geometries_inside = partitioned_geometries_inside_storage.get();
			partitioned_geometries_inside_list = extract_partitioned_geometries_inside_list();
		}

		if (partitioned_geometries_outside_object != bp::object()/*Py_None*/)
		{
			bp::extract<bp::list> extract_partitioned_geometries_outside_list(partitioned_geometries_outside_object);
			if (!extract_partitioned_geometries_outside_list.check())
			{
				PyErr_SetString(PyExc_TypeError, "Expecting a list or None for 'partitioned_geometries_outside'");
				bp::throw_error_already_set();
			}
			partitioned_geometries_outside_storage = GPlatesMaths::PolygonPartitioner::partitioned_geometry_seq_type();
			partitioned_geometries_outside = partitioned_geometries_outside_storage.get();
			partitioned_geometries_outside_list = extract_partitioned_geometries_outside_list();
		}

		//
		// Partition the geometry.
		//

		GPlatesMaths::PolygonPartitioner::non_null_ptr_type polygon_partitioner =
				GPlatesMaths::PolygonPartitioner::create(
						polygon_on_sphere,
						GPlatesMaths::PolygonOnSphere::ADAPTIVE,
						sliver_min_width);
		const GPlatesMaths::PolygonPartitioner::Result partition_result =
				polygon_partitioner->partition_geometry(
						geometry,
						partitioned_geometries_inside,
						partitioned_geometries_outside);

		//
		// Populate inside/output partitioned geometry lists if requested.
		//

		if (partitioned_geometries_inside)
		{
			BOOST_FOREACH(
					const GPlatesMaths::PolygonPartitioner::PartitionedGeometry &partitioned_geometry,
					partitioned_geometries_inside.get())
			{
				partitioned_geometries_inside_list->append(partitioned_geometry.geometry);
			}
		}

		if (partitioned_geometries_outside)
		{
			BOOST_FOREACH(
					const GPlatesMaths::PolygonPartitioner::PartitionedGeometry &partitioned_geometry,
					partitioned_geometries_outside.get())
			{
				partitioned_geometries_outside_list->append(partitioned_geometry.geometry);
			}
		}

		return partition_result;
	}

	//! A Python list of polygons.
	template <class PolygonSequence>
	bp::list
	to_polygon_list(
			const PolygonSequence &polygons)
	{
		bp::list polygon_list;
		for (const GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type &polygon : polygons)
		{
			polygon_list.append(polygon);
		}
		return polygon_list;
	}

	/**
	 * PolygonOnSphere.intersection: partitioning's inside, this polygon cut by @a other_polygon,
	 * so that it is exactly what 'other_polygon.partition(polygon, inside)' adds (this polygon
	 * itself where it lies whole inside).
	 */
	bp::list
	polygon_on_sphere_intersection(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere,
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type other_polygon,
			boost::optional<double> sliver_width_threshold_radians_argument)
	{
		GPlatesMaths::PolygonPartitioner::partitioned_polygon_seq_type inside;
		GPlatesMaths::PolygonPartitioner::create(
				other_polygon,
				GPlatesMaths::PolygonOnSphere::ADAPTIVE,
				get_sliver_min_width(sliver_width_threshold_radians_argument))
						->partition_polygon(polygon_on_sphere, inside);
		return to_polygon_list(inside);
	}

	//! PolygonOnSphere.difference: partitioning's outside, as @a polygon_on_sphere_intersection.
	bp::list
	polygon_on_sphere_difference(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere,
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type other_polygon,
			boost::optional<double> sliver_width_threshold_radians_argument)
	{
		GPlatesMaths::PolygonPartitioner::partitioned_polygon_seq_type outside;
		GPlatesMaths::PolygonPartitioner::create(
				other_polygon,
				GPlatesMaths::PolygonOnSphere::ADAPTIVE,
				get_sliver_min_width(sliver_width_threshold_radians_argument))
						->partition_polygon(polygon_on_sphere, boost::none, outside);
		return to_polygon_list(outside);
	}

	/**
	 * PolygonOnSphere.union and symmetric_difference: the overlay's own operation, which merges
	 * the two polygons across the edges they share (spherical-geometry.md section 5.2).
	 */
	bp::list
	polygon_on_sphere_overlay(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere,
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type other_polygon,
			boost::optional<double> sliver_width_threshold_radians_argument,
			GPlatesMaths::PolygonOverlay::Operation operation)
	{
		GPlatesMaths::PolygonOverlay::Options options;
		options.sliver_min_width = get_sliver_min_width(sliver_width_threshold_radians_argument);
		return to_polygon_list(
				GPlatesMaths::PolygonOverlay::extract_polygons(
						*polygon_on_sphere,
						*other_polygon,
						operation,
						options));
	}

	bp::list
	polygon_on_sphere_union(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere,
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type other_polygon,
			boost::optional<double> sliver_width_threshold_radians_argument)
	{
		return polygon_on_sphere_overlay(
				polygon_on_sphere,
				other_polygon,
				sliver_width_threshold_radians_argument,
				GPlatesMaths::PolygonOverlay::UNION);
	}

	bp::list
	polygon_on_sphere_symmetric_difference(
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type polygon_on_sphere,
			GPlatesMaths::PolygonOnSphere::non_null_ptr_to_const_type other_polygon,
			boost::optional<double> sliver_width_threshold_radians_argument)
	{
		return polygon_on_sphere_overlay(
				polygon_on_sphere,
				other_polygon,
				sliver_width_threshold_radians_argument,
				GPlatesMaths::PolygonOverlay::SYMMETRIC_DIFFERENCE);
	}
}


void
export_polygon_on_sphere()
{
	//
	// A wrapper around view access to all *points* (exterior and interior rings combined) of a PolygonOnSphere.
	//
	// We don't document this wrapper (using docstrings) since it's documented in "PolygonOnSphere".
	bp::class_< GPlatesApi::PolygonOnSpherePointsView >(
			// Prefix with '_' so users know it's an implementation detail (they should not be accessing it directly).
			"_PolygonOnSpherePointsView",
			bp::no_init)
		.def("__iter__",
				bp::iterator< const GPlatesApi::PolygonOnSpherePointsView >())
		.def("__len__",
				&GPlatesApi::PolygonOnSpherePointsView::get_number_of_points)
		.def("__contains__",
				&GPlatesApi::PolygonOnSpherePointsView::contains_point)
		.def("__getitem__",
				&GPlatesApi::PolygonOnSpherePointsView::get_item)
		// Due to the numerical tolerance in comparisons we cannot make hashable.
		// Make unhashable, with no *equality* comparison operators (we explicitly define them)...
		.def(GPlatesApi::NoHashDefVisitor(false, true))
		.def(bp::self == bp::self)
		.def(bp::self != bp::self)
		// Pickle support...
		.def(GPlatesApi::PythonPickle::PickleDefVisitor<boost::shared_ptr<GPlatesApi::PolygonOnSpherePointsView>>())
	;

	//
	// A wrapper around view access to the *points* of an exterior/interior ring of a PolygonOnSphere.
	//
	// We don't document this wrapper (using docstrings) since it's documented in "PolygonOnSphere".
	bp::class_< GPlatesApi::PolygonOnSphereRingPointsView >(
			// Prefix with '_' so users know it's an implementation detail (they should not be accessing it directly).
			"_PolygonOnSphereRingPointsView",
			bp::no_init)
		.def("__iter__",
				bp::iterator< const GPlatesApi::PolygonOnSphereRingPointsView >())
		.def("__len__",
				&GPlatesApi::PolygonOnSphereRingPointsView::get_number_of_points)
		.def("__contains__",
				&GPlatesApi::PolygonOnSphereRingPointsView::contains_point)
		.def("__getitem__",
				&GPlatesApi::PolygonOnSphereRingPointsView::get_item)
		// Due to the numerical tolerance in comparisons we cannot make hashable.
		// Make unhashable, with no *equality* comparison operators (we explicitly define them)...
		.def(GPlatesApi::NoHashDefVisitor(false, true))
		.def(bp::self == bp::self)
		.def(bp::self != bp::self)
		// Pickle support...
		.def(GPlatesApi::PythonPickle::PickleDefVisitor<boost::shared_ptr<GPlatesApi::PolygonOnSphereRingPointsView>>())
	;

	//
	// A wrapper around view access to all *great circle arcs* (exterior and interior rings combined) of a PolygonOnSphere.
	//
	// We don't document this wrapper (using docstrings) since it's documented in "PolygonOnSphere".
	bp::class_< GPlatesApi::PolygonOnSphereArcsView >(
			// Prefix with '_' so users know it's an implementation detail (they should not be accessing it directly).
			"_PolygonOnSphereArcsView",
			bp::no_init)
		.def("__iter__",
				bp::iterator< const GPlatesApi::PolygonOnSphereArcsView >())
		.def("__len__",
				&GPlatesApi::PolygonOnSphereArcsView::get_number_of_arcs)
		.def("__contains__",
				&GPlatesApi::PolygonOnSphereArcsView::contains_arc)
		.def("__getitem__",
				&GPlatesApi::PolygonOnSphereArcsView::get_item)
		// Due to the numerical tolerance in comparisons we cannot make hashable.
		// Make unhashable, with no *equality* comparison operators (we explicitly define them)...
		.def(GPlatesApi::NoHashDefVisitor(false, true))
		.def(bp::self == bp::self)
		.def(bp::self != bp::self)
		// Pickle support...
		.def(GPlatesApi::PythonPickle::PickleDefVisitor<boost::shared_ptr<GPlatesApi::PolygonOnSphereArcsView>>())
	;

	//
	// A wrapper around view access to the *great circle arcs* of an exterior/interior ring of a PolygonOnSphere.
	//
	// We don't document this wrapper (using docstrings) since it's documented in "PolygonOnSphere".
	bp::class_< GPlatesApi::PolygonOnSphereRingArcsView >(
			// Prefix with '_' so users know it's an implementation detail (they should not be accessing it directly).
			"_PolygonOnSphereRingArcsView",
			bp::no_init)
		.def("__iter__",
				bp::iterator< const GPlatesApi::PolygonOnSphereRingArcsView >())
		.def("__len__",
				&GPlatesApi::PolygonOnSphereRingArcsView::get_number_of_arcs)
		.def("__contains__",
				&GPlatesApi::PolygonOnSphereRingArcsView::contains_arc)
		.def("__getitem__",
				&GPlatesApi::PolygonOnSphereRingArcsView::get_item)
		// Due to the numerical tolerance in comparisons we cannot make hashable.
		// Make unhashable, with no *equality* comparison operators (we explicitly define them)...
		.def(GPlatesApi::NoHashDefVisitor(false, true))
		.def(bp::self == bp::self)
		.def(bp::self != bp::self)
		// Pickle support...
		.def(GPlatesApi::PythonPickle::PickleDefVisitor<boost::shared_ptr<GPlatesApi::PolygonOnSphereRingArcsView>>())
	;


	//
	// PolygonOnSphere - docstrings in reStructuredText (see http://sphinx-doc.org/rest.html).
	//
	bp::class_<
			GPlatesMaths::PolygonOnSphere,
			// This wrapped type is immutable so it's desireable to wrap it as a *const* object.
			// However boost-python currently does not compile when wrapping *const* objects
			// (eg, 'GeometryOnSphere::non_null_ptr_to_const_type') - see:
			//   https://svn.boost.org/trac/boost/ticket/857
			//   https://mail.python.org/pipermail/cplusplus-sig/2006-November/011354.html
			//
			// ...so the current solution for that is to wrap *non-const* objects (to keep boost-python happy)
			// and register python to/from converter that convert const to non-const and back again.
			GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolygonOnSphere>,
			bp::bases<GPlatesMaths::GeometryOnSphere>,
			boost::noncopyable>(
					"PolygonOnSphere",
					"Represents a polygon on the surface of the unit length sphere. Polygons are equality (``==``, ``!=``) comparable (but not\n"
					"hashable - cannot be used as a key in a ``dict``). See :class:`PointOnSphere` for an overview of equality in the presence of\n"
					"limited floating-point precision.\n"
					"\n"
					"A polygon instance is both:\n"
					"\n"
					"* a sequence of :class:`points<PointOnSphere>` - see :meth:`get_points<GeometryOnSphere.get_points>`, and\n"
					"* a sequence of :class:`segments<GreatCircleArc>` (between adjacent points) "
					"- see :meth:`get_segments`.\n"
					"\n"
					".. note:: This includes points and segments from the exterior ring followed by all interior rings (if any).\n"
					"\n"
					"In addition a polygon instance is *directly* iterable over its points (without having to use\n"
					":meth:`get_points<GeometryOnSphere.get_points>`):\n"
					"::\n"
					"\n"
					"  polygon = pygplates.PolygonOnSphere(points)\n"
					"  for point in polygon:\n"
					"      ...\n"
					"\n"
					"...and so the following operations for accessing the points are supported:\n"
					"\n"
					"=========================== =====================================================================\n"
					"Operation                   Result\n"
					"=========================== =====================================================================\n"
					"``len(polygon)``            number of vertices in *polygon* (in exterior ring and interior rings)\n"
					"``for p in polygon``        iterates over the vertices *p* of *polygon*\n"
					"``p in polygon``            ``True`` if *p* is equal to a **vertex** of *polygon*\n"
					"``p not in polygon``        ``False`` if *p* is equal to a **vertex** of *polygon*\n"
					"``polygon[i]``              the vertex of *polygon* at index *i*\n"
					"``polygon[i:j]``            slice of *polygon* from *i* to *j* (a ``list``)\n"
					"``polygon[i:j:k]``          slice of *polygon* from *i* to *j* with step *k* (a ``list``)\n"
					"=========================== =====================================================================\n"
					"\n"
					"In ``p in polygon``, *p* can be a :class:`PointOnSphere`, a :class:`LatLonPoint`, or a (latitude,longitude) or (x,y,z)\n"
					"sequence.\n"
					"\n"
					".. note:: ``if p in polygon`` does **not** test whether a point ``p`` is *inside* the *interior area* of a polygon - use\n"
					"   :meth:`is_point_in_polygon` for that instead.\n"
					"\n"
					"| Since a *PolygonOnSphere* is **immutable** it contains no operations or methods that modify its state (such as adding or\n"
					"  removing points). This is similar to other immutable types in python such as ``str``.\n"
					"| So instead of modifying an existing polygon you will need to create a new :class:`PolygonOnSphere` instance. The following\n"
					"  example demonstrates modifying points in the exterior ring:\n"
					"\n"
					"::\n"
					"\n"
					"  # Get a list of exterior ring points from an existing 'polygon'.\n"
					"  exterior_ring = list(polygon.get_exterior_ring_points())\n"
					"\n"
					"  # Modify the exterior ring points list somehow.\n"
					"  exterior_ring[0] = pygplates.PointOnSphere(...)\n"
					"  exterior_ring.append(pygplates.PointOnSphere(...))\n"
					"\n"
					"  # Extract the interior rings (we'll just pass these through unmodified).\n"
					"  interior_rings = [list(polygon.get_interior_ring_points(interior_ring_index))\n"
					"      for interior_ring_index in range(polygon.get_number_of_interior_rings())]\n"
					"\n"
					"  # 'polygon' now references a new PolygonOnSphere instance with a modified exterior ring.\n"
					"  polygon = pygplates.PolygonOnSphere(exterior_ring, interior_rings)\n"
					"\n"
					"The following example demonstrates creating a :class:`PolygonOnSphere` from a "
					":class:`PolylineOnSphere`:\n"
					"::\n"
					"\n"
					"  polygon = pygplates.PolygonOnSphere(polyline)\n"
					"\n"
					".. note:: A polygon closes the loop between the last and first points in its exterior ring (created from the polyline) so\n"
					"   there's no need to make the first and last points equal.\n"
					"\n"
					"A *PolygonOnSphere* can also be `pickled <https://docs.python.org/3/library/pickle.html>`_.\n"
					"\n"
					".. seealso:: :ref:`pygplates_primer_polygons` in the *Primer* documentation.\n"
					"\n"
					".. versionchanged:: 0.36\n"
					"   :meth:`get_points<GeometryOnSphere.get_points>` and :meth:`get_segments` now include points and segments from interior\n"
					"   rings (as do the operations listed in the table above).\n"
					"\n"
					".. versionchanged:: 0.42\n"
					"   Added pickle support.\n",
					// We need this (even though "__init__" is defined) since
					// there is no publicly-accessible default constructor...
					bp::no_init)
		// Define deprecated '__init__' first since we want it to have lowest priority
		// (later definitions get higher priority). This is important because the overload accepting
		// 'extend_total_reconstruction_poles_to_distant_past' argument has the exact same argument types
		// (only the argument names differ).
		// Also exclude a docstring for it, since we don't want it documented anymore...
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::polygon_on_sphere_create_from_points_deprecated,
						bp::default_call_policies(),
						(bp::arg("points"))))
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::polygon_on_sphere_create_from_points,
						bp::default_call_policies(),
						(bp::arg("exterior_ring"),
								bp::arg("interior_rings") = bp::object()/*Py_None*/)),
				// General overloaded signature (must be in first overloaded 'def' - used by Sphinx)...
				"__init__(...)\n"
				"A *PolygonOnSphere* object can be constructed in more than one way...\n"
				"\n"
				// Specific overload signature...
				"__init__(exterior_ring, [interior_rings])\n"
				"  Create a polygon from an exterior ring and optional interior rings, where each ring is an iterable of (x,y,z) or\n"
				"  (latitude,longitude) points.\n"
				"\n"
				"  :param exterior_ring: Exterior ring as an iterable of (x,y,z) points, or (latitude,longitude) points (in degrees).\n"
				"  :type exterior_ring: iterable of PointOnSphere or LatLonPoint or sequence (latitude,longitude) in degrees or (x,y,z)\n"
				"  :param interior_rings: Optional iterable of interior rings where each ring is an iterable of (x,y,z) points, or\n"
				"    (latitude,longitude) points (in degrees).\n"
				"  :type interior_rings: iterable of rings (where ring is iterable of PointOnSphere or LatLonPoint or sequence (latitude,longitude)\n"
				"    in degrees or (x,y,z)), or None\n"
				"  :raises InvalidLatLonError: if any *latitude* or *longitude* is invalid\n"
				"  :raises ViolatedUnitVectorInvariantError: if any (x,y,z) is not unit magnitude\n"
				"  :raises InvalidPointsForPolygonConstructionError: if any ring has less than three points or if any two points (adjacent in a\n"
				"    ring) are antipodal to each other (on opposite sides of the globe)\n"
				"\n"
				"  .. note:: Each ring must contain at least three points in order for the polygon to be valid, otherwise\n"
				"     *InvalidPointsForPolygonConstructionError* will be raised.\n"
				"\n"
				"  During creation, a :class:`GreatCircleArc` is created between each adjacent pair of of points in a ring - see\n"
				"  :meth:`get_segments`. The last arc in each ring is created between the last and first points in that ring to close the loop of\n"
				"  the ring. For this reason you do *not* need to ensure that the first and last points in a ring have the same position (although\n"
				"  it's not an error if this is the case because the final arc in the ring will then just have a zero length).\n"
				"\n"
				"  It is *not* an error for adjacent points in a ring to be coincident. In this case each :class:`GreatCircleArc` between two such\n"
				"  adjacent points will have zero length (:meth:`GreatCircleArc.is_zero_length` will return ``True``) and will have no rotation\n"
				"  axis (:meth:`GreatCircleArc.get_rotation_axis` will raise an error).\n"
				"\n"
				"  The following example shows a few different ways to create a :class:`polygon<PolygonOnSphere>`:\n"
				"  ::\n"
				"\n"
				"    # Polygon with only an exterior ring.\n"
				"    points = []\n"
				"    points.append(pygplates.PointOnSphere(...))\n"
				"    points.append(pygplates.PointOnSphere(...))\n"
				"    points.append(pygplates.PointOnSphere(...))\n"
				"    polygon = pygplates.PolygonOnSphere(points)\n"
				"    \n"
				"    # Polygon with only an exterior ring.\n"
				"    points = []\n"
				"    points.append((lat1,lon1))\n"
				"    points.append((lat2,lon2))\n"
				"    points.append((lat3,lon3))\n"
				"    polygon = pygplates.PolygonOnSphere(points)\n"
				"    \n"
				"    # Polygon with only an exterior ring.\n"
				"    points = []\n"
				"    points.append([x1,y1,z1])\n"
				"    points.append([x2,y2,z2])\n"
				"    points.append([x3,y3,z3])\n"
				"    polygon = pygplates.PolygonOnSphere(points)\n"
				"    \n"
				"    # Polygon with an exterior ring and interior rings.\n"
				"    exterior_ring = []\n"
				"    exterior_ring.append(pygplates.PointOnSphere(...))\n"
				"    ...\n"
				"    interior_rings = []\n"
				"    first_interior_ring = []\n"
				"    first_interior_ring.append(pygplates.PointOnSphere(...))\n"
				"    ...\n"
				"    interior_rings.append(first_interior_ring)\n"
				"    second_interior_ring = []\n"
				"    second_interior_ring.append(pygplates.PointOnSphere(...))\n"
				"    ...\n"
				"    interior_rings.append(second_interior_ring)\n"
				"    polygon = pygplates.PolygonOnSphere(exterior_ring, interior_rings)\n"
				"\n"
				"  If you have latitude/longitude values but they are not a sequence of tuples or if the latitude/longitude order is swapped then\n"
				"  the following examples demonstrate how you could restructure them:\n"
				"  ::\n"
				"\n"
				"    # Flat lat/lon array.\n"
				"    points = numpy.array([lat1, lon1, lat2, lon2, lat3, lon3])\n"
				"    polygon = pygplates.PolygonOnSphere(zip(points[::2],points[1::2]))\n"
				"    \n"
				"    # Flat lon/lat list (ie, different latitude/longitude order).\n"
				"    points = [lon1, lat1, lon2, lat2, lon3, lat3]\n"
				"    polygon = pygplates.PolygonOnSphere(zip(points[1::2],points[::2]))\n"
				"    \n"
				"    # Separate lat/lon arrays.\n"
				"    lats = numpy.array([lat1, lat2, lat3])\n"
				"    lons = numpy.array([lon1, lon2, lon3])\n"
				"    polygon = pygplates.PolygonOnSphere(zip(lats,lons))\n"
				"    \n"
				"    # Lon/lat list of tuples (ie, different latitude/longitude order).\n"
				"    points = [(lon1, lat1), (lon2, lat2), (lon3, lat3)]\n"
				"    polygon = pygplates.PolygonOnSphere([(lat,lon) for lon, lat in points])\n"
				"\n"
				"  .. versionchanged:: 0.36\n"
				"     Can now optionally specify interior rings (in addition to the exterior ring).\n")
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::polygon_on_sphere_create_from_geometry,
						bp::default_call_policies(),
						(bp::arg("geometry"),
								bp::arg("allow_one_or_two_points") = true)),
				// Specific overload signature...
				"__init__(geometry, [allow_one_or_two_points=True])\n"
				"  Create a polygon from a :class:`GeometryOnSphere`.\n"
				"\n"
				"  :param geometry: The point, multi-point, polyline or polygon geometry to convert from.\n"
				"  :type geometry: GeometryOnSphere\n"
				"  :param allow_one_or_two_points: Whether *geometry* is allowed to be a :class:`PointOnSphere`, or a :class:`MultiPointOnSphere`\n"
				"    or :class:`PolylineOnSphere` containing only one or two points - if allowed then one of those points is duplicated since a\n"
				"    PolygonOnSphere requires at least three points - default is ``True``.\n"
				"  :type allow_one_or_two_points: bool\n"
				"  :raises InvalidPointsForPolygonConstructionError: if *geometry* is a :class:`PointOnSphere`, or a :class:`MultiPointOnSphere` or\n"
				"    :class:`PolylineOnSphere` with one or two points (and *allow_one_or_two_points* is ``False``), or if any two consecutive\n"
				"    points in a :class:`MultiPointOnSphere`, or the last and first points of a :class:`MultiPointOnSphere` or\n"
				"    :class:`PolylineOnSphere` (which the polygon joins), are antipodal to each other (on opposite sides of the globe)\n"
				"\n"
				"  If *allow_one_or_two_points* is ``True`` then *geometry* can be :class:`PointOnSphere`, :class:`MultiPointOnSphere`,\n"
				"  :class:`PolylineOnSphere` or :class:`PolygonOnSphere`. However if *allow_one_or_two_points* is ``False`` then *geometry* must be\n"
				"  a :class:`PolygonOnSphere`, or a :class:`MultiPointOnSphere` or :class:`PolylineOnSphere` containing at least three points to\n"
				"  avoid raising *InvalidPointsForPolygonConstructionError*.\n"
				"\n"
				"  During creation, a :class:`GreatCircleArc` is created between each adjacent pair of "
				"geometry points - see :meth:`get_segments`.\n"
				"\n"
				"  It is *not* an error for adjacent points in a geometry sequence to be coincident. In this case each :class:`GreatCircleArc`\n"
				"  between two such adjacent points will have zero length (:meth:`GreatCircleArc.is_zero_length` will return ``True``) and will\n"
				"  have no rotation axis (:meth:`GreatCircleArc.get_rotation_axis` will raise an error). However if two such adjacent points are\n"
				"  antipodal (on opposite sides of the globe) then InvalidPointsForPolygonConstructionError will be raised.\n"
				"\n"
				"  To create a PolygonOnSphere from any geometry type:\n"
				"  ::\n"
				"\n"
				"    polygon = pygplates.PolygonOnSphere(geometry)\n"
				"\n"
				"  To create a PolygonOnSphere from any geometry containing at least three points:\n"
				"  ::\n"
				"\n"
				"    try:\n"
				"        polygon = pygplates.PolygonOnSphere(geometry, allow_one_or_two_points=False)\n"
				"    except pygplates.InvalidPointsForPolygonConstructionError:\n"
				"        ... # Handle failure to convert 'geometry' to a PolygonOnSphere.\n"
				"\n"
				"  .. note:: The created polygon will have no interior rings unless *geometry* is also a :class:`PolygonOnSphere` and has interior\n"
				"     rings.\n")
		// Pickle support...
		//
		// Note: This adds an __init__ method accepting a single argument (of type 'bytes') that supports pickling.
		//       So we define this *after* (higher priority) the other __init__ methods in case one of them accepts a single argument
		//       of type bp::object (which, being more general, would otherwise obscure the __init__ that supports pickling).
		.def(GPlatesApi::PythonPickle::PickleDefVisitor<GPlatesUtils::non_null_intrusive_ptr<GPlatesMaths::PolygonOnSphere>>())
		.def("get_segments",
				&GPlatesApi::polygon_on_sphere_get_arcs_view,
				"get_segments()\n"
				"  Returns a *read-only* sequence of **all** :class:`segments<GreatCircleArc>` in this polygon (exterior ring followed by interior\n"
				"  rings if any).\n"
				"\n"
				"  :rtype: a read-only sequence of GreatCircleArc\n"
				"\n"
				"  The following operations for accessing the great circle arcs in the returned "
				"read-only sequence are supported:\n"
				"\n"
				"  =========================== ===========================================================================\n"
				"  Operation                   Result\n"
				"  =========================== ===========================================================================\n"
				"  ``len(seq)``                number of segments of the polygon (in exterior ring and interior rings)\n"
				"  ``for s in seq``            iterates over the segments *s* of the polygon\n"
				"  ``s in seq``                ``True`` if *s* is a segment of the polygon\n"
				"  ``s not in seq``            ``False`` if *s* is a segment of the polygon\n"
				"  ``seq[i]``                  the segment of the polygon at index *i*\n"
				"  ``seq[i:j]``                slice of segments of the polygon from *i* to *j* (a ``list``)\n"
				"  ``seq[i:j:k]``              slice of segments of the polygon from *i* to *j* with step *k* (a ``list``)\n"
				"  =========================== ===========================================================================\n"
				"\n"
				"  .. note:: Between each adjacent pair of :class:`points<PointOnSphere>` in each ring there is a :class:`segment<GreatCircleArc>`\n"
				"     such that the total number of points equals the total number of segments.\n"
				"\n"
				"  The following example demonstrates some uses of the above operations:\n"
				"  ::\n"
				"\n"
				"    polygon = pygplates.PolygonOnSphere(exterior_ring, interior_rings)\n"
				"    ...\n"
				"    segments = polygon.get_segments()\n"
				"    for segment in segments:\n"
				"        if not segment.is_zero_length():\n"
				"            segment_midpoint_direction = segment.get_arc_direction(0.5)\n"
				"\n"
				"  .. note:: The :meth:`end point<GreatCircleArc.get_end_point>` of the last segment in a ring is equal to the\n"
				"     :meth:`start point<GreatCircleArc.get_start_point>` of the first segment in that ring.\n"
				"\n"
				"  .. note:: The returned sequence is *read-only* and cannot be modified.\n"
				"\n"
				"  .. versionchanged:: 0.36\n"
				"     The returned segments now include interior rings (if any).\n")
		.def("get_exterior_ring_segments",
				&GPlatesApi::polygon_on_sphere_get_exterior_ring_arcs_view,
				"get_exterior_ring_segments()\n"
				"  Returns a *read-only* sequence of :class:`segments<GreatCircleArc>` in the *exterior* ring.\n"
				"\n"
				"  :rtype: a read-only sequence of GreatCircleArc\n"
				"\n"
				"  The following operations for accessing the great circle arcs in the returned "
				"read-only sequence are supported:\n"
				"\n"
				"  =========================== ============================================================================\n"
				"  Operation                   Result\n"
				"  =========================== ============================================================================\n"
				"  ``len(seq)``                number of segments in the exterior ring\n"
				"  ``for s in seq``            iterates over the segments *s* in the exterior ring\n"
				"  ``s in seq``                ``True`` if *s* is an exterior ring segment\n"
				"  ``s not in seq``            ``False`` if *s* is an exterior ring segment\n"
				"  ``seq[i]``                  the exterior ring segment at index *i*\n"
				"  ``seq[i:j]``                slice of exterior ring segments from *i* to *j* (a ``list``)\n"
				"  ``seq[i:j:k]``              slice of exterior ring segments from *i* to *j* with step *k* (a ``list``)\n"
				"  =========================== ============================================================================\n"
				"\n"
				"  .. note:: Between each adjacent pair of :class:`points<PointOnSphere>` in the exterior ring there is a\n"
				"     :class:`segment<GreatCircleArc>` such that the number of exterior ring points equals the number of exterior ring segments.\n"
				"\n"
				"  The following example demonstrates some uses of the above operations:\n"
				"  ::\n"
				"\n"
				"    polygon = pygplates.PolygonOnSphere(exterior_ring)\n"
				"    ...\n"
				"    exterior_ring_segments = polygon.get_exterior_ring_segments()\n"
				"    for segment in exterior_ring_segments:\n"
				"        if not segment.is_zero_length():\n"
				"            segment_midpoint_direction = segment.get_arc_direction(0.5)\n"
				"\n"
				"  .. note:: The :meth:`end point<GreatCircleArc.get_end_point>` of the last segment in the exterior ring is equal to the\n"
				"     :meth:`start point<GreatCircleArc.get_start_point>` of the first segment in the exterior ring.\n"
				"\n"
				"  .. note:: The returned sequence is *read-only* and cannot be modified.\n"
				"\n"
				"  .. versionadded:: 0.36\n")
		.def("get_exterior_ring_points",
				&GPlatesApi::polygon_on_sphere_get_exterior_ring_points_view,
				"get_exterior_ring_points()\n"
				"  Returns a *read-only* sequence of :class:`points<PointOnSphere>` in the *exterior* ring.\n"
				"\n"
				"  :rtype: a read-only sequence of PointOnSphere\n"
				"\n"
				"  The following operations for accessing the points in the returned read-only sequence are supported:\n"
				"\n"
				"  ============================ ========================================================================\n"
				"  Operation                    Result\n"
				"  ============================ ========================================================================\n"
				"  ``len(seq)``                 number of points in the exterior ring\n"
				"  ``for p in seq``             iterates over the points *p* in the exterior ring\n"
				"  ``p in seq``                 ``True`` if *p* is an exterior ring point\n"
				"  ``p not in seq``             ``False`` if *p* is an exterior ring point\n"
				"  ``seq[i]``                   the exterior ring point at index *i*\n"
				"  ``seq[i:j]``                 slice of exterior ring points from *i* to *j* (a ``list``)\n"
				"  ``seq[i:j:k]``               slice of exterior ring points from *i* to *j* with step *k* (a ``list``)\n"
				"  ============================ ========================================================================\n"
				"\n"
				"  In ``p in seq``, *p* can be a :class:`PointOnSphere`, a :class:`LatLonPoint`, or a (latitude,longitude) or (x,y,z) sequence, and\n"
				"  is compared as :class:`PointOnSphere` describes.\n"
				"\n"
				"  The following example demonstrates some uses of the above operations:\n"
				"  ::\n"
				"\n"
				"    polygon = pygplates.PolygonOnSphere(exterior_ring)\n"
				"    ...\n"
				"    exterior_ring_points = polygon.get_exterior_ring_points()\n"
				"    for point in exterior_ring_points:\n"
				"        print(point)\n"
				"\n"
				"  .. note:: The returned sequence is *read-only* and cannot be modified.\n"
				"\n"
				"  .. versionadded:: 0.36\n")
		.def("get_number_of_interior_rings",
				&GPlatesMaths::PolygonOnSphere::number_of_interior_rings,
				"get_number_of_interior_rings()\n"
				"  Returns the number of interior rings.\n"
				"\n"
				"  :rtype: int\n"
				"\n"
				"  If there are no interior rings then ``0`` is returned.\n"
				"\n"
				"  .. versionadded:: 0.36\n")
		.def("get_interior_ring_segments",
				&GPlatesApi::polygon_on_sphere_get_interior_ring_arcs_view,
				(bp::arg("interior_ring_index")),
				"get_interior_ring_segments(interior_ring_index)\n"
				"  Returns a *read-only* sequence of :class:`segments<GreatCircleArc>` in the *interior* ring "
				"at the specified interior ring index.\n"
				"\n"
				"  :param interior_ring_index: Index of interior ring (must be less than :meth:`get_number_of_interior_rings`).\n"
				"  :type interior_ring_index: int\n"
				"  :rtype: a read-only sequence of GreatCircleArc\n"
				"  :raises IndexError: if *interior_ring_index* is not less than :meth:`get_number_of_interior_rings`\n"
				"\n"
				"  The following operations for accessing the great circle arcs in the returned "
				"read-only sequence are supported:\n"
				"\n"
				"  =========================== ================================================================================\n"
				"  Operation                   Result\n"
				"  =========================== ================================================================================\n"
				"  ``len(seq)``                number of segments in the interior ring\n"
				"  ``for s in seq``            iterates over the segments *s* in the interior ring\n"
				"  ``s in seq``                ``True`` if *s* is a segment in the interior ring\n"
				"  ``s not in seq``            ``False`` if *s* is a segment in the interior ring\n"
				"  ``seq[i]``                  the interior ring's segment at index *i*\n"
				"  ``seq[i:j]``                slice of the interior ring's segments from *i* to *j* (a ``list``)\n"
				"  ``seq[i:j:k]``              slice of the interior ring's segments from *i* to *j* with step *k* (a ``list``)\n"
				"  =========================== ================================================================================\n"
				"\n"
				"  .. note:: Between each adjacent pair of :class:`points<PointOnSphere>` in the interior ring there is a\n"
				"     :class:`segment<GreatCircleArc>` such that the number of points in the interior ring equals its number of segments.\n"
				"\n"
				"  The following example demonstrates some uses of the above operations:\n"
				"  ::\n"
				"\n"
				"    polygon = pygplates.PolygonOnSphere(exterior_ring, [interior_ring_0, interior_ring_1])\n"
				"    ...\n"
				"    for interior_ring_index in range(polygon.get_number_of_interior_rings()):\n"
				"        interior_ring_segments = polygon.get_interior_ring_segments(interior_ring_index)\n"
				"        for segment in interior_ring_segments:\n"
				"            if not segment.is_zero_length():\n"
				"                segment_midpoint_direction = segment.get_arc_direction(0.5)\n"
				"\n"
				"  .. note:: The :meth:`end point<GreatCircleArc.get_end_point>` of the last segment in an interior ring is equal to the\n"
				"     :meth:`start point<GreatCircleArc.get_start_point>` of the first segment in that interior ring.\n"
				"\n"
				"  .. note:: The returned sequence is *read-only* and cannot be modified.\n"
				"\n"
				"  .. versionadded:: 0.36\n")
		.def("get_interior_ring_points",
				&GPlatesApi::polygon_on_sphere_get_interior_ring_points_view,
				(bp::arg("interior_ring_index")),
				"get_interior_ring_points(interior_ring_index)\n"
				"  Returns a *read-only* sequence of :class:`points<PointOnSphere>` in the *interior* ring "
				"at the specified interior ring index.\n"
				"\n"
				"  :param interior_ring_index: Index of interior ring (must be less than :meth:`get_number_of_interior_rings`).\n"
				"  :type interior_ring_index: int\n"
				"  :rtype: a read-only sequence of PointOnSphere\n"
				"  :raises IndexError: if *interior_ring_index* is not less than :meth:`get_number_of_interior_rings`\n"
				"\n"
				"  The following operations for accessing the points in the returned read-only sequence are supported:\n"
				"\n"
				"  ============================ ==========================================================================\n"
				"  Operation                    Result\n"
				"  ============================ ==========================================================================\n"
				"  ``len(seq)``                 number of points in the interior ring\n"
				"  ``for p in seq``             iterates over the points *p* in the interior ring\n"
				"  ``p in seq``                 ``True`` if *p* is a point in the interior ring\n"
				"  ``p not in seq``             ``False`` if *p* is a point in the interior ring\n"
				"  ``seq[i]``                   the interior ring's point at index *i*\n"
				"  ``seq[i:j]``                 slice of interior ring's points from *i* to *j* (a ``list``)\n"
				"  ``seq[i:j:k]``               slice of interior ring's points from *i* to *j* with step *k* (a ``list``)\n"
				"  ============================ ==========================================================================\n"
				"\n"
				"  In ``p in seq``, *p* can be a :class:`PointOnSphere`, a :class:`LatLonPoint`, or a (latitude,longitude) or (x,y,z) sequence, and\n"
				"  is compared as :class:`PointOnSphere` describes.\n"
				"\n"
				"  The following example demonstrates some uses of the above operations:\n"
				"  ::\n"
				"\n"
				"    polygon = pygplates.PolygonOnSphere(exterior_ring, [interior_ring_0, interior_ring_1])\n"
				"    ...\n"
				"    for interior_ring_index in range(polygon.get_number_of_interior_rings()):\n"
				"        interior_ring_points = polygon.get_interior_ring_points(interior_ring_index)\n"
				"        for point in interior_ring_points:\n"
				"            print(point)\n"
				"\n"
				"  .. note:: The returned sequence is *read-only* and cannot be modified.\n"
				"\n"
				"  .. versionadded:: 0.36\n")
		.def("get_arc_length",
				&GPlatesMaths::PolygonOnSphere::get_arc_length,
				"get_arc_length()\n"
				"  Returns the total arc length of this polygon (in radians) including the exterior ring "
				"and all interiors rings (if any).\n"
				"\n"
				"  :rtype: float\n"
				"\n"
				"  | This is the sum of the arc lengths of the exterior ring and all interior rings (if any).\n"
				"  | To convert to distance, multiply the result by the Earth radius (see :class:`Earth`).\n")
		.def("get_area",
				&GPlatesMaths::PolygonOnSphere::get_area,
				"get_area()\n"
				"  Returns the area of this polygon on a sphere of unit radius (steradians, or square radians).\n"
				"\n"
				"  :rtype: float\n"
				"\n"
				"  The area is essentially the absolute value of the :meth:`signed area<get_signed_area>`. It is the area of the polygon's\n"
				"  interior, the same interior as :meth:`is_point_in_polygon` (each ring's smaller side), so a polygon whose rings don't cross\n"
				"  themselves has an area of at most half the sphere (2*pi steradians).\n"
				"\n"
				"  To convert the area from steradians (square radians) to square kms, multiply by the square of the\n"
				"  :class:`Earth's radius<Earth>`:\n"
				"  ::\n"
				"\n"
				"    area_in_square_kms = polygon.get_area() * pygplates.Earth.mean_radius_in_kms**2\n"
				"\n"
				"  .. note:: The interior rings reduce the absolute area of the exterior ring (regardless of their orientation) because they are\n"
				"     holes in the polygon. That is exact when the interior rings are inside the exterior ring and don't overlap each other.\n"
				"     Otherwise the area differs from the region :meth:`is_point_in_polygon` counts as inside, which includes the part of an\n"
				"     interior ring outside the exterior ring, and the overlap of two interior rings.\n"
				"\n"
				"  .. versionchanged:: 1.1\n"
				"     The area of the polygon's smaller side, even if it wraps round the globe "
				"(see :meth:`is_point_in_polygon`).\n")
		.def("get_signed_area",
				&GPlatesMaths::PolygonOnSphere::get_signed_area,
				bp::return_value_policy<bp::copy_const_reference>(),
				"get_signed_area()\n"
				"  Returns the *signed* area of this polygon (on a sphere of unit radius).\n"
				"\n"
				"  :rtype: float\n"
				"\n"
				"  If this polygon is clockwise (when viewed from above the surface of the sphere) then the returned area will be negative,\n"
				"  otherwise it will be positive. Clockwise means that the exterior ring goes clockwise round the polygon's interior, which is the\n"
				"  ring's smaller side (see :meth:`is_point_in_polygon`). However if you only want to determine the orientation of this polygon\n"
				"  then :meth:`get_orientation` is more efficient than comparing the sign of the area.\n"
				"\n"
				"  To convert to *signed* area on the Earth's surface, multiply the result by the "
				"Earth radius squared (see :class:`Earth`).\n"
				"\n"
				"  .. note:: The interior rings reduce the absolute area of the exterior ring (regardless of their orientation) because they are\n"
				"     holes in the polygon. So if the signed area of exterior ring is positive then any interior rings will reduce that, and if\n"
				"     it's negative then any interior rings will make it less negative. That is exact only when the interior rings are inside the\n"
				"     exterior ring and don't overlap each other (see :meth:`get_area`).\n"
				"\n"
				"  .. seealso:: :meth:`get_area`\n"
				"\n"
				"  .. versionchanged:: 1.1\n"
				"     The signed area of the polygon's smaller side, even if it wraps round the globe "
				"(see :meth:`is_point_in_polygon`).\n")
		.def("get_orientation",
				&GPlatesMaths::PolygonOnSphere::get_orientation,
				"get_orientation()\n"
				"  Returns whether this polygon is clockwise or counter-clockwise.\n"
				"\n"
				"  :rtype: PolygonOnSphere.Orientation\n"
				"\n"
				"  If this polygon is clockwise (when viewed from above the surface of the sphere) then *PolygonOnSphere.Orientation.clockwise* is\n"
				"  returned, otherwise *PolygonOnSphere.Orientation.counter_clockwise* is returned.\n"
				"\n"
				"  ::\n"
				"\n"
				"    if polygon.get_orientation() == pygplates.PolygonOnSphere.Orientation.clockwise:\n"
				"      print('Orientation is clockwise')\n"
				"    else:\n"
				"      print('Orientation is counter-clockwise')\n"
				"\n"
				"  Clockwise means that the exterior ring goes clockwise round the polygon's interior, which is the ring's smaller side (see\n"
				"  :meth:`is_point_in_polygon`).\n"
				"\n"
				"  .. note:: The orientation is determined by the sign of the :meth:`signed area<get_signed_area>` (with an optimization to make it\n"
				"     more efficient in most cases).\n"
				"\n"
				"  .. versionchanged:: 1.1\n"
				"     The orientation round the polygon's smaller side, even if it wraps round the globe "
				"(see :meth:`is_point_in_polygon`).\n")
		.def("is_point_in_polygon",
				&GPlatesApi::polygon_on_sphere_is_point_in_polygon,
				(bp::arg("point")),
				"is_point_in_polygon(point)\n"
				"  Determines whether the specified point lies within the interior of this polygon.\n"
				"\n"
				"  :param point: the point to be tested\n"
				"  :type point: PointOnSphere, or LatLonPoint, or sequence (latitude,longitude) in degrees or (x,y,z)\n"
				"  :rtype: bool\n"
				"\n"
				"  Test if a (latitude, longitude) point is inside a polygon:\n"
				"\n"
				"  ::\n"
				"\n"
				"    if polygon.is_point_in_polygon((latitude, longitude)):\n"
				"      ...\n"
				"\n"
				"  .. note:: If a polygon has one or more non-intersecting interior rings contained fully within its exterior ring and the test\n"
				"     point is inside any interior ring then the test point is considered to be *outside* the polygon. This is because the interior\n"
				"     rings subtract area from the exterior ring.\n"
				"\n"
				"  A point on the polygon's outline, or within about 9 metres (1.4e-6 radians) of it, is *inside*. So a point on a boundary shared\n"
				"  by two adjacent polygons (eg, two topological plates) is inside both.\n"
				"\n"
				"  A point is inside the polygon if it is inside an odd number of the polygon's rings (exterior and interior alike). So the order\n"
				"  (clockwise or counter-clockwise) of a ring's points does not matter, and in a polygon whose interior ring crosses its exterior\n"
				"  ring, the part of the interior ring outside the exterior ring is inside the polygon.\n"
				"\n"
				"  The inside of a ring is its smaller side, the side with less than half the area of the sphere, even if the ring wraps round the\n"
				"  globe. So a polygon cannot cover more than half the sphere: a ring round a larger region means the region outside it. A ring\n"
				"  that halves the sphere (to within about 1e-8 steradians, as four points on the equator do) has its inside to its left, so\n"
				"  reversing its points swaps its inside and outside. In a ring that crosses itself, a region is inside if the number of times the\n"
				"  ring winds round it differs by an odd number from the ring's average winding number, rounded to the nearest whole number. So in\n"
				"  a ring that crosses itself only slightly (with a small twist or loop), every lobe is inside, whichever way it is wound.\n"
				"\n"
				"  .. versionchanged:: 1.1\n"
				"     The inside of each ring is its smaller side. Previously it was the side away from the antipode of\n"
				"     :meth:`get_boundary_centroid`, so a ring that wraps round the globe could be inside out.\n")
		.def("partition",
				&GPlatesApi::polygon_on_sphere_partition,
				(bp::arg("geometry"),
						bp::arg("partitioned_geometries_inside") = bp::object()/*Py_None*/,
						bp::arg("partitioned_geometries_outside") = bp::object()/*Py_None*/,
						bp::arg("sliver_width_threshold_radians") = boost::optional<double>()),
				"partition(geometry, [partitioned_geometries_inside], [partitioned_geometries_outside], "
				"[sliver_width_threshold_radians])\n"
				"  Partition a geometry into optional inside/outside lists of partitioned geometry pieces.\n"
				"\n"
				"  :param geometry: the geometry to be partitioned\n"
				"  :type geometry: GeometryOnSphere\n"
				"  :param partitioned_geometries_inside: optional list of geometries partitioned *inside* this polygon (note that the list is *not*\n"
				"    cleared first)\n"
				"  :type partitioned_geometries_inside: list of GeometryOnSphere, or None\n"
				"  :param partitioned_geometries_outside: optional list of geometries partitioned *outside* this polygon (note that the list is\n"
				"    *not* cleared first)\n"
				"  :type partitioned_geometries_outside: list of GeometryOnSphere, or None\n"
				"  :param sliver_width_threshold_radians: a cut polygon's pieces narrower than this are dropped (see below); defaults to about 9\n"
				"    metres on the Earth, and zero keeps every piece\n"
				"  :type sliver_width_threshold_radians: float, or None\n"
				"  :rtype: PolygonOnSphere.PartitionResult\n"
				"  :raises PartitionError: if cutting *geometry* by this polygon finds no consistent result (whether or not the lists are\n"
				"    specified)\n"
				"  :raises ValueError: if *sliver_width_threshold_radians* is negative or NaN\n"
				"  :raises TypeError: if *partitioned_geometries_inside* or *partitioned_geometries_outside* is "
				"specified but is not a ``list``\n"
				"\n"
				"  The returned result is:\n"
				"\n"
				"  * *PolygonOnSphere.PartitionResult.inside*: if *geometry* is entirely *inside* this polygon, or\n"
				"  * *PolygonOnSphere.PartitionResult.outside*: if *geometry* is entirely *outside* this polygon, or\n"
				"  * *PolygonOnSphere.PartitionResult.intersecting*: if *geometry* *intersects* this polygon.\n"
				"\n"
				"  If *partitioned_geometries_inside* is specified then it must be a ``list`` and any part of *geometry* inside this polygon is\n"
				"  added to it. So if *PolygonOnSphere.PartitionResult.inside* is returned this means *geometry* is added and if\n"
				"  *PolygonOnSphere.PartitionResult.intersecting* is returned this means the partitioned parts of *geometry* inside this polygon\n"
				"  are added.\n"
				"\n"
				"  If *partitioned_geometries_outside* is specified then if must be a ``list`` and any part of *geometry* outside this polygon is\n"
				"  added to it. So if *PolygonOnSphere.PartitionResult.outside* is returned this means *geometry* is added and if\n"
				"  *PolygonOnSphere.PartitionResult.intersecting* is returned this means the partitioned parts of *geometry* outside this polygon\n"
				"  are added.\n"
				"\n"
				"  .. note:: Partitioning :class:`point<PointOnSphere>` geometries returns only *PolygonOnSphere.PartitionResult.inside* or\n"
				"     *PolygonOnSphere.PartitionResult.outside*.\n"
				"\n"
				"  If a partitioned :class:`multi-point<MultiPointOnSphere>` contains points both inside and outside this polygon then\n"
				"  *PolygonOnSphere.PartitionResult.intersecting* is returned. In this case the points *inside* are added as a single\n"
				"  :class:`MultiPointOnSphere` to *partitioned_geometries_inside* (if specified) and the points *outside* are added as a single\n"
				"  :class:`MultiPointOnSphere` to *partitioned_geometries_outside* (if specified).\n"
				"\n"
				"  A :class:`polygon<PolygonOnSphere>` geometry that intersects this polygon is cut into polygons, with interior rings where the\n"
				"  pieces need them. The interior rings of both polygons take part in the cut: for example, a polygon geometry surrounding this\n"
				"  polygon is partitioned into this polygon's region *inside* and, *outside*, the polygon geometry with a hole where this polygon\n"
				"  is. For a polygon *geometry*, ``geometry.intersection(polygon)`` and ``geometry.difference(polygon)`` return the polygons this\n"
				"  adds *inside* and *outside* (see :meth:`intersection` and :meth:`difference`).\n"
				"\n"
				"  Where either polygon's rings cross each other or themselves (an invalid polygon, which :meth:`is_point_in_polygon` reads by\n"
				"  parity), the pieces follow that reading: rings of a piece that cross each other are kept in one polygon, so no two pieces\n"
				"  overlap (but, rarely, within a few hundred metres of where the rings meet). An interior ring of such a piece can then lie partly\n"
				"  or wholly outside its exterior ring, its :meth:`get_area` is its exterior ring's area less its interior rings' (not the area\n"
				"  :meth:`is_point_in_polygon` covers; for a ring that crosses itself, a bow-tie say, the lobes' areas cancel), and it is not\n"
				"  dropped as a sliver (below).\n"
				"\n"
				"  A cut polygon's pieces narrower than *sliver_width_threshold_radians* are dropped, as a\n"
				"  :meth:`PlatePartitioner<PlatePartitioner.__init__>` drops them: a piece's width is twice its area over its perimeter (on a\n"
				"  sphere of unit radius), a sliver hole is dropped and its piece fills it, and if this leaves nothing on one side then *geometry*\n"
				"  is entirely on the other (and *geometry* itself is added to that list). The default is ``1.4142e-6`` radians (about 9 metres on\n"
				"  the Earth), the distance within which two outlines count as touching, so that only pieces thinner than the cut can resolve are\n"
				"  dropped; :class:`PlatePartitioner`'s default is ten times that. Zero keeps every piece, so that the pieces cover the polygon\n"
				"  exactly however thin some are:\n"
				"  ::\n"
				"\n"
				"    result = polygon.partition(geometry, inside, outside, sliver_width_threshold_radians=0)\n"
				"\n"
				"  A geometry that only touches this polygon (from inside or outside), runs along its outline, or is identical to it, is not cut:\n"
				"  it is entirely *inside* or *outside*, and *geometry* itself is added to the corresponding list. A\n"
				"  :class:`polyline<PolylineOnSphere>` running along this polygon's outline is *inside*.\n"
				"\n"
				"  .. versionchanged:: 1.1\n"
				"     A polygon geometry that intersects this polygon is partitioned into polygons (previously polylines), and the interior rings\n"
				"     of both polygons take part. A geometry that only touches this polygon, or runs along its outline, is no longer split there.\n"
				"     :class:`PartitionError` is raised if the cut is inconsistent. Added the *sliver_width_threshold_radians* argument.\n"
				"\n"
				"  Test if a polyline is entirely inside a polygon:\n"
				"\n"
				"  ::\n"
				"\n"
				"    if polygon.partition(polyline) == pygplates.PolygonOnSphere.PartitionResult.inside:\n"
				"      ...\n"
				"\n"
				"  Find the bits of a polyline that are outside a group of continental polygons:\n"
				"\n"
				"  ::\n"
				"\n"
				"    # Start with the original polyline to partition.\n"
				"    oceanic_polylines = [polyline]\n"
				"\n"
				"    for continental_polygon in continental_polygons:\n"
				"        # Iterate over the polylines that are outside the continental polygons processed so far.\n"
				"        current_oceanic_polylines = oceanic_polylines\n"
				"        # The new list of polylines will also be outside the current continental polygon.\n"
				"        oceanic_polylines = []\n"
				"        for current_oceanic_polyline in current_oceanic_polylines:\n"
				"            continental_polygon.partition(current_oceanic_polyline, partitioned_geometries_outside=oceanic_polylines)\n"
				"\n"
				"    # The final result is in 'oceanic_polylines'.\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_polygon_partitioning` in the *Primer* documentation.\n")
		.def("intersection",
				&GPlatesApi::polygon_on_sphere_intersection,
				(bp::arg("other_polygon"),
						bp::arg("sliver_width_threshold_radians") = boost::optional<double>()),
				"intersection(other_polygon, [sliver_width_threshold_radians])\n"
				"  Return the region inside both this polygon and *other_polygon*, as polygons.\n"
				"\n"
				"  :param other_polygon: the polygon to intersect with this polygon\n"
				"  :type other_polygon: PolygonOnSphere\n"
				"  :param sliver_width_threshold_radians: pieces narrower than this are dropped (see below); defaults to about 9 metres on the\n"
				"    Earth, and zero keeps every piece\n"
				"  :type sliver_width_threshold_radians: float, or None\n"
				"  :returns: the polygons covering the region inside both polygons, or an empty list if there is "
				"none\n"
				"  :rtype: list of PolygonOnSphere\n"
				"  :raises PartitionError: if overlaying the two polygons finds no consistent result\n"
				"  :raises ValueError: if *sliver_width_threshold_radians* is negative or NaN\n"
				"\n"
				"  The polygons returned have interior rings where the region needs them, and do not overlap each other (they can touch at points).\n"
				"  Where both polygons are valid, each is valid by the OGC simple features rules (as shapely expects): no ring passes through a\n"
				"  point twice, and each polygon's interior is one connected piece, so a region that a hole would divide (touching the outer ring\n"
				"  at two points) is returned as separate polygons. (Outlines nearer than about 9 metres to each other without touching can still\n"
				"  give a ring that touches itself.) The interior rings of both polygons take part: for example, the intersection of a polygon with\n"
				"  a hole and a smaller polygon inside it that covers the hole is the smaller polygon with the same hole.\n"
				"\n"
				"  This is partitioning: ``other_polygon.partition(polygon, inside, outside)`` adds the polygons returned by\n"
				"  ``polygon.intersection(other_polygon)`` to *inside*, and those returned by ``polygon.difference(other_polygon)`` to *outside*\n"
				"  (see :meth:`partition` and :meth:`difference`). So two polygons that only touch (along an edge, or at points) do not intersect,\n"
				"  and if this polygon lies entirely inside *other_polygon* (or only touches its outline from inside) then this polygon itself is\n"
				"  returned.\n"
				"\n"
				"  Where either polygon's rings cross each other or themselves (an invalid polygon, which :meth:`is_point_in_polygon` reads by\n"
				"  parity), the polygons returned follow that reading, as in :meth:`partition`: rings of a returned polygon can then cross each\n"
				"  other, and its :meth:`get_area` is not the area :meth:`is_point_in_polygon` covers.\n"
				"\n"
				"  Pieces narrower than *sliver_width_threshold_radians* are dropped, as in :meth:`partition`: a piece's width is twice its area\n"
				"  over its perimeter (on a sphere of unit radius), and a sliver hole is dropped and its polygon fills it. The default is\n"
				"  ``1.4142e-6`` radians (about 9 metres on the Earth), the distance within which two outlines count as touching.\n"
				"\n"
				"  Print the area of a continental polygon on each plate it overlaps:\n"
				"\n"
				"  ::\n"
				"\n"
				"    for plate_polygon in plate_polygons:\n"
				"        area = sum(piece.get_area() for piece in continental_polygon.intersection(plate_polygon))\n"
				"        if area > 0:\n"
				"            print(area * pygplates.Earth.mean_radius_in_kms**2)\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_polygon_set_operations` in the *Primer* documentation.\n"
				"\n"
				"  .. versionadded:: 1.1\n")
		.def("union",
				&GPlatesApi::polygon_on_sphere_union,
				(bp::arg("other_polygon"),
						bp::arg("sliver_width_threshold_radians") = boost::optional<double>()),
				"union(other_polygon, [sliver_width_threshold_radians])\n"
				"  Return the region inside this polygon or *other_polygon* (or both), as polygons.\n"
				"\n"
				"  :param other_polygon: the polygon to unite with this polygon\n"
				"  :type other_polygon: PolygonOnSphere\n"
				"  :param sliver_width_threshold_radians: pieces and holes narrower than this are dropped (see below); defaults to about 9 metres\n"
				"    on the Earth, and zero keeps every piece\n"
				"  :type sliver_width_threshold_radians: float, or None\n"
				"  :returns: the polygons covering the region inside either polygon\n"
				"  :rtype: list of PolygonOnSphere\n"
				"  :raises PartitionError: if an outer ring of the union would enclose more than a hemisphere, or if overlaying the two polygons\n"
				"    finds no consistent result\n"
				"  :raises ValueError: if *sliver_width_threshold_radians* is negative or NaN\n"
				"\n"
				"  Polygons that overlap, or share an edge, are merged into one polygon; polygons apart from each other, or touching only at\n"
				"  points, are returned separately. Where the merged polygon encloses a gap between the two (a hole) narrower than\n"
				"  *sliver_width_threshold_radians*, that sliver hole is dropped and the polygon fills it; a gap that is not enclosed is never\n"
				"  closed.\n"
				"\n"
				"  Each ring of a polygon bounds its smaller side (see :meth:`is_point_in_polygon`), so a ring cannot enclose more than a\n"
				"  hemisphere. A union whose outer ring would (two large polygons that overlap, say) raises :class:`PartitionError`.\n"
				"\n"
				"  See :meth:`intersection` for the polygons' validity, for polygons whose rings cross, and for "
				"slivers.\n"
				"\n"
				"  ::\n"
				"\n"
				"    merged_polygons = polygon.union(other_polygon)\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_polygon_set_operations` in the *Primer* documentation.\n"
				"\n"
				"  .. versionadded:: 1.1\n")
		.def("difference",
				&GPlatesApi::polygon_on_sphere_difference,
				(bp::arg("other_polygon"),
						bp::arg("sliver_width_threshold_radians") = boost::optional<double>()),
				"difference(other_polygon, [sliver_width_threshold_radians])\n"
				"  Return the region inside this polygon but outside *other_polygon*, as polygons.\n"
				"\n"
				"  :param other_polygon: the polygon to remove from this polygon\n"
				"  :type other_polygon: PolygonOnSphere\n"
				"  :param sliver_width_threshold_radians: pieces narrower than this are dropped; defaults to about 9 metres on the Earth, and zero\n"
				"    keeps every piece\n"
				"  :type sliver_width_threshold_radians: float, or None\n"
				"  :returns: the polygons covering the region inside this polygon and outside *other_polygon*, or "
				"an empty list if there is none\n"
				"  :rtype: list of PolygonOnSphere\n"
				"  :raises PartitionError: if overlaying the two polygons finds no consistent result\n"
				"  :raises ValueError: if *sliver_width_threshold_radians* is negative or NaN\n"
				"\n"
				"  Together with :meth:`intersection`, this partitions this polygon by *other_polygon*:\n"
				"  ``other_polygon.partition(polygon, inside, outside)`` adds the polygons returned by ``polygon.difference(other_polygon)`` to\n"
				"  *outside*. So if the two polygons are apart, or only touch, this polygon itself is returned. Where *other_polygon* lies inside\n"
				"  this polygon, the difference has a hole.\n"
				"\n"
				"  See :meth:`intersection` for the polygons' validity, for polygons whose rings cross, and for "
				"slivers.\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_polygon_set_operations` in the *Primer* documentation.\n"
				"\n"
				"  .. versionadded:: 1.1\n")
		.def("symmetric_difference",
				&GPlatesApi::polygon_on_sphere_symmetric_difference,
				(bp::arg("other_polygon"),
						bp::arg("sliver_width_threshold_radians") = boost::optional<double>()),
				"symmetric_difference(other_polygon, [sliver_width_threshold_radians])\n"
				"  Return the region inside exactly one of this polygon and *other_polygon*, as polygons.\n"
				"\n"
				"  :param other_polygon: the other polygon\n"
				"  :type other_polygon: PolygonOnSphere\n"
				"  :param sliver_width_threshold_radians: pieces and holes narrower than this are dropped; defaults to about 9 metres on the Earth,\n"
				"    and zero keeps every piece\n"
				"  :type sliver_width_threshold_radians: float, or None\n"
				"  :returns: the polygons covering the region inside one polygon and outside the other, or an "
				"empty list if there is none\n"
				"  :rtype: list of PolygonOnSphere\n"
				"  :raises PartitionError: if an outer ring of the result would enclose more than a hemisphere, or if overlaying the two polygons\n"
				"    finds no consistent result\n"
				"  :raises ValueError: if *sliver_width_threshold_radians* is negative or NaN\n"
				"\n"
				"  The region is the two differences, ``polygon.difference(other_polygon)`` and ``other_polygon.difference(polygon)``, merged where\n"
				"  they share an edge: two polygons that share an edge without overlapping give one polygon, their union. As for :meth:`union`, a\n"
				"  result whose outer ring would enclose more than a hemisphere raises :class:`PartitionError`.\n"
				"\n"
				"  See :meth:`intersection` for the polygons' validity, for polygons whose rings cross, and for "
				"slivers.\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_polygon_set_operations` in the *Primer* documentation.\n"
				"\n"
				"  .. versionadded:: 1.1\n")
		.def("get_boundary_centroid",
				&GPlatesApi::polygon_on_sphere_get_boundary_centroid,
				"get_boundary_centroid()\n"
				"  Returns the *boundary* centroid of this polygon.\n"
				"\n"
				"  :rtype: PointOnSphere\n"
				"\n"
				"  The *boundary* centroid is calculated as a weighted average of the mid-points of the :class:`great circle arcs<GreatCircleArc>`\n"
				"  of the *exterior* ring of this polygon with weighting proportional to the individual arc lengths. The *interior* rings are\n"
				"  ignored. If that average is zero (for example, for an exterior ring around a whole great circle) then the first point of the\n"
				"  exterior ring is returned.\n"
				"\n"
				"  Note that if you want a centroid closer to the centre-of-mass of the polygon interior then use :meth:`get_interior_centroid`\n"
				"  instead.\n")
		.def("get_interior_centroid",
				&GPlatesApi::polygon_on_sphere_get_interior_centroid,
				"get_interior_centroid()\n"
				"  Returns the *interior* centroid of this polygon.\n"
				"\n"
				"  :rtype: PointOnSphere\n"
				"\n"
				"  The *interior* centroid is the centre of mass of the polygon's interior (the same interior as :meth:`is_point_in_polygon`),\n"
				"  projected onto the sphere. The interior rings change it because they are holes in the polygon and essentially cut out the\n"
				"  internal area of the exterior ring. It is exact for a polygon wider than about 0.01 radians. For a smaller polygon it is a\n"
				"  weighted average of the centroids of the spherical triangles formed by the polygon's :class:`great circle arcs<GreatCircleArc>`\n"
				"  and :meth:`get_boundary_centroid`.\n"
				"\n"
				"  This centroid is useful when the centre-of-mass of the polygon interior is desired. For example, the *interior* centroid of a\n"
				"  bottom-heavy, pear-shaped polygon will be closer to the bottom of the polygon than :meth:`get_boundary_centroid`.\n"
				"\n"
				"  .. versionchanged:: 1.1\n"
				"     Exact for a polygon wider than about 0.01 radians (previously it used the triangle approximation for every polygon, which is\n"
				"     off by up to about 0.3 degrees for a polygon one radian across), and of the polygon's smaller side, even if it wraps round\n"
				"     the globe.\n")
		.def("get_centroid",
				&GPlatesApi::polygon_on_sphere_get_interior_centroid,
				"get_centroid()\n"
				"  Returns the centroid of this polygon (equivalent to calling :meth:`get_interior_centroid`).\n"
				"\n"
				"  :rtype: PointOnSphere\n"
				"\n"
				"  .. seealso:: :meth:`get_interior_centroid`\n"
				"\n"
				"  .. versionadded:: 0.36\n")
		.def("to_tessellated",
				&GPlatesApi::polygon_on_sphere_to_tessellated,
				(bp::arg("tessellate_radians")),
				"to_tessellated(tessellate_radians)\n"
				"  Returns a new polygon that is a tessellated version of this polygon.\n"
				"\n"
				"  :param tessellate_radians: maximum tessellation angle (in radians)\n"
				"  :type tessellate_radians: float\n"
				"  :rtype: PolygonOnSphere\n"
				"  :raises ValueError: if *tessellate_radians* is negative, zero or NaN, or less than about 1.5e-9 (where the number of points\n"
				"    would no longer fit a 32-bit integer)\n"
				"\n"
				"  Adjacent points (in the returned tessellated polygon) are separated by no more than *tessellate_radians* on the globe. The\n"
				"  number of points grows as *tessellate_radians* shrinks, without limit: 1e-6 gives about 175,000 points for every 10 degrees of\n"
				"  length.\n"
				"\n"
				"  Create a polygon tessellated to 2 degrees:\n"
				"  ::\n"
				"\n"
				"    tessellated_polygon = polygon.to_tessellated(math.radians(2))\n"
				"\n"
				"  .. note:: Since a *PolygonOnSphere* is immutable it cannot be modified. Which is why a new (tessellated) *PolygonOnSphere* is\n"
				"     returned.\n"
				"\n"
				"  .. note:: The distance between adjacent points (in each tessellated ring) will not be exactly *uniform*. This is because each\n"
				"     :class:`segment<GreatCircleArc>` in the original polygon is tessellated to the nearest integer number of points (that keeps\n"
				"     that segment under the threshold) and hence each original *segment* will have a slightly different tessellation angle.\n"
				"\n"
				"  .. seealso:: :meth:`to_uniform_points`\n")
		.def("to_uniform_points",
				&GPlatesApi::polygon_on_sphere_to_uniform_points,
				(bp::arg("point_spacing_radians"),
						bp::arg("first_point_spacing_radians") = 0.0,
						bp::arg("return_segment_informations") = false),
				"to_uniform_points(point_spacing_radians, [first_point_spacing_radians=0.0], [return_segment_informations=False])\n"
				"  Returns a sequence of points uniformly spaced along each ring of this polygon.\n"
				"\n"
				"  :param point_spacing_radians: spacing between points within a ring (in radians)\n"
				"  :type point_spacing_radians: float\n"
				"  :param first_point_spacing_radians: Spacing of first uniform point in each ring from the ring's first vertex (in radians). By\n"
				"    default the first uniform point in each ring *coincides* with the ring's first vertex. Ideally this is non-negative (but, for\n"
				"    example, if it's slightly negative then the first uniform point in each ring will be slightly off its first arc near its start\n"
				"    point but still on its great circle).\n"
				"  :type first_point_spacing_radians: float\n"
				"  :param return_segment_informations: whether to also return information about the polygon segment that each uniform point is on -\n"
				"    default is ``False``\n"
				"  :type return_segment_informations: bool\n"
				"  :returns: list of points, or (if *return_segment_informations* is ``True``) a 2-tuple containing a list of points and a list of\n"
				"    segment informations (which are 2-tuples identifying the index of the :class:`segment <GreatCircleArc>` containing the point,\n"
				"    and where the point is located *on* that segment in the range [0,1], or below 0 for a first point that a negative\n"
				"    *first_point_spacing_radians* puts before its segment's start)\n"
				"  :rtype: list[PointOnSphere], or tuple[list[PointOnSphere], list[tuple[int, float]]]\n"
				"  :raises ValueError: if *point_spacing_radians* is not positive (including NaN), or *first_point_spacing_radians* is NaN or\n"
				"    negative infinity\n"
				"\n"
				"  The number of points grows as *point_spacing_radians* shrinks, without limit: 1e-6 gives about 175,000 points for every 10\n"
				"  degrees of length.\n"
				"\n"
				"  .. note:: | The distance (along a polygon ring) between the last uniform point of a ring and the last vertex of the ring (also\n"
				"              its first vertex) can be less than *point_spacing_radians* (since the length of the ring minus\n"
				"              *first_point_spacing_radians* might not be an integer multiple of *point_spacing_radians*).\n"
				"            | And if the first uniform point of a ring was added at the ring's first vertex location (ie,\n"
				"              *first_point_spacing_radians* is zero) and the last uniform point of the ring is at the same location (ie, the\n"
				"              ring's first/last vertex location), due to the ring's length being an integer multiple of *point_spacing_radians*,\n"
				"              then the last uniform point is not added.\n"
				"\n"
				"  .. note:: | If *first_point_spacing_radians* is greater than a ring's length then no uniform points will be generated for that\n"
				"              ring.\n"
				"            | And if the ring's length is zero and *first_point_spacing_radians* is zero then a single uniform point will be\n"
				"              generated for that ring.\n"
				"\n"
				"  Create points uniformly spaced by 1 degree along a polygon starting 0.5 degrees from the first vertex of each ring:\n"
				"  ::\n"
				"\n"
				"    uniform_points = polygon.to_uniform_points(\n"
				"        math.radians(1),\n"
				"        first_point_spacing_radians = math.radians(0.5))\n"
				"\n"
				"  Next, we extend the above example by associating a segment normal (from great circle arc) with each uniform point (noting that\n"
				"  segments come from the exterior ring and any interior rings since :meth:`get_segments` includes all segments):\n"
				"  ::\n"
				"\n"
				"    uniform_points, uniform_point_segment_informations = polygon.to_uniform_points(\n"
				"        math.radians(1),\n"
				"        first_point_spacing_radians = math.radians(0.5),\n"
				"        return_segment_informations = True)\n"
				"\n"
				"    # Each uniform point is on a segment, so retrieve a segment normal for each point.\n"
				"    # We end up with a list of normals (with a list length equal to the number of uniform points).\n"
				"    polygon_segments = polygon.get_segments()\n"
				"    uniform_point_normals = [polygon_segments[segment_index].get_great_circle_normal()\n"
				"        for segment_index, _ in uniform_point_segment_informations]\n"
				"\n"
				"  .. seealso:: :meth:`to_tessellated`\n"
				"\n"
				"  .. versionadded:: 0.47\n")
		.def("__iter__",
				bp::range(
						&GPlatesMaths::PolygonOnSphere::vertex_begin,
						&GPlatesMaths::PolygonOnSphere::vertex_end))
		.def("__len__", &GPlatesMaths::PolygonOnSphere::number_of_vertices)
		.def("__contains__", &GPlatesApi::polygon_on_sphere_contains_point)
		.def("__getitem__", &GPlatesApi::polygon_on_sphere_get_item)
		// Due to the numerical tolerance in comparisons we cannot make hashable.
		// Make unhashable, with no *equality* comparison operators (we explicitly define them)...
		.def(GPlatesApi::NoHashDefVisitor(false, true))
		.def(bp::self == bp::self)
		.def(bp::self != bp::self)
	;

	// Register to/from Python conversions of non_null_intrusive_ptr<> including const/non-const and boost::optional.
	GPlatesApi::PythonConverterUtils::register_all_conversions_for_non_null_intrusive_ptr<GPlatesMaths::PolygonOnSphere>();


	// An enumeration for use with python class PolygonOnSphere.
	//
	// Note: We used to nest this inside class PolygonOnSphere by 'bp::scope'ing PolygonOnSphere's bp::class_.
	//       However pickle was then unable to find it because the type was still recorded as 'pygplates.Orientation'
	//       instead of 'pygplates.PolygonOnSphere.Orientation'. So now we define it at the module level, so pickle
	//       can find it, and explicitly add a 'Orientation' attribute to 'PolygonOnSphere' for pygplates users.
	bp::enum_<GPlatesMaths::PolygonOrientation::Orientation>(
			"PolygonOnSphereOrientation",
			"The orientation of a polygon ring, as viewed from above the globe.\n"
			"\n"
			"  Returned by :meth:`PolygonOnSphere.get_orientation` and accepted wherever a polygon orientation can be forced (for example\n"
			"  :meth:`ReconstructSnapshot.export_reconstructed_geometries`). Also available as ``PolygonOnSphere.Orientation``.\n"
			"\n"
			"  ============================================ ==============\n"
			"  Value                                        Description\n"
			"  ============================================ ==============\n"
			"  PolygonOnSphereOrientation.clockwise         The ring winds clockwise.\n"
			"  PolygonOnSphereOrientation.counter_clockwise The ring winds counter-clockwise.\n"
			"  ============================================ ==============\n")
			.value("clockwise", GPlatesMaths::PolygonOrientation::CLOCKWISE)
			.value("counter_clockwise", GPlatesMaths::PolygonOrientation::COUNTERCLOCKWISE);
	// Nest enumeration within python class PolygonOnSphere (as 'PolygonOnSphere.Orientation').
	bp::scope().attr("PolygonOnSphere").attr("Orientation") = bp::scope().attr("PolygonOnSphereOrientation");

	// Enable boost::optional<GPlatesMaths::PolygonOrientation::Orientation> to be passed to and from python.
	GPlatesApi::PythonConverterUtils::register_optional_conversion<GPlatesMaths::PolygonOrientation::Orientation>();

	// An enumeration for use with python class PolygonOnSphere.
	//
	// Note: We used to nest this inside class PolygonOnSphere by 'bp::scope'ing PolygonOnSphere's bp::class_.
	//       However pickle was then unable to find it because the type was still recorded as 'pygplates.PartitionResult'
	//       instead of 'pygplates.PolygonOnSphere.PartitionResult'. So now we define it at the module level, so pickle
	//       can find it, and explicitly add a 'PartitionResult' attribute to 'PolygonOnSphere' for pygplates users.
	bp::enum_<GPlatesMaths::PolygonPartitioner::Result>(
			"PolygonOnSpherePartitionResult",
			"The result of :meth:`partitioning <PolygonOnSphere.partition>` a geometry with a polygon.\n"
			"\n"
			"  Also available as ``PolygonOnSphere.PartitionResult``.\n"
			"\n"
			"  =========================================== ==============\n"
			"  Value                                       Description\n"
			"  =========================================== ==============\n"
			"  PolygonOnSpherePartitionResult.inside       The geometry is entirely inside the polygon.\n"
			"  PolygonOnSpherePartitionResult.outside      The geometry is entirely outside the polygon.\n"
			"  PolygonOnSpherePartitionResult.intersecting The geometry crosses the polygon boundary, so parts of it are inside and parts are\n"
			"                                              outside.\n"
			"  =========================================== ==============\n")
			.value("inside", GPlatesMaths::PolygonPartitioner::GEOMETRY_INSIDE)
			.value("outside", GPlatesMaths::PolygonPartitioner::GEOMETRY_OUTSIDE)
			.value("intersecting", GPlatesMaths::PolygonPartitioner::GEOMETRY_INTERSECTING);
	// Nest enumeration within python class PolygonOnSphere (as 'PolygonOnSphere.PartitionResult').
	bp::scope().attr("PolygonOnSphere").attr("PartitionResult") = bp::scope().attr("PolygonOnSpherePartitionResult");

	// Enable boost::optional<GPlatesMaths::PolygonPartitioner::Result> to be passed to and from python.
	GPlatesApi::PythonConverterUtils::register_optional_conversion<GPlatesMaths::PolygonPartitioner::Result>();
}


void
export_geometries_on_sphere()
{
	export_geometry_on_sphere();

	export_point_on_sphere();
	export_multi_point_on_sphere();
	export_polyline_on_sphere();
	export_polygon_on_sphere();
}
