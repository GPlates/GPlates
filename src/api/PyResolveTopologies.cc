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

// Python requires <Python.h> to be included before any standard header (it can define macros
// that change how they are compiled), so include "global/python.h" first.
#include "global/python.h"

#include <utility>
#include <vector>
#include <boost/optional.hpp>
#include <boost/variant.hpp>

#include "PyFeatureCollectionFunctionArgument.h"
#include "PyFilePathFunctionArgument.h"
#include "PyRotationModel.h"
#include "PyTopologicalSnapshot.h"
#include "PythonConverterUtils.h"
#include "PythonHashDefVisitor.h"
#include "PythonVariableFunctionArguments.h"

#include "app-logic/ReconstructionGeometry.h"
#include "app-logic/ResolvedTopologicalSection.h"

// This is not included by <boost/python.hpp>.
// Also we must include this after <boost/python.hpp> which means after "global/python.h".
#include <boost/python/raw_function.hpp>

#include "maths/PolygonOrientation.h"

#include "model/FeatureCollectionHandle.h"
#include "model/types.h"

#include "property-values/GeoTimeInstant.h"


namespace bp = boost::python;


namespace GPlatesApi
{
	namespace
	{
		/**
		 * The argument types for 'resolved topologies'.
		 */
		typedef boost::variant<
				// Export filename...
				FilePathFunctionArgument,
				// List of 'ResolvedTopologicalLine's, 'ResolvedTopologicalBoundary's and 'ResolvedTopologicalNetwork's...
				bp::list>
						resolved_topologies_argument_type;

		/**
		 * The argument types for 'resolved topological sections'.
		 */
		typedef boost::variant<
				// Export filename...
				FilePathFunctionArgument,
				// List of 'ResolvedTopologicalSection's...
				bp::list>
						resolved_topological_sections_argument_type;


		/**
		 * Retrieve the function arguments from the python 'resolve_topologies()' function.
		 */
		void
		get_resolve_topologies_args(
				bp::tuple positional_args,
				bp::dict keyword_args,
				boost::optional<TopologicalFeatureCollectionSequenceFunctionArgument> &topological_features,
				boost::optional<RotationModelFunctionArgument> &rotation_model,
				resolved_topologies_argument_type &resolved_topologies,
				GPlatesPropertyValues::GeoTimeInstant &reconstruction_time,
				boost::optional<resolved_topological_sections_argument_type> &resolved_topological_sections,
				boost::optional<GPlatesModel::integer_plate_id_type> &anchor_plate_id,
				boost::optional<ResolveTopologyParameters::non_null_ptr_to_const_type> &default_resolve_topology_parameters,
				ResolveTopologyType::flags_type &resolve_topology_types,
				ResolveTopologyType::flags_type &resolve_topological_section_types,
				bool &export_topological_line_sub_segments,
				bool &export_wrap_to_dateline,
				boost::optional<GPlatesMaths::PolygonOrientation::Orientation> &export_force_boundary_orientation)
		{
			//
			// Get arguments for 'resolve_topologies().
			// If this fails then a python exception will be generated.
			//

			// The non-explicit function arguments.
			// These are our variable number of export parameters.
			VariableArguments::keyword_arguments_type unused_keyword_args;

			// Define the explicit function argument types...
			typedef boost::tuple<
					TopologicalFeatureCollectionSequenceFunctionArgument,
					RotationModelFunctionArgument,
					resolved_topologies_argument_type,
					GPlatesPropertyValues::GeoTimeInstant,
					boost::optional<resolved_topological_sections_argument_type>,
					boost::optional<GPlatesModel::integer_plate_id_type>,
					boost::optional<ResolveTopologyParameters::non_null_ptr_to_const_type>>
							resolve_topologies_args_type;

			// Define the explicit function argument names...
			const boost::tuple<const char *, const char *, const char *, const char *, const char *, const char *, const char *>
					explicit_arg_names(
							"topological_features",
							"rotation_model",
							"resolved_topologies",
							"reconstruction_time",
							"resolved_topological_sections",
							"anchor_plate_id",
							"default_resolve_topology_parameters");

			// Define the default function arguments...
			typedef boost::tuple<
					boost::optional<resolved_topological_sections_argument_type>,
					boost::optional<GPlatesModel::integer_plate_id_type>,
					boost::optional<ResolveTopologyParameters::non_null_ptr_to_const_type>>
							default_args_type;
			default_args_type defaults_args(boost::none, boost::none/*anchor_plate_id*/, boost::none/*default_resolve_topology_parameters*/);

			const resolve_topologies_args_type resolve_topologies_args =
					VariableArguments::get_explicit_args<resolve_topologies_args_type>(
							positional_args,
							keyword_args,
							explicit_arg_names,
							defaults_args,
							boost::none/*unused_positional_args*/,
							unused_keyword_args);

			topological_features = boost::get<0>(resolve_topologies_args);
			rotation_model = boost::get<1>(resolve_topologies_args);
			resolved_topologies = boost::get<2>(resolve_topologies_args);
			reconstruction_time = boost::get<3>(resolve_topologies_args);
			resolved_topological_sections = boost::get<4>(resolve_topologies_args);
			anchor_plate_id = boost::get<5>(resolve_topologies_args);
			default_resolve_topology_parameters = boost::get<6>(resolve_topologies_args);

			//
			// Get the optional non-explicit output parameters from the variable argument list.
			//

			resolve_topology_types =
					VariableArguments::extract_and_remove_or_default<ResolveTopologyType::flags_type>(
							unused_keyword_args,
							"resolve_topology_types",
							ResolveTopologyType::BOUNDARY | ResolveTopologyType::NETWORK);

			resolve_topological_section_types =
					VariableArguments::extract_and_remove_or_default<ResolveTopologyType::flags_type>(
							unused_keyword_args,
							"resolve_topological_section_types",
							// Defaults to the value of 'resolve_topology_types' (without any 'line' flag, since
							// only boundaries and networks have topological sections, and only a value that is
							// specified is checked for flags other than those two)...
							resolve_topology_types & ResolveTopologyType::BOUNDARY_AND_NETWORK_RESOLVE_TOPOLOGY_TYPES);

			export_topological_line_sub_segments =
					VariableArguments::extract_and_remove_or_default<bool>(
							unused_keyword_args,
							"export_topological_line_sub_segments",
							true);

			export_wrap_to_dateline =
					VariableArguments::extract_and_remove_or_default<bool>(
							unused_keyword_args,
							"export_wrap_to_dateline",
							true);

			export_force_boundary_orientation =
					VariableArguments::extract_and_remove_or_default<
									boost::optional<GPlatesMaths::PolygonOrientation::Orientation> >(
							unused_keyword_args,
							"export_force_boundary_orientation",
							boost::none);

			// Raise a python error if there are any unused keyword arguments remaining.
			// These will be keywords that we didn't recognise.
			VariableArguments::raise_python_error_if_unused(unused_keyword_args);
		}
	}


	/**
	 * Resolve topological feature collections, optionally loaded from files, to a specific geological time
	 * and optionally export to file(s).
	 *
	 * The function signature enables us to use bp::raw_function to get variable keyword arguments and
	 * also more flexibility in function overloading.
	 *
	 * We must return a value (required by 'bp::raw_function') so we just return Py_None.
	 */
	bp::object
	resolve_topologies(
			bp::tuple positional_args,
			bp::dict keyword_args)
	{
		//
		// Get the explicit function arguments from the variable argument list.
		//

		boost::optional<TopologicalFeatureCollectionSequenceFunctionArgument> topological_features_argument;
		boost::optional<RotationModelFunctionArgument> rotation_model_argument;
		resolved_topologies_argument_type resolved_topologies_argument;
		GPlatesPropertyValues::GeoTimeInstant reconstruction_time(0);
		boost::optional<resolved_topological_sections_argument_type> resolved_topological_sections_argument;
		boost::optional<GPlatesModel::integer_plate_id_type> anchor_plate_id;
		boost::optional<ResolveTopologyParameters::non_null_ptr_to_const_type> default_resolve_topology_parameters;
		ResolveTopologyType::flags_type resolve_topology_types;
		ResolveTopologyType::flags_type resolve_topological_section_types;
		bool export_topological_line_sub_segments;
		bool export_wrap_to_dateline;
		boost::optional<GPlatesMaths::PolygonOrientation::Orientation> export_force_boundary_orientation;

		get_resolve_topologies_args(
				positional_args,
				keyword_args,
				topological_features_argument,
				rotation_model_argument,
				resolved_topologies_argument,
				reconstruction_time,
				resolved_topological_sections_argument,
				anchor_plate_id,
				default_resolve_topology_parameters,
				resolve_topology_types,
				resolve_topological_section_types,
				export_topological_line_sub_segments,
				export_wrap_to_dateline,
				export_force_boundary_orientation);

		// Time must not be distant past/future.
		if (!reconstruction_time.is_real())
		{
			PyErr_SetString(PyExc_ValueError,
				"Time values cannot be distant-past (float('inf')) or distant-future (float('-inf')).");
			bp::throw_error_already_set();
		}

		// Resolved topology type flags must correspond to existing flags.
		if ((resolve_topology_types & ~ResolveTopologyType::ALL_RESOLVE_TOPOLOGY_TYPES) != 0)
		{
			PyErr_SetString(PyExc_ValueError, "Unknown bit flag specified in resolve topology types.");
			bp::throw_error_already_set();
		}

		// Resolved topological section type flags must correspond to BOUNDARY and/or NETWORK
		// (the same check, and message, as 'TopologicalSnapshot.get_resolved_topological_sections()').
		if ((resolve_topological_section_types & ~ResolveTopologyType::BOUNDARY_AND_NETWORK_RESOLVE_TOPOLOGY_TYPES) != 0)
		{
			PyErr_SetString(PyExc_ValueError, "Bit flags specified in resolve topological section types must be "
					"ResolveTopologyType.BOUNDARY and/or ResolveTopologyType.NETWORK.");
			bp::throw_error_already_set();
		}

		//
		// Resolve the topologies (as a topological snapshot).
		//

		TopologicalSnapshot::non_null_ptr_type topological_snapshot = TopologicalSnapshot::create(
				topological_features_argument.get(),
				rotation_model_argument.get(),
				reconstruction_time.value(),
				anchor_plate_id,
				default_resolve_topology_parameters);

		//
		// Either export the resolved topologies to a file or append them to a python list.
		//

		if (const FilePathFunctionArgument *resolved_topologies_export_file_name =
			boost::get<FilePathFunctionArgument>(&resolved_topologies_argument))
		{
			// Export resolved topologies.
			topological_snapshot->export_resolved_topologies(
					*resolved_topologies_export_file_name,
					resolve_topology_types,
					export_wrap_to_dateline,
					export_force_boundary_orientation);
		}
		else // list of resolved topologies...
		{
			// Gather all the resolved topologies to output (limited to the resolve types requested).
			const std::vector<GPlatesAppLogic::ReconstructionGeometry::non_null_ptr_type> resolved_topologies =
					topological_snapshot->get_resolved_topologies(
							resolve_topology_types,
							// Sort the resolved topologies in the order of the features in the
							// topological files (and the order across files) since we promise this in the docs...
							true/*same_order_as_topological_features*/);

			// The caller's Python list.
			bp::list output_resolved_topologies_list = boost::get<bp::list>(resolved_topologies_argument);

			// Add to the list.
			for (auto resolved_topology : resolved_topologies)
			{
				output_resolved_topologies_list.append(resolved_topology);
			}
		}

		if (resolved_topological_sections_argument)
		{
			//
			// Either export the resolved topological sections to a file or append them to a python list.
			//

			if (const FilePathFunctionArgument *resolved_topological_sections_export_file_name =
				boost::get<FilePathFunctionArgument>(&resolved_topological_sections_argument.get()))
			{
				// Export resolved topological sections.
				topological_snapshot->export_resolved_topological_sections(
						*resolved_topological_sections_export_file_name,
						resolve_topological_section_types,
						export_topological_line_sub_segments,
						export_wrap_to_dateline);
			}
			else // list of resolved topologies...
			{
				// Gather all the resolved topological sections to output (limited to the resolve types requested).
				std::vector<GPlatesAppLogic::ResolvedTopologicalSection::non_null_ptr_type> resolved_topological_sections =
						topological_snapshot->get_resolved_topological_sections(
								resolve_topological_section_types,
								// Sort the resolved topological sections in the order of the features in the
								// topological files (and the order across files) since we promise this in the docs...
								true/*same_order_as_topological_features*/);

				// The caller's Python list.
				bp::list output_resolved_topological_sections_list = boost::get<bp::list>(resolved_topological_sections_argument.get());

				// Add to the list.
				for (auto resolved_topological_section : resolved_topological_sections)
				{
					output_resolved_topological_sections_list.append(resolved_topological_section);
				}
			}
		}

		// We must return a value (required by 'bp::raw_function') so just return Py_None.
		return bp::object();
	}
}

	
void
export_resolve_topologies()
{
	const char *resolve_topologies_function_name = "resolve_topologies";
	bp::def(resolve_topologies_function_name, bp::raw_function(&GPlatesApi::resolve_topologies));

	// Seems we cannot set a docstring using non-class bp::def combined with bp::raw_function,
	// or any case where the second argument of bp::def is a bp::object,
	// so we set the docstring the old-fashioned way.
	bp::scope().attr(resolve_topologies_function_name).attr("__doc__") =
			"resolve_topologies(topological_features, rotation_model, resolved_topologies, reconstruction_time, "
			"[resolved_topological_sections], [anchor_plate_id], [default_resolve_topology_parameters], [**output_parameters])\n"
			"  Resolve topological features (lines, boundaries and networks) to a specific geological time.\n"
			"\n"
			"  :param topological_features: The topological features (lines, boundaries and networks) and the features of the topological sections\n"
			"    that they reference (regular features and topological lines), as a feature collection, or filename, or feature, or sequence of\n"
			"    features, or a sequence (eg, ``list`` or ``tuple``) of any combination of those four types. The topological features and their\n"
			"    sections can be together in one feature collection or file, or spread over several. Each entry can optionally be a 2-tuple (entry,\n"
			"    :class:`ResolveTopologyParameters`) to override *default_resolve_topology_parameters* for that entry.\n"
			"  :type topological_features: FeatureCollection, or str, or os.PathLike, or Feature, or sequence of Feature, or sequence of any\n"
			"    combination of those four types\n"
			"  :param rotation_model: A rotation model. Or a rotation feature collection, or a rotation filename, or a rotation feature, or a\n"
			"    sequence of rotation features, or a sequence of any combination of those four types.\n"
			"  :type rotation_model: FeatureCollection, or str, or os.PathLike, or Feature, or sequence of Feature, or sequence of any combination\n"
			"    of those four types, or RotationModel\n"
			"  :param resolved_topologies: A filename to export the resolved topologies to, or a ``list`` to append them to (the list is not\n"
			"    cleared first). The resolved topologies are the :class:`resolved topological lines<ResolvedTopologicalLine>`,\n"
			"    :class:`resolved topological boundaries<ResolvedTopologicalBoundary>` and\n"
			"    :class:`resolved topological networks<ResolvedTopologicalNetwork>` selected by the keyword argument *resolve_topology_types* (by\n"
			"    default, the boundaries and networks).\n"
			"  :type resolved_topologies: str, or os.PathLike, or list\n"
			"  :param reconstruction_time: the specific geological time to resolve to\n"
			"  :type reconstruction_time: float or GeoTimeInstant\n"
			"  :param resolved_topological_sections: A filename to export the :class:`resolved topological sections<ResolvedTopologicalSection>`\n"
			"    to, or a ``list`` to append them to (the list is not cleared first). Their shared sub-segments cover each part of the boundaries\n"
			"    of the resolved topologies once, whereas the boundary sub-segments of neighbouring resolved topologies overlap (see\n"
			"    :ref:`pygplates_primer_shared_sub_segments` in the *Primer* documentation). By default they are neither exported nor appended.\n"
			"  :type resolved_topological_sections: str, or os.PathLike, or list, or None\n"
			"  :param anchor_plate_id: The anchored plate id used during reconstruction. Defaults to the default anchor plate of *rotation_model*\n"
			"    (or zero if *rotation_model* is not a :class:`RotationModel`).\n"
			"  :type anchor_plate_id: int, or None\n"
			"  :param default_resolve_topology_parameters: Default parameters used to resolve topologies. Note that these can optionally be\n"
			"    overridden in *topological_features*. Defaults to\n"
			"    :meth:`default-constructed ResolveTopologyParameters<ResolveTopologyParameters.__init__>`.\n"
			"  :type default_resolve_topology_parameters: ResolveTopologyParameters, or None\n"
			"  :param output_parameters: optional keyword arguments that select what is output and how it is exported (see the "
			"list below)\n"
			"  :raises OpenFileForReadingError: if any input file is not readable (when filenames specified)\n"
			"  :raises OpenFileForWritingError: if *resolved_topologies* or *resolved_topological_sections* is a filename in a directory\n"
			"    that does not exist, or a GMT xy file that can't be opened for writing\n"
			"  :raises GPlatesError: if *resolved_topologies* or *resolved_topological_sections* is a Shapefile, GeoJSON or OGR GMT\n"
			"    filename that can't be written (eg, an existing file of that name is read-only)\n"
			"  :raises FileFormatNotSupportedError: if any input file format (identified by any topological and rotation filename extensions) does\n"
			"    not support reading (when filenames specified), or if *resolved_topologies* or *resolved_topological_sections* is a filename and\n"
			"    it is not supported for writing\n"
			"  :raises ValueError: if *reconstruction_time* is :meth:`distant past<GeoTimeInstant.is_distant_past>` or\n"
			"    :meth:`distant future<GeoTimeInstant.is_distant_future>`, or NaN\n"
			"  :raises ValueError: if *resolve_topology_types* (if specified) contains a flag that is not one of\n"
			"    ``pygplates.ResolveTopologyType.line``, ``pygplates.ResolveTopologyType.boundary`` or ``pygplates.ResolveTopologyType.network``\n"
			"  :raises ValueError: if *resolve_topological_section_types* (if specified) contains a flag that is not one of\n"
			"    ``pygplates.ResolveTopologyType.boundary`` or ``pygplates.ResolveTopologyType.network``\n"
			"\n"
			"  The following optional keyword arguments are supported by *output_parameters*:\n"
			"\n"
			"  *resolve_topology_types*\n"
			"    The types of resolved topology to output to *resolved_topologies*: a :class:`ResolveTopologyType` value, or several combined with\n"
			"    ``|``. Defaults to ``pygplates.ResolveTopologyType.boundary | pygplates.ResolveTopologyType.network``. Resolved topological lines\n"
			"    are left out by default since they are typically only used as topological sections of boundaries and networks.\n"
			"\n"
			"  *resolve_topological_section_types*\n"
			"    The types of resolved topology that the resolved topological sections are found from: ``pygplates.ResolveTopologyType.boundary``,\n"
			"    ``pygplates.ResolveTopologyType.network`` or both (combined with ``|``). ``pygplates.ResolveTopologyType.line`` cannot be\n"
			"    specified since only topologies with boundaries are considered. A resolved topological section is output only if a resolved\n"
			"    topology of one of these types uses it in its boundary, and only those resolved topologies are listed as sharing its sub-segments\n"
			"    (see :meth:`ResolvedTopologicalSharedSubSegment.get_sharing_resolved_topologies`). Defaults to the value of\n"
			"    *resolve_topology_types* without ``pygplates.ResolveTopologyType.line`` (if that leaves no type, no sections are output).\n"
			"\n"
			"  *export_topological_line_sub_segments*\n"
			"    Whether each shared sub-segment that came from a resolved topological line is exported as its individual sub-segments (see\n"
			"    :meth:`ResolvedTopologicalSharedSubSegment.get_sub_segments`), each with the properties of its own feature (such as plate ID and\n"
			"    feature type), or as a single geometry with the properties of the topological line feature. Defaults to ``True`` (the individual\n"
			"    sub-segments). Only applies when *resolved_topological_sections* is a filename (see\n"
			"    :meth:`TopologicalSnapshot.export_resolved_topological_sections`).\n"
			"\n"
			"  *export_wrap_to_dateline*\n"
			"    Whether to wrap the exported geometries to the dateline (a geometry that crosses it is split there). Defaults to ``True``. Only\n"
			"    applies when exporting to an ESRI Shapefile: it is ignored for the other file formats, and when appending to a ``list``.\n"
			"\n"
			"  *export_force_boundary_orientation*\n"
			"    The orientation to give the polygons of the exported resolved boundaries and networks:\n"
			"    ``pygplates.PolygonOnSphere.Orientation.clockwise`` or ``pygplates.PolygonOnSphere.Orientation.counter_clockwise``. Defaults to\n"
			"    ``None``, which leaves each polygon with the orientation it was resolved with. Only applies when *resolved_topologies* is a\n"
			"    filename, and not to an ESRI Shapefile, which always stores its polygons clockwise.\n"
			"\n"
			"  The resolved topologies, and the resolved topological sections, are output in the same order as that of their respective features in\n"
			"  *topological_features* (the order across feature collections is also retained), whether they are exported to a file or appended to a\n"
			"  ``list``.\n"
			"\n"
			"  The filename extension of an export file determines its format. The following *export* file formats are currently "
			"supported:\n"
			"\n"
			"  =============================== =======================\n"
			"  Export File Format              Filename Extension\n"
			"  =============================== =======================\n"
			"  ESRI Shapefile                  '.shp'\n"
			"  GeoJSON                         '.geojson' or '.json'\n"
			"  OGR GMT                         '.gmt'\n"
			"  GMT xy                          '.xy'\n"
			"  =============================== =======================\n"
			"\n"
			"  .. note:: A Shapefile, GeoJSON or OGR GMT file holds one type of geometry, so an export to one of these formats\n"
			"     does not always write the export file:\n"
			"\n"
			"     * If resolved lines are exported to *resolved_topologies* together with resolved boundaries or networks (polygons),\n"
			"       it writes one file for each type, in a directory named after the export file (eg, ``export/export_polyline.shp``\n"
			"       and ``export/export_polygon.shp`` for ``export.shp``), and no ``export.shp``.\n"
			"     * If there is nothing to write (eg, at a time before the topologies exist), it writes no file, and removes an\n"
			"       existing file of the same name.\n"
			"\n"
			"     A GMT xy export always writes one file, with only its header if there is nothing to write.\n"
			"\n"
			"  This function is the older way to resolve topologies. A :class:`TopologicalSnapshot` resolves the same topologies, and can then be\n"
			"  asked for more than this function outputs (see :ref:`pygplates_primer_topological_snapshot` in the *Primer* documentation).\n"
			"  :meth:`TopologicalSnapshot.export_resolved_topologies` and :meth:`TopologicalSnapshot.export_resolved_topological_sections` export\n"
			"  what this function exports, and :meth:`TopologicalSnapshot.get_resolved_topologies` and\n"
			"  :meth:`TopologicalSnapshot.get_resolved_topological_sections` return what this function appends to a ``list`` (when their\n"
			"  *same_order_as_topological_features* is ``True``).\n"
			"\n"
			"  .. note:: If *rotation_model* is not a :class:`RotationModel` then a temporary one is created internally. And any filenames are read\n"
			"     (using :class:`FeatureCollection`) each time this function is called. So this function is less efficient than\n"
			"     :class:`TopologicalModel` when resolving at more than one time.\n"
			"\n"
			"  Resolve the topologies in a file at 10 Ma, exporting the resolved boundaries and networks to one Shapefile and their resolved\n"
			"  topological sections to another:\n"
			"  ::\n"
			"\n"
			"    pygplates.resolve_topologies(\n"
			"        'topologies.gpml', 'rotations.rot', 'resolved_topologies_10Ma.shp', 10,\n"
			"        'resolved_sections_10Ma.shp')\n"
			"\n"
			"  Append them to lists instead:\n"
			"  ::\n"
			"\n"
			"    resolved_topologies = []\n"
			"    resolved_topological_sections = []\n"
			"    pygplates.resolve_topologies(\n"
			"        'topologies.gpml', 'rotations.rot', resolved_topologies, 10,\n"
			"        resolved_topological_sections)\n"
			"\n"
			"    for resolved_topology in resolved_topologies:\n"
			"        print(resolved_topology.get_feature().get_name())\n"
			"\n"
			"  Export only the resolved networks, but the resolved topological sections of both the boundaries and the networks (by default the\n"
			"  sections would follow *resolve_topology_types*, and be those of the networks only):\n"
			"  ::\n"
			"\n"
			"    pygplates.resolve_topologies(\n"
			"        'topologies.gpml', 'rotations.rot', 'resolved_networks_10Ma.shp', 10,\n"
			"        'resolved_sections_10Ma.shp',\n"
			"        resolve_topology_types=pygplates.ResolveTopologyType.network,\n"
			"        resolve_topological_section_types=pygplates.ResolveTopologyType.boundary | pygplates.ResolveTopologyType.network)\n"
			"\n"
			"  .. seealso:: :class:`TopologicalModel` and :class:`TopologicalSnapshot`, and :ref:`pygplates_primer_resolve_topologies_function` and\n"
			"     :ref:`pygplates_primer_exporting_resolved_topologies` in the *Primer* documentation.\n"
			"\n"
			"  .. versionchanged:: 0.29\n"
			"     The *resolved_topological_sections* are output in the same order as that of their respective features in *topological_features*\n"
			"     (the order across feature collections is also retained). Previously only the *resolved_topologies* were.\n"
			"\n"
			"  .. versionchanged:: 0.31\n"
			"     Added *default_resolve_topology_parameters* argument.\n"
			"\n"
			"  .. versionchanged:: 0.33\n"
			"     Added *export_topological_line_sub_segments* argument.\n"
			"\n"
			"  .. versionchanged:: 0.44\n"
			"     Filenames can be `os.PathLike <https://docs.python.org/3/library/os.html#os.PathLike>`_ (such as\n"
			"     `pathlib.Path <https://docs.python.org/3/library/pathlib.html>`_) in addition to strings.\n";

	// Register 'resolved topologies' variant.
	GPlatesApi::PythonConverterUtils::register_variant_conversion<GPlatesApi::resolved_topologies_argument_type>();

	// Register 'resolved topological sections' variant.
	GPlatesApi::PythonConverterUtils::register_variant_conversion<GPlatesApi::resolved_topological_sections_argument_type>();
	// Enable boost::optional<resolved_topological_sections_argument_type> to be passed to and from python.
	GPlatesApi::PythonConverterUtils::register_optional_conversion<GPlatesApi::resolved_topological_sections_argument_type>();
}
