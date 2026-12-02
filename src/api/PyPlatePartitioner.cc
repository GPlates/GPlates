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
#include <vector>
#include <boost/foreach.hpp>
#include <boost/optional.hpp>

#include "PyPlatePartitioner.h"

#include "PythonConverterUtils.h"
#include "PythonExtractUtils.h"
#include "PythonHashDefVisitor.h"

#include "app-logic/PartitionFeatureGeometries.h"
#include "app-logic/ReconstructedFeatureGeometry.h"
#include "app-logic/ReconstructionGeometry.h"
#include "app-logic/ReconstructMethodRegistry.h"
#include "app-logic/ResolvedTopologicalBoundary.h"
#include "app-logic/ResolvedTopologicalNetwork.h"
#include "app-logic/ScalarCoverageFeatureProperties.h"

#include "global/GPlatesAssert.h"
#include "global/python.h"

#include "maths/MathsUtils.h"

#include "model/FeatureHandle.h"

#include "property-values/GmlDataBlockCoordinateList.h"

#include "property-values/GeoTimeInstant.h"


namespace bp = boost::python;


namespace GPlatesApi
{
	namespace
	{
		/**
		 * The cookie cutter's sliver filter width from *sliver_width_threshold_radians*: None means
		 * the default width, and zero turns the filter off.
		 */
		boost::optional<double>
		get_sliver_min_width(
				boost::optional<double> sliver_width_threshold_radians)
		{
			if (!sliver_width_threshold_radians)
			{
				return GPlatesAppLogic::GeometryCookieCutter::get_default_sliver_min_width();
			}
			if (!(*sliver_width_threshold_radians >= 0))  // negative, or NaN
			{
				PyErr_SetString(PyExc_ValueError, "The sliver width threshold cannot be negative or NaN.");
				bp::throw_error_already_set();
			}
			if (*sliver_width_threshold_radians <= 0)  // zero, after the test above
			{
				return boost::none;
			}
			return sliver_width_threshold_radians;
		}
	}


	PlatePartitionerWrapper
	plate_partitioner_create_from_features(
			FeatureCollectionSequenceFunctionArgument partitioning_features_argument,
			RotationModelFunctionArgument rotation_model_argument,
			const GPlatesPropertyValues::GeoTimeInstant &reconstruction_time,
			boost::optional<GPlatesApi::SortPartitioningPlates::Value> sort_partitioning_plates,
			boost::optional<GPlatesModel::integer_plate_id_type> anchor_plate_id,
			boost::optional<double> sliver_width_threshold_radians)
	{
		const boost::optional<double> sliver_min_width = get_sliver_min_width(sliver_width_threshold_radians);

		// Time must not be distant past/future.
		if (!reconstruction_time.is_real())
		{
			PyErr_SetString(PyExc_ValueError,
					"Time values cannot be distant-past (float('inf')) or distant-future (float('-inf')).");
			bp::throw_error_already_set();
		}

		// Get the partitioning feature collections and convert them to weak references.
		std::vector<GPlatesModel::FeatureCollectionHandle::non_null_ptr_type> partitioning_feature_collections;
		partitioning_features_argument.get_feature_collections(partitioning_feature_collections);

		std::vector<GPlatesModel::FeatureCollectionHandle::weak_ref> partitioning_feature_collection_refs;
		BOOST_FOREACH(
				GPlatesModel::FeatureCollectionHandle::non_null_ptr_type partitioning_feature_collection,
				partitioning_feature_collections)
		{
			partitioning_feature_collection_refs.push_back(partitioning_feature_collection->reference());
		}

		// Determine grouping/sorting of partitioning plates.
		bool group_networks_then_boundaries_then_static_polygons = false;
		boost::optional<GPlatesAppLogic::GeometryCookieCutter::SortPlates> sort_plates;
		if (sort_partitioning_plates)
		{
			switch (sort_partitioning_plates.get())
			{
			case GPlatesApi::SortPartitioningPlates::BY_PARTITION_TYPE:
				group_networks_then_boundaries_then_static_polygons = true;
				break;

			case GPlatesApi::SortPartitioningPlates::BY_PARTITION_TYPE_THEN_PLATE_ID:
				group_networks_then_boundaries_then_static_polygons = true;
				sort_plates = GPlatesAppLogic::GeometryCookieCutter::SORT_BY_PLATE_ID;
				break;

			case GPlatesApi::SortPartitioningPlates::BY_PARTITION_TYPE_THEN_PLATE_AREA:
				group_networks_then_boundaries_then_static_polygons = true;
				sort_plates = GPlatesAppLogic::GeometryCookieCutter::SORT_BY_PLATE_AREA;
				break;

			case GPlatesApi::SortPartitioningPlates::BY_PLATE_ID:
				sort_plates = GPlatesAppLogic::GeometryCookieCutter::SORT_BY_PLATE_ID;
				break;

			case GPlatesApi::SortPartitioningPlates::BY_PLATE_AREA:
				sort_plates = GPlatesAppLogic::GeometryCookieCutter::SORT_BY_PLATE_AREA;
				break;

			default:
				// Shouldn't get here.
				GPlatesGlobal::Abort(GPLATES_ASSERTION_SOURCE);
				break;
			}
		}

		GPlatesAppLogic::ReconstructMethodRegistry reconstruct_method_registry;

		// Extract the rotation model from the function argument and adapt it to a new one that has
		// 'anchor_plate_id' as its default (which if none, then uses default anchor plate of extracted
		// rotation model instead). This ensures we reconstruct/resolve the partitioning plates, and
		// later reverse reconstruct (if reconstruction time is not present day), using the correct
		// anchor plate.
		RotationModel::non_null_ptr_type rotation_model = RotationModel::create(
				rotation_model_argument.get_rotation_model(),
				1/*reconstruction_tree_cache_size*/,
				anchor_plate_id);

		return PlatePartitionerWrapper(
				boost::shared_ptr<GPlatesAppLogic::GeometryCookieCutter>(
						new GPlatesAppLogic::GeometryCookieCutter(
								reconstruction_time.value(),
								reconstruct_method_registry,
								partitioning_feature_collection_refs,
								rotation_model->get_reconstruction_tree_creator(),
								group_networks_then_boundaries_then_static_polygons,
								sort_plates,
								GPlatesMaths::PolygonOnSphere::ADAPTIVE,
								sliver_min_width)),
				rotation_model,
				partitioning_features_argument);
	}


	PlatePartitionerWrapper
	plate_partitioner_create_from_reconstruction_geometries(
			bp::object partitioning_plates, // Any python sequence (eg, list, tuple).
			RotationModelFunctionArgument rotation_model_argument,
			boost::optional<GPlatesApi::SortPartitioningPlates::Value> sort_partitioning_plates,
			boost::optional<GPlatesModel::integer_plate_id_type> anchor_plate_id,
			boost::optional<double> sliver_width_threshold_radians)
	{
		const boost::optional<double> sliver_min_width = get_sliver_min_width(sliver_width_threshold_radians);

		const char *partitioning_plates_type_error_string = "Expected a sequence of ReconstructionGeometry";

		// Copy partitioning plate objects into a vector.
		// We'll store these Python objects to ensure the features they reference stay alive.
		std::vector<bp::object> partitioning_plate_objects_vector;
		PythonExtractUtils::extract_iterable(
				partitioning_plate_objects_vector,
				partitioning_plates,
				partitioning_plates_type_error_string);

		// Convert partitioning plate objects into reconstruction geometries.
		std::vector<GPlatesAppLogic::ReconstructionGeometry::non_null_ptr_type> partitioning_plates_vector;
		BOOST_FOREACH(const bp::object &partitioning_plate_object, partitioning_plate_objects_vector)
		{
			bp::extract<GPlatesAppLogic::ReconstructionGeometry::non_null_ptr_type> extract_partitioning_plate(
					partitioning_plate_object);
			if (!extract_partitioning_plate.check())
			{
				PyErr_SetString(PyExc_TypeError, partitioning_plates_type_error_string);
				boost::python::throw_error_already_set();
			}

			partitioning_plates_vector.push_back(extract_partitioning_plate());
		}

		// If there happen to be no partitioning plates then default the reconstruction time to zero.
		const double reconstruction_time = !partitioning_plates_vector.empty()
				? partitioning_plates_vector[0]->get_reconstruction_time()
				: 0;

		// Make sure all reconstruction times are the same.
		for (unsigned int n = 1; n < partitioning_plates_vector.size(); ++n)
		{
			GPlatesGlobal::Assert<DifferentTimesInPartitioningPlatesException>(
					GPlatesMaths::are_geo_times_approximately_equal(
							partitioning_plates_vector[n]->get_reconstruction_time(),
							reconstruction_time),
					GPLATES_ASSERTION_SOURCE);
		}

		// Determine grouping/sorting of partitioning plates.
		bool group_networks_then_boundaries_then_static_polygons = false;
		boost::optional<GPlatesAppLogic::GeometryCookieCutter::SortPlates> sort_plates;
		if (sort_partitioning_plates)
		{
			switch (sort_partitioning_plates.get())
			{
			case GPlatesApi::SortPartitioningPlates::BY_PARTITION_TYPE:
				group_networks_then_boundaries_then_static_polygons = true;
				break;

			case GPlatesApi::SortPartitioningPlates::BY_PARTITION_TYPE_THEN_PLATE_ID:
				group_networks_then_boundaries_then_static_polygons = true;
				sort_plates = GPlatesAppLogic::GeometryCookieCutter::SORT_BY_PLATE_ID;
				break;

			case GPlatesApi::SortPartitioningPlates::BY_PARTITION_TYPE_THEN_PLATE_AREA:
				group_networks_then_boundaries_then_static_polygons = true;
				sort_plates = GPlatesAppLogic::GeometryCookieCutter::SORT_BY_PLATE_AREA;
				break;

			case GPlatesApi::SortPartitioningPlates::BY_PLATE_ID:
				sort_plates = GPlatesAppLogic::GeometryCookieCutter::SORT_BY_PLATE_ID;
				break;

			case GPlatesApi::SortPartitioningPlates::BY_PLATE_AREA:
				sort_plates = GPlatesAppLogic::GeometryCookieCutter::SORT_BY_PLATE_AREA;
				break;

			default:
				// Shouldn't get here.
				GPlatesGlobal::Abort(GPLATES_ASSERTION_SOURCE);
				break;
			}
		}

		// Extract the rotation model from the function argument and adapt it to a new one that has
		// 'anchor_plate_id' as its default (which if none, then uses default anchor plate of extracted
		// rotation model instead). It'll be used to reverse reconstruct (if reconstruction time is not
		// present day), and so must use the anchor plate that the partitioning plates were
		// reconstructed/resolved with.
		RotationModel::non_null_ptr_type rotation_model = RotationModel::create(
				rotation_model_argument.get_rotation_model(),
				1/*reconstruction_tree_cache_size*/,
				anchor_plate_id);

		return PlatePartitionerWrapper(
				boost::shared_ptr<GPlatesAppLogic::GeometryCookieCutter>(
						new GPlatesAppLogic::GeometryCookieCutter(
								reconstruction_time,
								partitioning_plates_vector,
								group_networks_then_boundaries_then_static_polygons,
								sort_plates,
								GPlatesMaths::PolygonOnSphere::ADAPTIVE,
								sliver_min_width)),
				rotation_model,
				boost::none,
				partitioning_plate_objects_vector);
	}

	bool
	plate_partitioner_partition_geometry(
			const GPlatesAppLogic::GeometryCookieCutter &plate_partitioner,
			bp::object geometry_object,
			bp::object partitioned_inside_geometries_object,
			bp::object partitioned_outside_geometries_object)
	{
		// Partitioned inside/outside lists may or may not get used.
		boost::optional<GPlatesAppLogic::GeometryCookieCutter::partition_seq_type> partitioned_inside_geometries_storage;
		boost::optional<GPlatesAppLogic::GeometryCookieCutter::partitioned_geometry_seq_type> partitioned_outside_geometries_storage;
		boost::optional<GPlatesAppLogic::GeometryCookieCutter::partition_seq_type &> partitioned_inside_geometries;
		boost::optional<GPlatesAppLogic::GeometryCookieCutter::partitioned_geometry_seq_type &> partitioned_outside_geometries;
		boost::optional<bp::list> partitioned_inside_geometries_list;
		boost::optional<bp::list> partitioned_outside_geometries_list;

		if (partitioned_inside_geometries_object != bp::object()/*Py_None*/)
		{
			bp::extract<bp::list> extract_partitioned_inside_geometries_list(partitioned_inside_geometries_object);
			if (!extract_partitioned_inside_geometries_list.check())
			{
				PyErr_SetString(PyExc_TypeError, "Expecting a list or None for 'partitioned_inside_geometries'");
				bp::throw_error_already_set();
			}
			partitioned_inside_geometries_storage = GPlatesAppLogic::GeometryCookieCutter::partition_seq_type();
			partitioned_inside_geometries = partitioned_inside_geometries_storage.get();
			partitioned_inside_geometries_list = extract_partitioned_inside_geometries_list();
		}

		if (partitioned_outside_geometries_object != bp::object()/*Py_None*/)
		{
			bp::extract<bp::list> extract_partitioned_outside_geometries_list(partitioned_outside_geometries_object);
			if (!extract_partitioned_outside_geometries_list.check())
			{
				PyErr_SetString(PyExc_TypeError, "Expecting a list or None for 'partitioned_outside_geometries'");
				bp::throw_error_already_set();
			}
			partitioned_outside_geometries_storage = GPlatesAppLogic::GeometryCookieCutter::partitioned_geometry_seq_type();
			partitioned_outside_geometries = partitioned_outside_geometries_storage.get();
			partitioned_outside_geometries_list = extract_partitioned_outside_geometries_list();
		}

		//
		// Partition the geometry.
		//
		// 'geometry_object' is either:
		//   1) a GeometryOnSphere, or
		//   2) a sequence of GeometryOnSphere's.
		//

		bool geometry_inside_any_partitions = false;

		bp::extract<GPlatesMaths::GeometryOnSphere::non_null_ptr_to_const_type> extract_geometry(geometry_object);
		if (extract_geometry.check())
		{
			GPlatesMaths::GeometryOnSphere::non_null_ptr_to_const_type geometry = extract_geometry();

			geometry_inside_any_partitions = plate_partitioner.partition_geometry(
					geometry,
					partitioned_inside_geometries,
					partitioned_outside_geometries);
		}
		else
		{
			std::vector<GPlatesMaths::GeometryOnSphere::non_null_ptr_to_const_type> geometries;
			PythonExtractUtils::extract_iterable(
					geometries,
					geometry_object,
					"Expected a GeometryOnSphere, or an iterable of GeometryOnSphere");

			geometry_inside_any_partitions = plate_partitioner.partition_geometries(
					geometries,
					partitioned_inside_geometries,
					partitioned_outside_geometries);
		}

		//
		// Populate inside/output partitioned geometry lists if requested.
		//

		if (partitioned_inside_geometries)
		{
			// Append the inside geometry partitions to the caller's list.
			BOOST_FOREACH(
					const GPlatesAppLogic::GeometryCookieCutter::Partition &partitioned_inside_geometry,
					partitioned_inside_geometries.get())
			{
				// Each partition contains a list of geometries inside the partition's reconstruction geometry.
				bp::list partitioned_geometries_list;

				GPlatesAppLogic::GeometryCookieCutter::partitioned_geometry_seq_type::const_iterator partitioned_geoms_iter =
						partitioned_inside_geometry.partitioned_geometries.begin();
				GPlatesAppLogic::GeometryCookieCutter::partitioned_geometry_seq_type::const_iterator partitioned_geoms_end =
						partitioned_inside_geometry.partitioned_geometries.end();
				for ( ; partitioned_geoms_iter != partitioned_geoms_end; ++partitioned_geoms_iter)
				{
					GPlatesMaths::GeometryOnSphere::non_null_ptr_to_const_type partitioned_geom =
							partitioned_geoms_iter->geometry;

					partitioned_geometries_list.append(partitioned_geom);
				}

				// Append a 2-tuple containing the partitioning reconstruction geometry and partitioned list of geometries.
				partitioned_inside_geometries_list->append(
						bp::make_tuple(
								partitioned_inside_geometry.reconstruction_geometry,
								partitioned_geometries_list));
			}
		}

		if (partitioned_outside_geometries)
		{
			// Append the outside geometries to the caller's list.
			BOOST_FOREACH(
					const GPlatesAppLogic::GeometryCookieCutter::PartitionedGeometry &partitioned_outside_geometry,
					partitioned_outside_geometries.get())
			{
				partitioned_outside_geometries_list->append(partitioned_outside_geometry.geometry);
			}
		}

		return geometry_inside_any_partitions;
	}

	boost::optional<GPlatesAppLogic::ReconstructionGeometry::non_null_ptr_to_const_type>
	plate_partitioner_partition_point(
			const GPlatesAppLogic::GeometryCookieCutter &plate_partitioner,
			// There are from-python converters from LatLonPoint and sequence(latitude,longitude) and
			// sequence(x,y,z) to PointOnSphere so they will also get matched by this...
			const GPlatesMaths::PointOnSphere &point_on_sphere)
	{
		boost::optional<const GPlatesAppLogic::ReconstructionGeometry *> partitioning_reconstruction_geom =
				plate_partitioner.partition_point(point_on_sphere);
		if (!partitioning_reconstruction_geom)
		{
			return boost::none;
		}

		return GPlatesAppLogic::ReconstructionGeometry::non_null_ptr_to_const_type(
				partitioning_reconstruction_geom.get());
	}

	/**
	 * Returns the reconstruction time passed into constructor (used by pure Python API code).
	 */
	double
	plate_partitioner_get_reconstruction_time(
			const GPlatesAppLogic::GeometryCookieCutter &plate_partitioner)
	{
		return plate_partitioner.get_reconstruction_time();
	}

	/**
	 * Partitions every geometry property of @a feature, each with its scalar coverage if it has one
	 * (spherical-geometry.md section 5.4, by the same code as GPlates' Assign Plate IDs), for the
	 * pure Python API code of 'partition_features'.
	 *
	 * Returns a 2-tuple. Its first element is a list with, for each geometry property name, a
	 * 4-tuple: the property name, the name of its coverage's range property (or None), the pieces
	 * inside the partitioning plates as a list of (partitioning ReconstructionGeometry, list of
	 * pieces), and the pieces outside them all as a list; a piece is a geometry, or a (geometry,
	 * {ScalarType: list of float}) 2-tuple for a geometry with a coverage. A piece of an
	 * exterior-ring-only coverage (an older file's) has scalars for its exterior ring only, as Assign
	 * Plate IDs writes it. Its second element is the list of the positions of the properties
	 * partitioned, in the feature's order (a time-dependent geometry is partitioned only with a
	 * single time window containing the reconstruction time; any other is not among them).
	 */
	bp::tuple
	plate_partitioner_partition_feature_geometries(
			const PlatePartitionerWrapper &plate_partitioner,
			GPlatesModel::FeatureHandle::non_null_ptr_type feature)
	{
		std::vector<GPlatesModel::FeatureHandle::iterator> partitioned_properties;
		const boost::shared_ptr<const GPlatesAppLogic::PartitionFeatureUtils::PartitionedFeature> partitioned =
				GPlatesAppLogic::PartitionFeatureUtils::partition_feature(
						feature->reference(),
						*plate_partitioner.get_geometry_cookie_cutter(),
						false/*respect_feature_time_period*/,
						partitioned_properties);

		// The positions, in the feature's order of properties, of the properties partitioned (the
		// geometries and their coverages' ranges), for the caller to remove: as GPlates' Assign Plate
		// IDs removes them, so that the two agree on which are partitioned and which kept.
		bp::list partitioned_property_indices;
		unsigned int property_index = 0;
		for (GPlatesModel::FeatureHandle::iterator property_iter = feature->begin();
			property_iter != feature->end();
			++property_iter, ++property_index)
		{
			if (std::find(partitioned_properties.begin(), partitioned_properties.end(), property_iter) !=
					partitioned_properties.end())
			{
				partitioned_property_indices.append(property_index);
			}
		}

		// A piece: its geometry, with its coverage's scalars if it has a coverage.
		const auto to_python = [](
				const GPlatesAppLogic::PartitionFeatureUtils::PartitionedFeature::PartitionedGeometry &piece)
		{
			const bp::object geometry(piece.geometry_domain);
			if (!piece.geometry_range)
			{
				return geometry;
			}
			bp::dict scalars;
			for (const GPlatesPropertyValues::GmlDataBlockCoordinateList::non_null_ptr_to_const_type &element :
					*piece.geometry_range)
			{
				bp::list values;
				for (double value : element->get_coordinates())
				{
					values.append(value);
				}
				scalars[bp::object(element->get_value_object_type())] = values;
			}
			return bp::object(bp::make_tuple(geometry, scalars));
		};

		bp::list properties;
		if (!partitioned)
		{
			return bp::make_tuple(properties, partitioned_property_indices);
		}
		for (const auto &entry : partitioned->partitioned_geometry_properties)
		{
			const GPlatesAppLogic::PartitionFeatureUtils::PartitionedFeature::GeometryProperty &property =
					entry.second;

			bp::list inside;
			for (const GPlatesAppLogic::PartitionFeatureUtils::PartitionedFeature::Partition &partition :
					property.partitioned_inside_geometries)
			{
				bp::list pieces;
				for (const auto &piece : partition.partitioned_geometries)
				{
					pieces.append(to_python(piece));
				}
				inside.append(bp::make_tuple(partition.reconstruction_geometry, pieces));
			}
			bp::list outside;
			for (const auto &piece : property.partitioned_outside_geometries)
			{
				outside.append(to_python(piece));
			}

			// The range property name: the coverage's, or (with no coverage) the name a coverage of
			// the geometry would have, which 'Feature.set_geometry()' also replaces.
			namespace ScalarCoverage = GPlatesAppLogic::ScalarCoverageFeatureProperties;
			const boost::optional<GPlatesModel::PropertyName> range_property_name =
					property.range_property_name
							? property.range_property_name
							: ScalarCoverage::get_range_property_name_from_domain(
									property.domain_property_name);
			properties.append(
					bp::make_tuple(
							property.domain_property_name,
							range_property_name ? bp::object(range_property_name.get()) : bp::object(),
							inside,
							outside));
		}
		return bp::make_tuple(properties, partitioned_property_indices);
	}

	/**
	 * Returns the rotation model passed into constructor (used by pure Python API code).
	 */
	RotationModel::non_null_ptr_type
	plate_partitioner_get_rotation_model(
			const PlatePartitionerWrapper &plate_partitioner)
	{
		return plate_partitioner.get_rotation_model();
	}
}


void
export_plate_partitioner()
{
	// An enumeration nested within 'pygplates' (ie, current) module.
	bp::enum_<GPlatesApi::PartitionMethod::Value>(
			"PartitionMethod",
			"How a feature is partitioned when it overlaps one or more partitioning plates.\n"
			"\n"
			"  Accepted by :meth:`PlatePartitioner.partition_features` and :func:`partition_into_plates`.\n"
			"\n"
			"  ====================================== ==============\n"
			"  Value                                  Description\n"
			"  ====================================== ==============\n"
			"  PartitionMethod.split_into_plates      Split each feature into the partitioning plates, and into unpartitioned parts that are\n"
			"                                         outside all partitioning plates (if the plates do not have global coverage). For example, a\n"
			"                                         feature that overlaps two plates is cloned twice, each clone getting the part of the original\n"
			"                                         geometry inside its plate, and any part outside all plates becomes a third clone containing\n"
			"                                         the unpartitioned geometry. The partitioned clones have properties copied from their\n"
			"                                         partitioning plate features (as determined by *properties_to_copy*); the unpartitioned clone\n"
			"                                         has none copied.\n"
			"  PartitionMethod.most_overlapping_plate Do not split the feature; instead assign it to the single partitioning plate that most\n"
			"                                         overlaps its geometry. A feature that overlaps two plates is cloned once with its geometry\n"
			"                                         unmodified. Overlap is measured by the area of polygon geometry inside each plate, then by\n"
			"                                         the length of polyline geometry, then by the number of points (for a multi-point or point),\n"
			"                                         and multiple geometries in one feature are treated as one composite geometry. (Before\n"
			"                                         pyGPlates 1.1 a polygon was measured by its outline's length.) The clone has properties\n"
			"                                         copied from the most overlapping plate feature (as determined by *properties_to_copy*) if it\n"
			"                                         overlaps any plate, otherwise none.\n"
			"  ====================================== ==============\n"
			"\n"
			"  .. seealso:: :ref:`pygplates_primer_partition_methods` in the *Primer* documentation.\n")
			.value("split_into_plates", GPlatesApi::PartitionMethod::SPLIT_INTO_PLATES)
			.value("most_overlapping_plate", GPlatesApi::PartitionMethod::MOST_OVERLAPPING_PLATE);

	// Enable boost::optional<GPlatesApi::PartitionMethod::Value> to be passed to and from python.
	GPlatesApi::PythonConverterUtils::register_optional_conversion<GPlatesApi::PartitionMethod::Value>();


	// An enumeration nested within 'pygplates' (ie, current) module.
	bp::enum_<GPlatesApi::PartitionProperty::Value>(
			"PartitionProperty",
			"A property to copy from a partitioning plate's feature to each feature partitioned by it.\n"
			"\n"
			"  Used in the *properties_to_copy* argument of :meth:`PlatePartitioner.partition_features` and :func:`partition_into_plates`, where\n"
			"  each entry is one of these values or a :class:`PropertyName`.\n"
			"\n"
			"  ========================================= ==============\n"
			"  Value                                     Description\n"
			"  ========================================= ==============\n"
			"  PartitionProperty.reconstruction_plate_id The reconstruction plate ID. This is an alternative to specifying the property name\n"
			"                                            ``PropertyName.gpml_reconstruction_plate_id``, except where the partitioning feature has\n"
			"                                            no plate ID: then plate ID zero is copied, whereas with the property name nothing is\n"
			"                                            copied (and the partitioned feature keeps its own plate ID).\n"
			"  PartitionProperty.valid_time_period       The valid time period. This is an alternative to specifying the property name\n"
			"                                            ``PropertyName.gml_valid_time``, except where the partitioning feature has no valid time:\n"
			"                                            then all time (distant past to distant future) is copied, whereas with the property name\n"
			"                                            nothing is copied (and the partitioned feature keeps its own valid time).\n"
			"  PartitionProperty.valid_time_begin        Only the *begin* time of the partitioning feature's valid time period is copied (the *end*\n"
			"                                            time is unchanged). If the *begin* time is later than (has a smaller value than) the *end*\n"
			"                                            time then it is set to the *end* time. There is no equivalent way to specify this using a\n"
			"                                            :class:`PropertyName`.\n"
			"  PartitionProperty.valid_time_end          Only the *end* time of the partitioning feature's valid time period is copied (the *begin*\n"
			"                                            time is unchanged). If the *end* time is earlier than (has a larger value than) the\n"
			"                                            *begin* time then it is set to the *begin* time. There is no equivalent way to specify\n"
			"                                            this using a :class:`PropertyName`.\n"
			"  ========================================= ==============\n"
			"\n"
			"  .. seealso:: :ref:`pygplates_primer_partition_properties` in the *Primer* documentation.\n")
			.value("reconstruction_plate_id", GPlatesApi::PartitionProperty::RECONSTRUCTION_PLATE_ID)
			.value("valid_time_period", GPlatesApi::PartitionProperty::VALID_TIME_PERIOD)
			.value("valid_time_begin", GPlatesApi::PartitionProperty::VALID_TIME_BEGIN)
			.value("valid_time_end", GPlatesApi::PartitionProperty::VALID_TIME_END);

	// Enable boost::optional<GPlatesApi::PartitionProperty::Value> to be passed to and from python.
	GPlatesApi::PythonConverterUtils::register_optional_conversion<GPlatesApi::PartitionProperty::Value>();


	// An enumeration nested within 'pygplates' (ie, current) module.
	bp::enum_<GPlatesApi::PartitionReturn::Value>(
			"PartitionReturn",
			"How :meth:`PlatePartitioner.partition_features` and :func:`partition_into_plates` return the partitioned and unpartitioned features.\n"
			"\n"
			"  ====================================================== ==============\n"
			"  Value                                                  Return value\n"
			"  ====================================================== ==============\n"
			"  PartitionReturn.combined_partitioned_and_unpartitioned A single ``list`` of :class:`Feature` containing both the partitioned and the\n"
			"                                                         unpartitioned features: all the partitioned features, then all the\n"
			"                                                         unpartitioned features.\n"
			"  PartitionReturn.separate_partitioned_and_unpartitioned A 2-tuple whose first element is a ``list`` of the partitioned\n"
			"                                                         :class:`features <Feature>` and whose second element is a ``list`` of the\n"
			"                                                         unpartitioned features.\n"
			"  PartitionReturn.partitioned_groups_and_unpartitioned   A 2-tuple whose first element is a ``list`` of partitioned groups and whose\n"
			"                                                         second element is a ``list`` of the unpartitioned features. Each partitioned\n"
			"                                                         group is a 2-tuple of a :class:`partitioning plate <ReconstructionGeometry>`\n"
			"                                                         and a ``list`` of the features partitioned by that plate.\n"
			"  ====================================================== ==============\n"
			"\n"
			"  .. seealso:: :ref:`pygplates_primer_partition_return` in the *Primer* documentation.\n")
			.value("combined_partitioned_and_unpartitioned", GPlatesApi::PartitionReturn::COMBINED_PARTITIONED_AND_UNPARTITIONED)
			.value("separate_partitioned_and_unpartitioned", GPlatesApi::PartitionReturn::SEPARATE_PARTITIONED_AND_UNPARTITIONED)
			.value("partitioned_groups_and_unpartitioned", GPlatesApi::PartitionReturn::PARTITIONED_GROUPS_AND_UNPARTITIONED);

	// Enable boost::optional<GPlatesApi::PartitionProperty::Value> to be passed to and from python.
	GPlatesApi::PythonConverterUtils::register_optional_conversion<GPlatesApi::PartitionReturn::Value>();


	// An enumeration nested within 'pygplates' (ie, current) module.
	bp::enum_<GPlatesApi::SortPartitioningPlates::Value>(
			"SortPartitioningPlates",
			"The order in which partitioning plates are searched when partitioning.\n"
			"\n"
			"  Accepted by :meth:`PlatePartitioner() <PlatePartitioner.__init__>` and :func:`partition_into_plates`. The order matters when\n"
			"  partitioning plates overlap each other, because the first plate found to contain a geometry (or part of it) wins. Resolved\n"
			"  topologies do not tend to overlap, but reconstructed static polygons do (at reconstruction times other than present day), so their\n"
			"  order affects the result. Grouping by partition type searches resolved topological networks first, because they usually overlay the\n"
			"  resolved topological boundaries.\n"
			"\n"
			"  ======================================================== ==============\n"
			"  Value                                                    Description\n"
			"  ======================================================== ==============\n"
			"  SortPartitioningPlates.by_partition_type                 Group in order of resolved topological networks, then resolved topological\n"
			"                                                           boundaries, then reconstructed static polygons, with no sorting within each\n"
			"                                                           group (the ordering within each group is unchanged).\n"
			"  SortPartitioningPlates.by_partition_type_then_plate_id   Same as *by_partition_type*, but also sort by plate ID (from highest to\n"
			"                                                           lowest) within each group. This is the default because it always gives\n"
			"                                                           deterministic results.\n"
			"  SortPartitioningPlates.by_partition_type_then_plate_area Same as *by_partition_type*, but also sort by plate area (from highest to\n"
			"                                                           lowest) within each group.\n"
			"  SortPartitioningPlates.by_plate_id                       Sort by plate ID (from highest to lowest), with no grouping by partition\n"
			"                                                           type.\n"
			"  SortPartitioningPlates.by_plate_area                     Sort by plate area (from highest to lowest), with no grouping by partition\n"
			"                                                           type.\n"
			"  ======================================================== ==============\n"
			"\n"
			"  .. note:: To leave the partitioning plates in their original order, explicitly pass ``None`` (omitting the argument selects the\n"
			"     default).\n"
			"\n"
			"  Partitioning *points* is faster when plates are sorted by area, because a point is more likely to be found in a large plate first,\n"
			"  letting the remaining plates be skipped. Since resolved topologies do not tend to overlap, sorting them by area (rather than by\n"
			"  plate ID) still gives deterministic results (though less robustly, since editing a plate's geometry changes its area but not its\n"
			"  plate ID), so *by_partition_type_then_plate_area* is a good choice when partitioning many points into topological plates and\n"
			"  networks.\n"
			"\n"
			"  .. seealso:: :ref:`pygplates_primer_partition_sort_order` in the *Primer* documentation.\n")
			.value("by_partition_type", GPlatesApi::SortPartitioningPlates::BY_PARTITION_TYPE)
			.value("by_partition_type_then_plate_id", GPlatesApi::SortPartitioningPlates::BY_PARTITION_TYPE_THEN_PLATE_ID)
			.value("by_partition_type_then_plate_area", GPlatesApi::SortPartitioningPlates::BY_PARTITION_TYPE_THEN_PLATE_AREA)
			.value("by_plate_id", GPlatesApi::SortPartitioningPlates::BY_PLATE_ID)
			.value("by_plate_area", GPlatesApi::SortPartitioningPlates::BY_PLATE_AREA);

	// Enable boost::optional<GPlatesApi::SortPartitioningPlates::Value> to be passed to and from python.
	GPlatesApi::PythonConverterUtils::register_optional_conversion<GPlatesApi::SortPartitioningPlates::Value>();


	//
	// PlatePartitioner - docstrings in reStructuredText (see http://sphinx-doc.org/rest.html).
	//
	bp::class_<
			GPlatesAppLogic::GeometryCookieCutter,
			GPlatesApi::PlatePartitionerWrapper,
			boost::noncopyable>(
					"PlatePartitioner",
					"Partition features or geometries into plates.\n"
					"\n"
					"A plate partitioner holds a set of partitioning plates (reconstructed static polygons, resolved topological boundaries and\n"
					"resolved topological networks, and the rigid blocks of networks) at a single reconstruction time.\n"
					"\n"
					".. seealso:: :ref:`pygplates_primer_plate_partitioning` in the *Primer* documentation.\n",
					// We need this (even though "__init__" is defined) since
					// there is no publicly-accessible default constructor...
					bp::no_init)
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::plate_partitioner_create_from_reconstruction_geometries,
						bp::default_call_policies(),
						(bp::arg("partitioning_plates"),
								bp::arg("rotation_model"),
								bp::arg("sort_partitioning_plates") =
										GPlatesApi::SortPartitioningPlates::BY_PARTITION_TYPE_THEN_PLATE_ID,
								bp::arg("anchor_plate_id") =
										boost::optional<GPlatesModel::integer_plate_id_type>(),
								bp::arg("sliver_width_threshold_radians") = boost::optional<double>())),
				// General overloaded signature (must be in first overloaded 'def' - used by Sphinx)...
				"__init__(...)\n"
				"A *PlatePartitioner* object can be constructed in more than one way. The following applies to both ways...\n"
				"\n"
				"  The *sort_partitioning_plates* parameter determines the order in which the partitioning plates are searched. See\n"
				"  :class:`SortPartitioningPlates` for the sorting criteria of each value, and why the order matters when plates overlap.\n"
				"\n"
				"  .. note:: If you don't want to sort the partitioning plates (for example, if you have already sorted them) then you'll need to\n"
				"     explicitly specify ``None`` for the *sort_partitioning_plates* parameter (eg,\n"
				"     ``pygplates.PlatePartitioner(..., sort_partitioning_plates=None)``). This is because not specifying anything defaults to\n"
				"     *SortPartitioningPlates.by_partition_type_then_plate_id* (since this always gives deterministic partitioning results).\n"
				"\n"
				"  A cut can leave slivers: pieces of a polygon only metres wide, where its outline was digitised along a plate boundary. A piece\n"
				"  narrower than *sliver_width_threshold_radians* (twice its area over its perimeter, on a sphere of unit radius) is dropped, so\n"
				"  that it is not assigned the neighbouring plate. The default, ten times the distance within which two outlines count as touching,\n"
				"  is ``1.4142e-5`` radians (about 90 metres on the Earth); zero turns this off, so that the pieces cover the polygon exactly:\n"
				"  ::\n"
				"\n"
				"    plate_partitioner = pygplates.PlatePartitioner(..., sliver_width_threshold_radians=0)\n"
				"\n"
				"  .. note:: Only those reconstructed/resolved geometries that contain a *polygon* boundary are actually used for partitioning. For\n"
				"     :func:`resolved topologies<resolve_topologies>` this includes :class:`ResolvedTopologicalBoundary` and\n"
				"     :class:`ResolvedTopologicalNetwork`. For :func:`reconstructed geometries<reconstruct>`, a\n"
				"     :class:`ReconstructedFeatureGeometry` is only included if its reconstructed geometry is a :class:`PolygonOnSphere`.\n"
				"\n"
				"  .. note:: Each :meth:`rigid block <ResolvedTopologicalNetwork.get_rigid_blocks>` of a :class:`ResolvedTopologicalNetwork` is a\n"
				"     partitioning plate of its own (a :class:`ReconstructedFeatureGeometry`), and the network's polygon has the exterior rings of\n"
				"     its rigid blocks as holes. So a geometry inside a rigid block is partitioned into the block, not the network, and\n"
				"     :meth:`partition_features` copies properties (such as the plate ID) from the block's feature. See\n"
				"     :ref:`pygplates_primer_static_polygons_vs_topologies` in the *Primer* documentation.\n"
				"\n"
				"**A PlatePartitioner object can be constructed in the following ways...**\n"
				"\n"

				// Specific overload signature...
				"__init__(partitioning_plates, rotation_model, "
				"[sort_partitioning_plates=SortPartitioningPlates.by_partition_type_then_plate_id], "
				"[anchor_plate_id], [sliver_width_threshold_radians])\n"
				"  Create a partitioner from a sequence of reconstructed/resolved plates.\n"
				"\n"
				"  :param partitioning_plates: A sequence of reconstructed/resolved plates to partition with.\n"
				"  :type partitioning_plates: sequence of ReconstructionGeometry\n"
				"  :param rotation_model: A rotation model. Or a rotation feature collection, or a rotation filename, or a rotation feature, or a\n"
				"    sequence of rotation features, or a sequence of any combination of those four types.\n"
				"  :type rotation_model: FeatureCollection, or str, or os.PathLike, or Feature, or sequence of Feature, or sequence of any\n"
				"    combination of those four types, or RotationModel\n"
				"  :param sort_partitioning_plates: optional sort order of partitioning plates (defaults to\n"
				"    *SortPartitioningPlates.by_partition_type_then_plate_id*)\n"
				"  :type sort_partitioning_plates: SortPartitioningPlates, or None\n"
				"  :param anchor_plate_id: The anchored plate id that *partitioning_plates* were reconstructed/resolved with (and that is used to\n"
				"    reverse reconstruct in :meth:`partition_features`). Defaults to the default anchor plate of *rotation_model* (or zero if\n"
				"    *rotation_model* is not a :class:`RotationModel`).\n"
				"  :type anchor_plate_id: int, or None\n"
				"  :param sliver_width_threshold_radians: a cut polygon's pieces narrower than this are dropped (see above); defaults to about 90\n"
				"    metres on the Earth, and zero keeps every piece\n"
				"  :type sliver_width_threshold_radians: float, or None\n"
				"  :raises DifferentTimesInPartitioningPlatesError: if all partitioning plates do not have the same\n"
				"    :meth:`reconstruction times<ReconstructionGeometry.get_reconstruction_time>`\n"
				"  :raises ValueError: if *sliver_width_threshold_radians* is negative or NaN\n"
				"\n"
				"  The *partitioning_plates* sequence can be generated by :func:`reconstructing regular geological features<reconstruct>` and/or\n"
				"  :func:`resolving topological features<resolve_topologies>`.\n"
				"  ::\n"
				"\n"
				"    rotation_model = pygplates.RotationModel('rotations.rot')\n"
				"\n"
				"    resolved_topologies = []\n"
				"    pygplates.resolve_topologies('topologies.gpml', rotation_model, resolved_topologies, reconstruction_time=0)\n"
				"    \n"
				"    plate_partitioner = pygplates.PlatePartitioner(resolved_topologies, rotation_model)\n"
				"\n"
				"  .. note:: All partitioning plates should have been generated for the same reconstruction time otherwise\n"
				"     *DifferentTimesInPartitioningPlatesError* is raised.\n"
				"\n"
				"  .. note:: *rotation_model* should be the same rotation model used to reconstruct/resolve the partitioning plates. This enables\n"
				"     partitioned feature geometries to be reverse-reconstructed correctly in :meth:`partition_features` for non-zero\n"
				"     reconstruction times. For the same reason, *anchor_plate_id* should be the anchor plate used to reconstruct/resolve the\n"
				"     partitioning plates (for example, the *anchor_plate_id* of the :class:`TopologicalSnapshot` that resolved them).\n"
				"\n"
				"  .. versionchanged:: 0.44\n"
				"     Filenames can be `os.PathLike <https://docs.python.org/3/library/os.html#os.PathLike>`_ (such as\n"
				"     `pathlib.Path <https://docs.python.org/3/library/pathlib.html>`_) in addition to strings.\n"
				"\n"
				"  .. versionchanged:: 1.1\n"
				"     Added the *anchor_plate_id* and *sliver_width_threshold_radians* arguments.\n")
		//
		// NOTE: We define this *after* the '__init__' associated with 'plate_partitioner_create_from_reconstruction_geometries()'
		// because boost-python matches most recently defined functions first and this function has a tighter
		// match to its parameters (eg, doesn't have general bp::object arguments that match anything).
		//
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::plate_partitioner_create_from_features,
						bp::default_call_policies(),
						(bp::arg("partitioning_features"),
								bp::arg("rotation_model"),
								bp::arg("reconstruction_time") = GPlatesPropertyValues::GeoTimeInstant(0),
								bp::arg("sort_partitioning_plates") =
										GPlatesApi::SortPartitioningPlates::BY_PARTITION_TYPE_THEN_PLATE_ID,
								bp::arg("anchor_plate_id") =
										boost::optional<GPlatesModel::integer_plate_id_type>(),
								bp::arg("sliver_width_threshold_radians") = boost::optional<double>())),
				// Specific overload signature...
				"__init__(partitioning_features, rotation_model, [reconstruction_time=0], "
				"[sort_partitioning_plates=SortPartitioningPlates.by_partition_type_then_plate_id], "
				"[anchor_plate_id], [sliver_width_threshold_radians])\n"
				"  Create a partitioner by reconstructing/resolving plates from a sequence of plate features.\n"
				"\n"
				"  :param partitioning_features: A sequence of plate features to partition with.\n"
				"  :type partitioning_features: FeatureCollection, or str, or os.PathLike, or Feature, or sequence of Feature, or sequence of any\n"
				"    combination of those four types\n"
				"  :param rotation_model: A rotation model. Or a rotation feature collection, or a rotation filename, or a rotation feature, or a\n"
				"    sequence of rotation features, or a sequence of any combination of those four types.\n"
				"  :type rotation_model: FeatureCollection, or str, or os.PathLike, or Feature, or sequence of Feature, or sequence of any\n"
				"    combination of those four types, or RotationModel\n"
				"  :param reconstruction_time: the specific geological time to reconstruct/resolve the *partitioning_features* to (defaults to\n"
				"    zero)\n"
				"  :type reconstruction_time: float or GeoTimeInstant\n"
				"  :param sort_partitioning_plates: optional sort order of partitioning plates (defaults to\n"
				"    *SortPartitioningPlates.by_partition_type_then_plate_id*)\n"
				"  :type sort_partitioning_plates: SortPartitioningPlates, or None\n"
				"  :param anchor_plate_id: The anchored plate id used to reconstruct/resolve *partitioning_features* (and that is used to reverse\n"
				"    reconstruct in :meth:`partition_features`). Defaults to the default anchor plate of *rotation_model* (or zero if\n"
				"    *rotation_model* is not a :class:`RotationModel`).\n"
				"  :type anchor_plate_id: int, or None\n"
				"  :param sliver_width_threshold_radians: a cut polygon's pieces narrower than this are dropped (see above); defaults to about 90\n"
				"    metres on the Earth, and zero keeps every piece\n"
				"  :type sliver_width_threshold_radians: float, or None\n"
				"  :raises ValueError: if *reconstruction_time* is :meth:`distant past<GeoTimeInstant.is_distant_past>`,\n"
				"    :meth:`distant future<GeoTimeInstant.is_distant_future>` or NaN, or *sliver_width_threshold_radians* is negative or NaN\n"
				"\n"
				"  The partitioning plates are generated internally by :func:`reconstructing the regular geological features<reconstruct>` and\n"
				"  :func:`resolving the topological features<resolve_topologies>` in *partitioning_features* using the rotation model and optional\n"
				"  reconstruction time.\n"
				"\n"
				"  To create a plate partitioner suitable for partitioning present day geometries/features (ie, *reconstruction_time* is zero):\n"
				"  ::\n"
				"    \n"
				"    plate_partitioner = pygplates.PlatePartitioner('static_polygons.gpml', 'rotations.rot')\n"
				"\n"
				"  .. versionchanged:: 0.44\n"
				"     Filenames can be `os.PathLike <https://docs.python.org/3/library/os.html#os.PathLike>`_ (such as\n"
				"     `pathlib.Path <https://docs.python.org/3/library/pathlib.html>`_) in addition to strings.\n"
				"\n"
				"  .. versionchanged:: 1.1\n"
				"     Added the *anchor_plate_id* and *sliver_width_threshold_radians* arguments.\n")
		.def("partition_geometry",
				&GPlatesApi::plate_partitioner_partition_geometry,
				(bp::arg("geometry"),
						bp::arg("partitioned_inside_geometries") = bp::object()/*Py_None*/,
						bp::arg("partitioned_outside_geometries") = bp::object()/*Py_None*/),
				"partition_geometry(geometry, [partitioned_inside_geometries], [partitioned_outside_geometries])\n"
				"  Partitions one or more geometries into partitioning plates.\n"
				"\n"
				"  :param geometry: the geometry, or geometries, to partition\n"
				"  :type geometry: GeometryOnSphere, or iterable of GeometryOnSphere\n"
				"  :param partitioned_inside_geometries: optional list of geometries partitioned *inside* the partitioning plates (note that the\n"
				"    list is *not* cleared first)\n"
				"  :type partitioned_inside_geometries: list of 2-tuple "
				"(ReconstructionGeometry, list of GeometryOnSphere), or None\n"
				"  :param partitioned_outside_geometries: optional list of geometries partitioned *outside* all partitioning plates (note that the\n"
				"    list is *not* cleared first)\n"
				"  :type partitioned_outside_geometries: list of GeometryOnSphere, or None\n"
				"  :rtype: bool\n"
				"  :raises PartitionError: if cutting *geometry* by a partitioning plate finds no consistent "
				"result\n"
				"\n"
				"  If *geometry* is inside any partitioning plates (even partially) then ``True`` is returned and the inside parts of *geometry*\n"
				"  are appended to *partitioned_inside_geometries* (if specified) and the outside parts appended to\n"
				"  *partitioned_outside_geometries* (if specified). Otherwise ``False`` is returned and *geometry* is appended to\n"
				"  *partitioned_outside_geometries* (if specified).\n"
				"\n"
				"  *geometry* is assumed to be at the reconstruction time of this plate partitioner (the time of the partitioning plates), and in\n"
				"  the reference frame of its anchor plate (the *anchor_plate_id* it was created with). It is *not* reconstructed before testing\n"
				"  for overlap/intersection with the partitioning plates.\n"
				"\n"
				"  .. note:: Each element in *partitioned_inside_geometries* is a 2-tuple consisting of a partitioning\n"
				"     :class:`ReconstructionGeometry` (a reconstructed static polygon, a resolved topological boundary or network, or a network's\n"
				"     rigid block) and a list of the :class:`geometry<GeometryOnSphere>` pieces partitioned into it (note that these pieces can\n"
				"     come from multiple input geometries if *geometry* is an iterable). In contrast, *partitioned_outside_geometries* is simply a\n"
				"     list of :class:`geometries<GeometryOnSphere>` outside all partitioning plates.\n"
				"\n"
				"  A polygon geometry that intersects a partitioning plate is cut into polygons (with interior rings where needed), and the pieces\n"
				"  outside one plate are cut by the next. A geometry that only touches a plate is not cut there. See\n"
				"  :meth:`PolygonOnSphere.partition` for more details.\n"
				"\n"
				"  .. versionchanged:: 1.1\n"
				"     A polygon geometry is partitioned into polygons (previously polylines), and a geometry that only touches a plate is no longer\n"
				"     split there.\n"
				"\n"
				"  To find the length of a polyline partitioned inside all reconstructed static polygons:\n"
				"  ::\n"
				"\n"
				"    polyline_to_partition = pygplates.PolylineOnSphere(...)\n"
				"    polyline_inside_length = 0\n"
				"\n"
				"    plate_partitioner = pygplates.PlatePartitioner('static_polygons.gpml', 'rotations.rot')\n"
				"    partitioned_inside_geometries = []\n"
				"    if plate_partitioner.partition_geometry(polyline_to_partition, partitioned_inside_geometries):\n"
				"        for partitioning_recon_geom, inside_geometries in partitioned_inside_geometries:\n"
				"            for inside_geometry in inside_geometries:\n"
				"                polyline_inside_length += inside_geometry.get_arc_length()\n"
				"\n"
				"    polyline_inside_length_in_kms = polyline_inside_length * pygplates.Earth.mean_radius_in_kms\n"
				"\n"
				"  .. seealso:: :meth:`PolygonOnSphere.partition`\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_partition_geometry` in the *Primer* documentation.\n")
		.def("partition_point",
				&GPlatesApi::plate_partitioner_partition_point,
				(bp::arg("point")),
				"partition_point(point)\n"
				"  A convenient alternative to :meth:`partition_geometry`, for a point, that finds the first partitioning plate (if any) containing\n"
				"  the point: a reconstructed static polygon, a resolved topological boundary or network, or a network's rigid block.\n"
				"\n"
				"  :param point: the point to partition\n"
				"  :type point: PointOnSphere, or LatLonPoint, or sequence (latitude,longitude) in degrees or (x,y,z)\n"
				"  :rtype: ReconstructionGeometry, or None\n"
				"\n"
				"  .. note:: ``None`` is returned if *point* is not contained by any partitioning plates.\n"
				"\n"
				"  *point* is assumed to be at the reconstruction time of this plate partitioner (the time of the partitioning plates), and in the\n"
				"  reference frame of its anchor plate (the *anchor_plate_id* it was created with). It is *not* reconstructed before testing\n"
				"  whether the partitioning plates contain it.\n"
				"\n"
				"  To find the plate ID of the reconstructed static polygon containing latitude/longitude (0,0):\n"
				"  ::\n"
				"\n"
				"    plate_partitioner = pygplates.PlatePartitioner('static_polygons.gpml', 'rotations.rot')\n"
				"    reconstructed_static_polygon = plate_partitioner.partition_point((0,0))\n"
				"    if reconstructed_static_polygon:\n"
				"        partitioning_plate_id = reconstructed_static_polygon.get_feature().get_reconstruction_plate_id()\n"
				"\n"
				"  .. seealso:: :meth:`PolygonOnSphere.is_point_in_polygon`\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_partition_many_points` in the *Primer* documentation.\n")
		// This is a private method (has leading '_'), and we don't provide a docstring.
		// This method is accessed by pure python API code.
		.def("_get_reconstruction_time",
				&GPlatesApi::plate_partitioner_get_reconstruction_time)
		// This is a private method (has leading '_'), and we don't provide a docstring.
		// This method is accessed by pure python API code.
		.def("_get_rotation_model",
				&GPlatesApi::plate_partitioner_get_rotation_model)
		// This is a private method (has leading '_'), and we don't provide a docstring.
		// This method is accessed by pure python API code ('partition_features').
		.def("_partition_feature_geometries",
				&GPlatesApi::plate_partitioner_partition_feature_geometries)
		// Make hash and comparisons based on C++ object identity (not python object identity)...
		.def(GPlatesApi::ObjectIdentityHashDefVisitor())
	;
}
