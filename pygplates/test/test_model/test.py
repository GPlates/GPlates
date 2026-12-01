"""
Unit tests for the pygplates model API.
"""

import math
import numpy
import os
import sys
import pickle
import subprocess
import tempfile
import unittest
import pygplates

import test_model.test_get_property_value
import test_model.test_ids
import test_model.test_property_values
import test_model.test_revisioned_vector

# Fixture path
FIXTURES = os.path.join(os.path.dirname(__file__), '..', 'fixtures')


class CreateFeatureCase(unittest.TestCase):

    def test_create_reconstructable_feature(self):
        geometry = pygplates.PolylineOnSphere([
                        pygplates.PointOnSphere(1, 0, 0),
                        pygplates.PointOnSphere(0, 1, 0),
                        pygplates.PointOnSphere(0, 0, 1)])
        feature = pygplates.Feature.create_reconstructable_feature(
                pygplates.FeatureType.create_gpml('Coastline'),
                geometry,
                name='East Antarctica',
                description='a coastline',
                valid_time=(600, pygplates.GeoTimeInstant.create_distant_future()),
                reconstruction_plate_id=802)
        self.assertTrue(len(feature) == 5)
        self.assertTrue(feature.get_feature_type() == pygplates.FeatureType.create_gpml('Coastline'))
        self.assertTrue(feature.get_geometry() == geometry)
        self.assertTrue(feature.get_name() == 'East Antarctica')
        self.assertTrue(feature.get_description() == 'a coastline')
        self.assertTrue(feature.get_valid_time() == (600, pygplates.GeoTimeInstant.create_distant_future()))
        self.assertTrue(feature.get_reconstruction_plate_id() == 802)
        feature = pygplates.Feature.create_reconstructable_feature(
                pygplates.FeatureType.create_gpml('Coastline'),
                geometry,
                name=['East Antarctica1', 'East Antarctica2'],
                other_properties=[
                        (pygplates.PropertyName.create_gpml('reconstructionPlateId'), pygplates.GpmlPlateId(802)),
                        (pygplates.PropertyName.create_gml('description'), pygplates.XsString('a coastline'))])
        self.assertTrue(len(feature) == 5)
        self.assertTrue(feature.get_feature_type() == pygplates.FeatureType.create_gpml('Coastline'))
        self.assertTrue(feature.get_geometry() == geometry)
        self.assertTrue(feature.get_name([], pygplates.PropertyReturn.all) == ['East Antarctica1', 'East Antarctica2'])
        self.assertTrue(feature.get_description() == 'a coastline')
        self.assertTrue(feature.get_reconstruction_plate_id() == 802)
        # Should raise error if feature type is not reconstructable.
        self.assertRaises(pygplates.InformationModelError,
                pygplates.Feature.create_reconstructable_feature,
                pygplates.FeatureType.create_gpml('TotalReconstructionSequence'),
                geometry)
        self.assertTrue(isinstance(
                pygplates.Feature.create_reconstructable_feature(pygplates.FeatureType.create_gpml('Coastline'), geometry),
                pygplates.Feature))
        # Should raise error if feature type is reconstructable but does not support conjugate plate ids.
        self.assertRaises(pygplates.InformationModelError,
                pygplates.Feature.create_reconstructable_feature,
                pygplates.FeatureType.create_gpml('Coastline'),
                geometry,
                conjugate_plate_id=201)
        # Isochron is a feature type that is reconstructable and supports conjugate plate ids.
        feature = pygplates.Feature.create_reconstructable_feature(
                pygplates.FeatureType.create_gpml('Isochron'),
                geometry,
                conjugate_plate_id=201)
        self.assertTrue(feature.get_conjugate_plate_id() == 201)

    def test_create_topological_feature(self):
        line_topological_sections = [
            pygplates.GpmlTopologicalLineSection(
                pygplates.GpmlPropertyDelegate(
                    pygplates.FeatureId.create_unique_id(),
                    pygplates.PropertyName.gpml_center_line_of,
                    pygplates.GmlLineString),
                False),
            pygplates.GpmlTopologicalLineSection(
                pygplates.GpmlPropertyDelegate(
                    pygplates.FeatureId.create_unique_id(),
                    pygplates.PropertyName.gpml_center_line_of,
                    pygplates.GmlLineString),
                False)]
        topological_line = pygplates.GpmlTopologicalLine(line_topological_sections)
        subduction_zone_feature = pygplates.Feature.create_topological_feature(
                pygplates.FeatureType.gpml_subduction_zone,
                topological_line,
                name='Andes Subduction Zone',
                description='a subduction zone',
                valid_time=(10, pygplates.GeoTimeInstant.create_distant_future()))
        self.assertTrue(len(subduction_zone_feature) == 4)
        self.assertTrue(subduction_zone_feature.get_feature_type() == pygplates.FeatureType.gpml_subduction_zone)
        self.assertTrue(subduction_zone_feature.get_topological_geometry() == topological_line)
        self.assertTrue(subduction_zone_feature.get_name() == 'Andes Subduction Zone')
        self.assertTrue(subduction_zone_feature.get_description() == 'a subduction zone')
        self.assertTrue(subduction_zone_feature.get_valid_time() == (10, pygplates.GeoTimeInstant.create_distant_future()))
        self.assertTrue(subduction_zone_feature.get_reconstruction_plate_id(None) is None)
        
        polygon_topological_sections = [
            pygplates.GpmlTopologicalLineSection(
                pygplates.GpmlPropertyDelegate(
                    pygplates.FeatureId.create_unique_id(),
                    pygplates.PropertyName.gpml_center_line_of,
                    pygplates.GmlLineString),
                False),
            pygplates.GpmlTopologicalLineSection(
                pygplates.GpmlPropertyDelegate(
                    pygplates.FeatureId.create_unique_id(),
                    pygplates.PropertyName.gpml_center_line_of,
                    pygplates.GmlLineString),
                False)]
        topological_polygon = pygplates.GpmlTopologicalPolygon(polygon_topological_sections)
        plate_feature = pygplates.Feature.create_topological_feature(
                pygplates.FeatureType.gpml_topological_closed_plate_boundary,
                topological_polygon,
                name='SAM',
                description='South America rigid plate',
                valid_time=(10, pygplates.GeoTimeInstant.create_distant_future()))
        plate_feature.set_reconstruction_plate_id(201)
        self.assertTrue(len(plate_feature) == 5)
        self.assertTrue(plate_feature.get_feature_type() == pygplates.FeatureType.gpml_topological_closed_plate_boundary)
        self.assertTrue(plate_feature.get_topological_geometry() == topological_polygon)
        self.assertTrue(plate_feature.get_name() == 'SAM')
        self.assertTrue(plate_feature.get_description() == 'South America rigid plate')
        self.assertTrue(plate_feature.get_valid_time() == (10, pygplates.GeoTimeInstant.create_distant_future()))
        self.assertTrue(plate_feature.get_reconstruction_plate_id() == 201)

    def test_create_topological_network_feature(self):
        network_boundary_topological_sections = [
            pygplates.GpmlTopologicalLineSection(
                pygplates.GpmlPropertyDelegate(
                    pygplates.FeatureId.create_unique_id(),
                    pygplates.PropertyName.gpml_center_line_of,
                    pygplates.GmlLineString),
                False),
            pygplates.GpmlTopologicalLineSection(
                pygplates.GpmlPropertyDelegate(
                    pygplates.FeatureId.create_unique_id(),
                    pygplates.PropertyName.gpml_center_line_of,
                    pygplates.GmlLineString),
                False)]
        topological_network = pygplates.GpmlTopologicalNetwork(network_boundary_topological_sections)

        network_feature = pygplates.Feature.create_topological_network_feature(
                topological_network,
                name='Network',
                description='Rift network',
                valid_time=(10, pygplates.GeoTimeInstant.create_distant_future()))
        self.assertTrue(len(network_feature) == 4)
        self.assertTrue(network_feature.get_feature_type() == pygplates.FeatureType.gpml_topological_network)
        self.assertTrue(network_feature.get_topological_geometry() == topological_network)
        self.assertTrue(network_feature.get_name() == 'Network')
        self.assertTrue(network_feature.get_description() == 'Rift network')
        self.assertTrue(network_feature.get_valid_time() == (10, pygplates.GeoTimeInstant.create_distant_future()))

        # Test rift parameters.
        network_feature = pygplates.Feature.create_topological_network_feature(
                topological_network,
                name='Network',
                description='Rift network',
                valid_time=(10, pygplates.GeoTimeInstant.create_distant_future()),
                rift_parameters=(201, 701))
        self.assertTrue(len(network_feature) == 6)
        self.assertTrue(network_feature.get_feature_type() == pygplates.FeatureType.gpml_topological_network)
        self.assertTrue(network_feature.get_topological_geometry() == topological_network)
        self.assertTrue(network_feature.get_name() == 'Network')
        self.assertTrue(network_feature.get_description() == 'Rift network')
        self.assertTrue(network_feature.get_valid_time() == (10, pygplates.GeoTimeInstant.create_distant_future()))
        self.assertTrue(network_feature.get_value(pygplates.PropertyName.gpml_rift_left_plate).get_plate_id() == 201)
        self.assertTrue(network_feature.get_value(pygplates.PropertyName.gpml_rift_right_plate).get_plate_id() == 701)
        
        network_feature = pygplates.Feature.create_topological_network_feature(
                topological_network,
                rift_parameters=(201, 701))
        self.assertTrue(len(network_feature) == 3)
        self.assertTrue(network_feature.get_value(pygplates.PropertyName.gpml_rift_left_plate).get_plate_id() == 201)
        self.assertTrue(network_feature.get_value(pygplates.PropertyName.gpml_rift_right_plate).get_plate_id() == 701)
        
        network_feature = pygplates.Feature.create_topological_network_feature(
                topological_network,
                rift_parameters=(201, 701, 1.2))
        self.assertTrue(len(network_feature) == 4)
        self.assertTrue(network_feature.get_value(pygplates.PropertyName.gpml_rift_left_plate).get_plate_id() == 201)
        self.assertTrue(network_feature.get_value(pygplates.PropertyName.gpml_rift_right_plate).get_plate_id() == 701)
        self.assertAlmostEqual(network_feature.get_value(pygplates.PropertyName.gpml_rift_exponential_stretching_constant).get_double(), 1.2)
        
        network_feature = pygplates.Feature.create_topological_network_feature(
                topological_network,
                rift_parameters=(201, 701, 1.2, 1e-16, 0.2))
        self.assertTrue(len(network_feature) == 6)
        self.assertTrue(network_feature.get_value(pygplates.PropertyName.gpml_rift_left_plate).get_plate_id() == 201)
        self.assertTrue(network_feature.get_value(pygplates.PropertyName.gpml_rift_right_plate).get_plate_id() == 701)
        self.assertAlmostEqual(network_feature.get_value(pygplates.PropertyName.gpml_rift_exponential_stretching_constant).get_double(), 1.2)
        self.assertAlmostEqual(network_feature.get_value(pygplates.PropertyName.gpml_rift_strain_rate_resolution_log10).get_double(), math.log10(1e-16))  # property stored as log10
        self.assertAlmostEqual(network_feature.get_value(pygplates.PropertyName.gpml_rift_edge_length_threshold_degrees).get_double(), 0.2)
        
        network_feature = pygplates.Feature.create_topological_network_feature(
                topological_network,
                rift_parameters=(201, 701, None, None, None))  # params 3-5 can be optional
        self.assertTrue(len(network_feature) == 3)
        self.assertTrue(network_feature.get_value(pygplates.PropertyName.gpml_rift_left_plate).get_plate_id() == 201)
        self.assertTrue(network_feature.get_value(pygplates.PropertyName.gpml_rift_right_plate).get_plate_id() == 701)
        
        # Values out of range raise ValueError.
        for rift_parameters in (
                (201, 701, 0), (201, 701, -1), (201, 701, float('nan')), (201, 701, 100.1),
                (201, 701, None, 0), (201, 701, None, float('nan')), (201, 701, None, float('inf')),
                (201, 701, None, None, 0), (201, 701, None, None, float('nan')), (201, 701, None, None, 181)):
            self.assertRaises(ValueError, pygplates.Feature.create_topological_network_feature,
                    topological_network, rift_parameters=rift_parameters)

        network_feature = pygplates.Feature.create_topological_network_feature(
                topological_network,
                rift_parameters=(201, 701, None, None, 0.3))  # params 3-5 can be optional
        self.assertTrue(len(network_feature) == 4)
        self.assertTrue(network_feature.get_value(pygplates.PropertyName.gpml_rift_left_plate).get_plate_id() == 201)
        self.assertTrue(network_feature.get_value(pygplates.PropertyName.gpml_rift_right_plate).get_plate_id() == 701)
        self.assertAlmostEqual(network_feature.get_value(pygplates.PropertyName.gpml_rift_edge_length_threshold_degrees).get_double(), 0.3)
 
    def test_create_tectonic_section(self):
        geometry = pygplates.PolylineOnSphere([
                        pygplates.PointOnSphere(1, 0, 0),
                        pygplates.PointOnSphere(0, 1, 0),
                        pygplates.PointOnSphere(0, 0, 1)])
        feature = pygplates.Feature.create_tectonic_section(
                pygplates.FeatureType.create_gpml('MidOceanRidge'),
                geometry,
                name=['ridge1', 'ridge2'],
                description='a ridge',
                valid_time=(600, pygplates.GeoTimeInstant.create_distant_future()),
                conjugate_plate_id=801,
                left_plate=201,
                right_plate=701,
                reconstruction_method='HalfStageRotationVersion2')
        self.assertTrue(len(feature) == 9)
        self.assertTrue(feature.get_feature_type() == pygplates.FeatureType.create_gpml('MidOceanRidge'))
        self.assertTrue(feature.get_geometry() == geometry)
        self.assertTrue(feature.get_name([], pygplates.PropertyReturn.all) == ['ridge1', 'ridge2'])
        self.assertTrue(feature.get_description() == 'a ridge')
        self.assertTrue(feature.get_valid_time() == (600, pygplates.GeoTimeInstant.create_distant_future()))
        self.assertTrue(feature.get_conjugate_plate_id() == 801)
        self.assertTrue(feature.get_left_plate() == 201)
        self.assertTrue(feature.get_right_plate() == 701)
        self.assertTrue(feature.get_value(pygplates.PropertyName.create_gpml('reconstructionMethod')).get_content() == 'HalfStageRotationVersion2')
        # Should raise error if feature type is not a tectonic section.
        self.assertRaises(pygplates.InformationModelError,
                pygplates.Feature.create_tectonic_section,
                pygplates.FeatureType.create_gpml('Coastline'),
                geometry)
        self.assertTrue(isinstance(
                pygplates.Feature.create_tectonic_section(pygplates.FeatureType.create_gpml('MidOceanRidge'), geometry),
                pygplates.Feature))
        # Invalid 'gpml:reconstructionMethod' value.
        self.assertRaises(pygplates.InformationModelError,
                pygplates.Feature.create_tectonic_section,
                pygplates.FeatureType.create_gpml('MidOceanRidge'),
                geometry,
                reconstruction_method='UnknownReconstructionMethod')

    def test_create_flowline(self):
        seed_point = pygplates.PointOnSphere((0, 90))
        times = [5, 10, 20, 30]
        feature = pygplates.Feature.create_flowline(
                seed_point,
                times,
                name=['Test flowline1', 'Test flowline2'],
                description='a flowline feature',
                valid_time=(30, 0),
                left_plate=201,
                right_plate=701)
        # Extra properties are the 'gpml:reconstructionMethod' and 'gpml:geometryImportTime'.
        self.assertTrue(len(feature) == 8+2)
        self.assertTrue(feature.get_feature_type() == pygplates.FeatureType.create_gpml('Flowline'))
        self.assertTrue(feature.get_geometry() == seed_point)
        self.assertTrue(feature.get_times() == times)
        self.assertTrue(feature.get_name([], pygplates.PropertyReturn.all) == ['Test flowline1', 'Test flowline2'])
        self.assertTrue(feature.get_description() == 'a flowline feature')
        self.assertTrue(feature.get_valid_time() == (30, 0))
        self.assertTrue(feature.get_reconstruction_method() == 'HalfStageRotationVersion3')
        # The flowline spreads from its youngest time (unless reverse reconstructed).
        self.assertTrue(feature.get_geometry_import_time(None) == times[0])
        self.assertTrue(feature.get_left_plate() == 201)
        self.assertTrue(feature.get_right_plate() == 701)
        
        seed_multi_point = pygplates.MultiPointOnSphere([(0, 90), (0, 100)])
        self.assertTrue(pygplates.Feature.create_flowline(seed_multi_point, times).get_geometry() == seed_multi_point)
        # Cannot create from a polyline or polygon.
        self.assertRaises(pygplates.InformationModelError,
                pygplates.Feature.create_flowline, pygplates.PolylineOnSphere([(0, 90), (0, 100)]), times)
        self.assertRaises(pygplates.InformationModelError,
                pygplates.Feature.create_flowline, pygplates.PolygonOnSphere([(0, 90), (0, 100), (0, 110)]), times)

    def test_create_motion_path(self):
        seed_point = pygplates.PointOnSphere((0, 90))
        times = [0, 10, 20, 30]
        feature = pygplates.Feature.create_motion_path(
                seed_point,
                times,
                name=['Test motion path1', 'Test motion path2'],
                description='a motion path feature',
                valid_time=(30, 0),
                relative_plate=201,
                reconstruction_plate_id=701)
        self.assertTrue(len(feature) == 8)
        self.assertTrue(feature.get_feature_type() == pygplates.FeatureType.create_gpml('MotionPath'))
        self.assertTrue(feature.get_geometry() == seed_point)
        self.assertTrue(feature.get_times() == times)
        self.assertTrue(feature.get_name([], pygplates.PropertyReturn.all) == ['Test motion path1', 'Test motion path2'])
        self.assertTrue(feature.get_description() == 'a motion path feature')
        self.assertTrue(feature.get_valid_time() == (30, 0))
        # A motion path is reconstructed by its plate IDs, so it has no reconstruction method.
        self.assertTrue(feature.get_reconstruction_method(None) is None)
        self.assertTrue(feature.get_relative_plate() == 201)
        self.assertTrue(feature.get_reconstruction_plate_id() == 701)
        
        seed_multi_point = pygplates.MultiPointOnSphere([(0, 90), (0, 100)])
        self.assertTrue(pygplates.Feature.create_motion_path(seed_multi_point, times).get_geometry() == seed_multi_point)
        # Cannot create from a polyline or polygon.
        self.assertRaises(pygplates.InformationModelError,
                pygplates.Feature.create_motion_path, pygplates.PolylineOnSphere([(0, 90), (0, 100)]), times)
        self.assertRaises(pygplates.InformationModelError,
                pygplates.Feature.create_motion_path, pygplates.PolygonOnSphere([(0, 90), (0, 100), (0, 110)]), times)

    def test_create_total_reconstruction_sequence(self):
        rotations = [
                pygplates.FiniteRotation((90,0), 1.0),
                pygplates.FiniteRotation((0,90), 1.0)]
        gpml_irregular_sampling = pygplates.GpmlIrregularSampling(
                [pygplates.GpmlTimeSample(pygplates.GpmlFiniteRotation(rotations[index]), index)
                    for index in range(len(rotations))])
        feature = pygplates.Feature.create_total_reconstruction_sequence(
                name=['Test sequence1', 'Test sequence2'],
                description='a rotation feature',
                fixed_plate_id=550,
                moving_plate_id=801,
                total_reconstruction_pole=gpml_irregular_sampling)
        self.assertTrue(len(feature) == 6)
        self.assertTrue(feature.get_feature_type() == pygplates.FeatureType.create_gpml('TotalReconstructionSequence'))
        self.assertTrue(feature.get_name([], pygplates.PropertyReturn.all) == ['Test sequence1', 'Test sequence2'])
        self.assertTrue(feature.get_description() == 'a rotation feature')
        self.assertTrue(feature.get_total_reconstruction_pole() == (550, 801, gpml_irregular_sampling))


class FeatureCase(unittest.TestCase):

    def setUp(self):
        self.property_count = 4
        self.feature = next(iter(pygplates.FeatureCollectionFileFormatRegistry().read(
            os.path.join(FIXTURES, 'volcanoes.gpml'))))
    
    def test_clone(self):
        # Modify original and make sure clone is not affected.
        feature_clone = self.feature.clone()
        self.assertTrue(len(feature_clone) == len(self.feature))
        self.assertTrue(feature_clone.get_reconstruction_plate_id() == self.feature.get_reconstruction_plate_id())
        self.feature.set_reconstruction_plate_id(999)
        self.assertTrue(feature_clone.get_reconstruction_plate_id() != self.feature.get_reconstruction_plate_id())
        
        feature_clone = self.feature.clone()
        self.assertTrue(len(feature_clone) == len(self.feature))
        self.feature.remove(pygplates.PropertyName.create_gpml('reconstructionPlateId'))
        self.assertTrue(len(feature_clone) != len(self.feature))

    def test_len(self):
        self.assertEqual(len(self.feature), self.property_count)

    def test_get_item(self):
        for property_index, property in enumerate(self.feature):
            self.assertTrue(property == self.feature[property_index])
    
    def test_feature(self):
        self.assertTrue(self.feature)
    
    def test_pickle(self):
        pickled_feature = pickle.loads(pickle.dumps(self.feature))
        self.assertTrue(len(pickled_feature) == len(self.feature))
        for property_index, property in enumerate(self.feature):
            self.assertTrue(property == pickled_feature[property_index])
            self.assertTrue(property == pickle.loads(pickle.dumps(property)))
            self.assertTrue(property.get_value() == pickle.loads(pickle.dumps(property.get_value())))
    
    def test_pickle_property_values_not_in_pygplates(self):
        # Not all property values are exposed via pygplates.
        # For example, a feature could contain an UninterpretedPropertyValue.
        # These properties cannot be tested for pickling via the *pygplates* property values.
        # So we test them indirectly instead, by loading a feature containing those properties.
        features = pygplates.FeatureCollection(os.path.join(FIXTURES, 'feature_with_properties_not_in_pygplates.gpml'))
        pickled_features = pickle.loads(pickle.dumps(features))
        for feature_index, pickled_feature in enumerate(pickled_features):
            for property_index, pickled_property in enumerate(pickled_feature):
                property = features[feature_index][property_index]
                # Even though pygplates is unaware of the derived type of this property's value
                # we should still be able to compare derived types.
                self.assertTrue(pickled_property == property)
                # Even though pygplates is unaware of the derived type of this property value
                # we should still be able to clone via base class pygplates.PropertyValue.clone().
                cloned_pickled_property_value = pickled_property.get_value().clone()
                self.assertTrue(isinstance(cloned_pickled_property_value, pygplates.PropertyValue))
                self.assertTrue(cloned_pickled_property_value == property.get_value())

    def test_load_gpml_containing_raster(self):
        # pygplates has no raster API, but a GPML can contain a 'gpml:Raster' feature whose 'gml:File'
        # names a raster file, and loading such a GPML opens the raster (if the file exists) at parse time.
        # That must pass through harmlessly whether or not the module can actually read the raster:
        #  - the GeoTIFF is read by GDAL, which the module keeps;
        #  - the PNG needs the Qt-image reader, which only GPlates registers (it is not in the module),
        #    so the module records a read error and carries on.
        # Each fixture's 'gml:fileName' is a bare filename that the reader resolves relative to the GPML,
        # so the raster really is opened (unlike 'feature_with_properties_not_in_pygplates.gpml',
        # whose raster file does not exist and hence is never opened).
        import shutil
        import tempfile

        def _load_and_round_trip(tmp_dir, gpml_basename):
            # A loaded collection keeps the raster file open (and reading a raster writes
            # '*.gplates.cache' files beside it), so everything is done in a temporary directory
            # and inside this function, which releases the collections when it returns so that the
            # directory can be removed.
            features = pygplates.FeatureCollection(os.path.join(tmp_dir, gpml_basename))
            self.assertEqual(len(features), 1)
            feature = features[0]
            self.assertEqual(feature.get_feature_type(), pygplates.FeatureType.create_gpml('Raster'))
            self.assertEqual(feature.get_name(), '2x2 {} raster (the file is in this directory, so the reader really runs)'.format(
                    gpml_basename[len('raster_'):-len('.gpml')]))
            self.assertEqual(
                    sorted(str(property.get_name()) for property in feature),
                    ['gml:name', 'gpml:bandNames', 'gpml:domainSet', 'gpml:rangeSet'])
            # Round-trip through a file and compare the properties in memory, not the file bytes
            # (the reader rewrites the relative raster path to an absolute one, which is machine-specific).
            tmp_filename = os.path.join(tmp_dir, 'round_trip_' + gpml_basename)
            features.write(tmp_filename)
            round_tripped_features = pygplates.FeatureCollection(tmp_filename)
            self.assertEqual(len(round_tripped_features), 1)
            round_tripped_feature = round_tripped_features[0]
            self.assertEqual(len(round_tripped_feature), len(feature))
            for property in feature:
                self.assertTrue(property.get_name() in [p.get_name() for p in round_tripped_feature])
                # In particular the 'gml:File' in 'gpml:rangeSet' (raster filename, band types, mime type).
                self.assertTrue(property.get_value() in [p.get_value() for p in round_tripped_feature])

        for gpml_basename, raster_basename in (('raster_geotiff.gpml', 'raster_2x2.tif'), ('raster_png.gpml', 'raster_2x2.png')):
            with tempfile.TemporaryDirectory() as tmp_dir:
                for basename in (gpml_basename, raster_basename):
                    shutil.copyfile(os.path.join(FIXTURES, basename), os.path.join(tmp_dir, basename))
                _load_and_round_trip(tmp_dir, gpml_basename)

    def test_feature_id(self):
        feature_id = self.feature.get_feature_id()
        self.assertTrue(isinstance(feature_id, pygplates.FeatureId))
        self.assertEqual('GPlates-d13bba7f-57f5-419d-bbd4-105a8e72e177', feature_id.get_string())
    
    def test_feature_id_pickle(self):
        feature_id = self.feature.get_feature_id()
        self.assertTrue(feature_id == pickle.loads(pickle.dumps(feature_id)))

    def test_feature_type(self):
        feature_type = self.feature.get_feature_type()
        self.assertTrue(isinstance(feature_type, pygplates.FeatureType))
        self.assertEqual(feature_type, pygplates.FeatureType.create_gpml('Volcano'))
        self.assertEqual(feature_type.get_default_geometry_property_name(), pygplates.PropertyName.gpml_position)
        # Since 'gpml:NotAValidFeatureType' is not a (GPGIM) recognised type it should raise an error by default.
        self.assertRaises(pygplates.InformationModelError, pygplates.Feature,
                pygplates.FeatureType.create_gpml('NotAValidFeatureType'))
    
    def test_feature_type_pickle(self):
        feature_type = self.feature.get_feature_type()
        self.assertTrue(feature_type == pickle.loads(pickle.dumps(feature_type)))
    
    def test_scalar_type_pickle(self):
        scalar_type = pygplates.ScalarType.gpml_crustal_thickness
        self.assertTrue(scalar_type == pickle.loads(pickle.dumps(scalar_type)))

# Not including RevisionId yet since it is not really needed in the python API user (we can add it later though)...
#    def test_revision_id(self):
#        revision_id = self.feature.get_revision_id()
#        self.assertTrue(isinstance(revision_id, pygplates.RevisionId))
#        self.assertEqual('GPlates-d172eaab-931f-484e-a8b6-0605e2dacd18', revision_id.get_string())

    def test_is_iterable(self):
        """
        Features provide iteration over the properties they contain.
        """
        iter(self.feature) # Raises TypeError if not iterable

    def test_get_features(self):
        counter = 0
        for property in self.feature:
            self.assertTrue(isinstance(property, pygplates.Property))
            counter += 1
        self.assertTrue(counter == self.property_count, 
                "Expected " + str(self.property_count) + " properties, actual " + 
                str(counter) + " properties")
    
    def test_add(self):
        # Should not be able to add a second 'gpml:reconstructionPlateId'.
        self.assertRaises(pygplates.InformationModelError, self.feature.add,
                pygplates.PropertyName.create_gpml('reconstructionPlateId'), pygplates.GpmlPlateId(101))
        self.feature.remove(pygplates.PropertyName.create_gpml('reconstructionPlateId'))
        self.assertFalse(self.feature.get(pygplates.PropertyName.create_gpml('reconstructionPlateId')))
        # Should not be able to add a valid property name without an unexpected property value *type*.
        self.assertRaises(pygplates.InformationModelError, self.feature.add,
                pygplates.PropertyName.create_gpml('reconstructionPlateId'), pygplates.XsInteger(101))
        self.assertRaises(pygplates.InformationModelError, self.feature.add,
                [(pygplates.PropertyName.create_gpml('reconstructionPlateId'), pygplates.XsInteger(101)),
                (pygplates.PropertyName.create_gpml('reconstructionPlateId'), pygplates.XsInteger(102))])
        # Add back a reconstruction plate id property to keep original property count.
        self.feature.add(pygplates.PropertyName.create_gpml('reconstructionPlateId'), pygplates.GpmlPlateId(101))
        
        integer_property = self.feature.add(
                pygplates.PropertyName.create_gpml('integer'),
                pygplates.XsInteger(100),
                # 'gpml:integer' is not a (GPGIM) recognised property name...
                pygplates.VerifyInformationModel.no)
        self.assertTrue(len(self.feature) == self.property_count + 1)
        found_integer_property = None
        for property in self.feature:
            if property == integer_property:
                found_integer_property = property
                break
        self.assertTrue(found_integer_property)
        # Since 'gpml:integer' is not a (GPGIM) recognised property name it should raise an error by default.
        self.assertRaises(pygplates.InformationModelError, self.feature.add,
                pygplates.PropertyName.create_gpml('integer'),
                pygplates.XsInteger(100))
        
        # Since 'gpml:integer1', etc, is not a (GPGIM) recognised property name it should raise an error by default.
        self.assertRaises(pygplates.InformationModelError, self.feature.add,
                [(pygplates.PropertyName.create_gpml('integer1'), pygplates.XsInteger(101)),
                (pygplates.PropertyName.create_gpml('integer2'), pygplates.XsInteger(102))])
        # Add as a list of property name/value pairs.
        properties_added = self.feature.add([
                (pygplates.PropertyName.create_gpml('integer1'), pygplates.XsInteger(101)),
                (pygplates.PropertyName.create_gpml('integer2'), pygplates.XsInteger(102))],
                # 'gpml:integer' is not a (GPGIM) recognised property name...
                pygplates.VerifyInformationModel.no)
        self.assertTrue(len(self.feature) == self.property_count + 3 and len(properties_added) == 2)
        # Add as a property name and list of property values.
        properties_added = self.feature.add(
                pygplates.PropertyName.create_gpml('integer'),
                [pygplates.XsInteger(103), pygplates.XsInteger(104)],
                # 'gpml:integer' is not a (GPGIM) recognised property name...
                pygplates.VerifyInformationModel.no)
        self.assertTrue(len(self.feature) == self.property_count + 5 and len(properties_added) == 2)
        # Add as a list of property name/values pairs.
        properties_added = self.feature.add([
                (pygplates.PropertyName.create_gpml('integer3'), [pygplates.XsInteger(105), pygplates.XsInteger(106)]),
                [pygplates.PropertyName.create_gpml('integer4'), (pygplates.XsInteger(107),)],
                (pygplates.PropertyName.create_gpml('integer4'), pygplates.XsInteger(108))],
                # 'gpml:integer' is not a (GPGIM) recognised property name...
                pygplates.VerifyInformationModel.no)
        self.assertTrue(len(self.feature) == self.property_count + 9 and len(properties_added) == 4)
    
    def test_add_information_model_error_message(self):
        volcano = pygplates.Feature(pygplates.FeatureType.create_gpml('Volcano'))
        # A property name the GPGIM recognises, but not for this feature type.
        self.assertRaisesRegex(pygplates.InformationModelError, "not in the feature type's list of valid names",
                volcano.add, pygplates.PropertyName.create_gpml('leftPlate'), pygplates.GpmlPlateId(101))
        # A property name the GPGIM does not recognise at all.
        self.assertRaisesRegex(pygplates.InformationModelError, "not recognised as a valid name by the GPGIM",
                volcano.add, pygplates.PropertyName.create_gpml('myProperty'), pygplates.GpmlPlateId(101))

    def test_remove(self):
        # Find the 'gml:name' property.
        name_property = None
        for property in self.feature:
            if property.get_name() == pygplates.PropertyName.create_gml('name'):
                name_property = property
                break
        self.assertTrue(name_property)
        
        # Should not raise ValueError.
        self.feature.remove(name_property)
        self.assertTrue(len(self.feature) == self.property_count - 1)
        # Should not be able to find it now.
        missing_name_property = None
        for property in self.feature:
            if (property.get_name() == pygplates.PropertyName.create_gml('name') or
                property == name_property):
                missing_name_property = property
                break
        self.assertFalse(missing_name_property)
        # Should now raise ValueError.
        self.assertRaises(ValueError, self.feature.remove, name_property)
        
        property_to_remove1 = self.feature.add(
                pygplates.PropertyName.create_gml('name'),
                pygplates.XsString("Name1"))
        property_to_remove2 = self.feature.add(
                pygplates.PropertyName.create_gml('name'),
                pygplates.XsString("Name2"))
        self.assertTrue(len(self.feature) == self.property_count + 1)
        # Remove a sequence of properties (and testing that specifying duplicates is allowed).
        self.feature.remove([property_to_remove1, property_to_remove2, property_to_remove2])
        self.assertTrue(len(self.feature) == self.property_count - 1)
    
    def test_remove_properties_by_name(self):
        self.feature.add(
                pygplates.PropertyName.create_gml('name'),
                pygplates.XsString("property's name"))
        self.assertTrue(len(self.feature) == self.property_count + 1)
        # Should remove newly added and previously added 'name' properties.
        self.feature.remove(pygplates.PropertyName.create_gml('name'))
        self.assertTrue(len(self.feature) == self.property_count - 1)
        # Should not be able to find either now.
        missing_name_property = None
        for property in self.feature:
            if property.get_name() == pygplates.PropertyName.create_gml('name'):
                missing_name_property = property
                break
        self.assertFalse(missing_name_property)
        
        # Remove multiple property names.
        self.feature.remove([
                pygplates.PropertyName.create_gml('validTime'),
                pygplates.PropertyName.create_gpml('reconstructionPlateId')])
        self.assertTrue(len(self.feature) == self.property_count - 3)
    
    def test_remove_properties_by_predicate(self):
        self.feature.add(
                pygplates.PropertyName.create_gml('name'),
                pygplates.XsString("property's name"))
        self.assertTrue(len(self.feature) == self.property_count + 1)
        # Should remove newly added and previously added 'name' properties.
        self.feature.remove(lambda property: property.get_name() == pygplates.PropertyName.create_gml('name'))
        self.assertTrue(len(self.feature) == self.property_count - 1)
        # Should not be able to find either now.
        missing_name_property = None
        for property in self.feature:
            if property.get_name() == pygplates.PropertyName.create_gml('name'):
                missing_name_property = property
                break
        self.assertFalse(missing_name_property)
        
        # Remove using multiple property queries.
        self.feature.remove([
                lambda property: property.get_name() == pygplates.PropertyName.create_gml('validTime'),
                pygplates.PropertyName.create_gpml('reconstructionPlateId')])
        self.assertTrue(len(self.feature) == self.property_count - 3)

    def test_remove_instances(self):
        properties = list(self.feature)
        # The same instance more than once in the list (not adjacent).
        self.feature.remove([properties[0], properties[1], properties[0]])
        self.assertEqual(len(self.feature), self.property_count - 2)
        # A property instance not found raises ValueError and removes nothing.
        other_property = next(iter(pygplates.Feature.create_reconstructable_feature(
                pygplates.FeatureType.gpml_unclassified_feature, pygplates.PointOnSphere(0, 0))))
        self.assertRaises(ValueError, self.feature.remove, [properties[2], other_property])
        self.assertRaises(ValueError, self.feature.remove, [properties[2], pygplates.PropertyName.gml_name, other_property])
        self.assertRaises(ValueError, self.feature.remove, other_property)
        self.assertEqual(len(self.feature), self.property_count - 2)

    def test_add_set_unchanged_on_error(self):
        # An error part-way through adding or setting several properties leaves the feature unchanged.
        feature = pygplates.Feature(pygplates.FeatureType.gpml_coastline)
        feature.set_name('name')
        properties = list(feature)
        # A property value of the wrong type after a good one.
        self.assertRaises(pygplates.InformationModelError, feature.add,
                          pygplates.PropertyName.gml_name, [pygplates.XsString('a'), pygplates.XsInteger(1)])
        self.assertRaises(pygplates.InformationModelError, feature.add,
                          [(pygplates.PropertyName.gml_name, pygplates.XsString('a')),
                           (pygplates.PropertyName.gpml_reconstruction_plate_id, pygplates.XsString('not a plate ID'))])
        self.assertRaises(pygplates.InformationModelError, feature.set,
                          pygplates.PropertyName.gml_name, [pygplates.XsString('a'), pygplates.XsInteger(1)])
        # A property that can occur at most once, given twice in the same call.
        self.assertRaises(pygplates.InformationModelError, feature.add,
                          pygplates.PropertyName.gpml_reconstruction_plate_id,
                          [pygplates.GpmlPlateId(1), pygplates.GpmlPlateId(2)])
        self.assertRaises(pygplates.InformationModelError, feature.add,
                          [(pygplates.PropertyName.gpml_reconstruction_plate_id, pygplates.GpmlPlateId(1)),
                           (pygplates.PropertyName.gpml_reconstruction_plate_id, pygplates.GpmlPlateId(2))])
        self.assertEqual(list(feature), properties)
        self.assertEqual(feature.get_name(), 'name')
        # What succeeds is still added, and returned as before.
        self.assertTrue(isinstance(feature.add(pygplates.PropertyName.gml_name, pygplates.XsString('a')), pygplates.Property))
        self.assertEqual(len(feature.add(pygplates.PropertyName.gml_name, [pygplates.XsString('b'), pygplates.XsString('c')])), 2)
        self.assertEqual(len(feature.add([(pygplates.PropertyName.gml_name, pygplates.XsString('d')),
                                          (pygplates.PropertyName.gpml_reconstruction_plate_id, pygplates.GpmlPlateId(1))])), 2)
        self.assertEqual(len(feature), len(properties) + 5)
        # No values to add: nothing added, and nothing checked, even for a property name the feature type doesn't allow
        # (as before, when each value was checked as it was added).
        not_allowed = pygplates.PropertyName.create_gpml('notAllowedHere')
        self.assertEqual(feature.add(not_allowed, []), [])
        self.assertEqual(feature.add([(not_allowed, [])]), [])
        self.assertEqual(len(feature), len(properties) + 5)

    def test_predicate_truth_value(self):
        # A predicate's result is tested for truth, so it need not be a 'bool'.
        self.assertEqual(len(self.feature.get(lambda property: 'yes', pygplates.PropertyReturn.all)), len(self.feature))
        self.assertFalse(self.feature.get(lambda property: [], pygplates.PropertyReturn.all))
        self.assertTrue(self.feature.get_value(lambda property: numpy.bool_(property.get_name() == pygplates.PropertyName.gpml_reconstruction_plate_id)))
        self.assertTrue(self.feature.get_geometry(lambda property: 'yes'))
        self.assertTrue(self.feature.get_geometries(lambda property: [1]))
        self.feature.remove(lambda property: [])
        self.assertEqual(len(self.feature), self.property_count)
        # A query that isn't a PropertyName, callable or None raises TypeError
        # (rather than "'str' object is not callable", or None for a feature with no properties).
        for feature in (self.feature, pygplates.Feature()):
            self.assertRaises(TypeError, feature.get, 'gml:name')
            self.assertRaises(TypeError, feature.get_value, 'gml:name')
            self.assertRaises(TypeError, feature.get_geometry, 'gpml:position')
            self.assertRaises(TypeError, feature.get_geometries, 'gpml:position')
            self.assertRaises(TypeError, feature.get_topological_geometry, 'gpml:boundary')
            self.assertRaises(TypeError, feature.remove, 'gml:name')
        self.feature.remove(lambda property: numpy.bool_(True))
        self.assertEqual(len(self.feature), 0)

    def test_set(self):
        # Should not be able to set two 'gpml:reconstructionPlateId' properties.
        self.assertRaises(pygplates.InformationModelError, self.feature.set,
                pygplates.PropertyName.create_gpml('reconstructionPlateId'),
                [pygplates.GpmlPlateId(101), pygplates.GpmlPlateId(102)])
        self.feature.remove(pygplates.PropertyName.create_gpml('reconstructionPlateId'))
        self.assertFalse(self.feature.get(pygplates.PropertyName.create_gpml('reconstructionPlateId')))
        # Should not be able to set a valid property name without an unexpected property value *type*.
        self.assertRaises(pygplates.InformationModelError, self.feature.set,
                pygplates.PropertyName.create_gpml('reconstructionPlateId'), pygplates.XsInteger(101))
        
        self.feature.set(pygplates.PropertyName.create_gpml('reconstructionPlateId'), pygplates.GpmlPlateId(10001))
        self.assertTrue(self.feature.get_reconstruction_plate_id() == 10001)
        # Number of properties should remain unchanged since just changing a property.
        self.assertTrue(len(self.feature) == self.property_count)
        
        integer_property = self.feature.set(
                pygplates.PropertyName.create_gpml('integer'),
                pygplates.XsInteger(100),
                # 'gpml:integer' is not a (GPGIM) recognised property name...
                pygplates.VerifyInformationModel.no)
        self.assertTrue(len(self.feature) == self.property_count + 1)
        self.assertTrue(self.feature.get_value(pygplates.PropertyName.create_gpml('integer')).get_integer() == 100)
        # Since 'gpml:integer' is not a (GPGIM) recognised property name it should raise an error by default.
        self.assertRaises(pygplates.InformationModelError, self.feature.set,
                pygplates.PropertyName.create_gpml('integer'),
                pygplates.XsInteger(101))
        
        # Since 'gpml:integer', etc, is not a (GPGIM) recognised property name it should raise an error by default.
        self.assertRaises(pygplates.InformationModelError, self.feature.set,
                pygplates.PropertyName.create_gpml('integer'),
                pygplates.XsInteger(102))
        self.assertTrue(len(self.feature) == self.property_count + 1)
        self.assertTrue(self.feature.get_value(pygplates.PropertyName.create_gpml('integer')).get_integer() == 100)
        integer_property = self.feature.set(
                pygplates.PropertyName.create_gpml('integer'),
                pygplates.XsInteger(102),
                # 'gpml:integer' is not a (GPGIM) recognised property name...
                pygplates.VerifyInformationModel.no)
        self.assertTrue(len(self.feature) == self.property_count + 1)
        self.assertTrue(self.feature.get_value(pygplates.PropertyName.create_gpml('integer')).get_integer() == 102)
        # Set as a property name and list of property values.
        properties_set = self.feature.set(
                pygplates.PropertyName.create_gpml('integer'),
                [pygplates.XsInteger(103), pygplates.XsInteger(104)],
                # 'gpml:integer' is not a (GPGIM) recognised property name...
                pygplates.VerifyInformationModel.no)
        self.assertTrue(len(self.feature) == self.property_count + 2 and len(properties_set) == 2)
        # Value 100 should have been removed by latest 'set()'.
        self.assertTrue(pygplates.XsInteger(100) not in
                self.feature.get_value(pygplates.PropertyName.create_gpml('integer'), property_return=pygplates.PropertyReturn.all))
        self.assertTrue(pygplates.XsInteger(103) in
                self.feature.get_value(pygplates.PropertyName.create_gpml('integer'), property_return=pygplates.PropertyReturn.all))
        self.assertTrue(pygplates.XsInteger(104) in
                self.feature.get_value(pygplates.PropertyName.create_gpml('integer'), property_return=pygplates.PropertyReturn.all))
        # Value 100 should have been removed by latest 'set()'.
        self.assertTrue(100 not in [property.get_value().get_integer() for property in properties_set])
        self.assertTrue(103 in [property.get_value().get_integer() for property in properties_set])
        self.assertTrue(104 in [property.get_value().get_integer() for property in properties_set])
        integer_properties = self.feature.set(
                pygplates.PropertyName.create_gpml('integer'),
                [pygplates.XsInteger(105)],
                # 'gpml:integer' is not a (GPGIM) recognised property name...
                pygplates.VerifyInformationModel.no)
        self.assertTrue(len(self.feature) == self.property_count + 1)
        self.assertTrue(len(integer_properties) == 1)
        self.assertTrue(integer_properties[0].get_value().get_integer() == 105)
        self.assertTrue(self.feature.get_value(pygplates.PropertyName.create_gpml('integer')).get_integer() == 105)
        
        # Can add more than one conjugate plate ID (according to the GPGIM).
        new_feature = pygplates.Feature(pygplates.FeatureType.create_gpml('Isochron'))
        conjugate_plate_ids = new_feature.set(pygplates.PropertyName.create_gpml('conjugatePlateId'), (pygplates.GpmlPlateId(10002), pygplates.GpmlPlateId(10003)))
        self.assertTrue(len(conjugate_plate_ids) == 2)
        conjugate_plate_ids = new_feature.get_conjugate_plate_id([], pygplates.PropertyReturn.all)
        self.assertTrue(len(conjugate_plate_ids) == 2)
        self.assertTrue(len(new_feature) == 2)
        self.assertTrue(10002 in conjugate_plate_ids)
        self.assertTrue(10003 in conjugate_plate_ids)
        conjugate_plate_ids = new_feature.set(pygplates.PropertyName.create_gpml('conjugatePlateId'), (pygplates.GpmlPlateId(10004), ))
        self.assertTrue(len(new_feature) == 1)
        self.assertTrue(len(conjugate_plate_ids) == 1)
        self.assertTrue(new_feature.get_conjugate_plate_id() == 10004)
        conjugate_plate_id = new_feature.set(pygplates.PropertyName.create_gpml('conjugatePlateId'), pygplates.GpmlPlateId(10005))
        self.assertTrue(conjugate_plate_id.get_value().get_plate_id() == 10005)
        self.assertTrue(len(new_feature) == 1)
        self.assertTrue(new_feature.get_conjugate_plate_id() == 10005)
    

class FeatureCollectionCase(unittest.TestCase):

    def setUp(self):
        self.volcanoes_filename = os.path.join(FIXTURES, 'volcanoes.gpml')
        # The volcanoes file contains 4 volcanoes
        self.feature_count = 4
        self.feature_collection = pygplates.FeatureCollectionFileFormatRegistry().read(self.volcanoes_filename)

    def test_read_write(self):
        feature_collection = pygplates.FeatureCollection(self.volcanoes_filename) 
        self.assertTrue(len(feature_collection) == 4)
        
        def _internal_test_read_write(test_case, feature_collection, tmp_filename):
            tmp_filename = os.path.join(FIXTURES, tmp_filename)
            feature_collection.write(tmp_filename)
            self.assertTrue(os.path.isfile(tmp_filename))
            feature_collection = pygplates.FeatureCollection(tmp_filename) 
            self.assertTrue(len(feature_collection) == 4)
            feature_collections = pygplates.FeatureCollection.read([tmp_filename, tmp_filename])
            self.assertTrue(len(feature_collections) == 2)
            self.assertTrue(len(feature_collections[0]) == 4 and len(feature_collections[1]) == 4)
            os.remove(tmp_filename)

            # In case an OGR format file (which also has shapefile mapping XML file).
            if os.path.isfile(tmp_filename + '.gplates.xml'):
                os.remove(tmp_filename + '.gplates.xml')
            
            # For Shapefile.
            if tmp_filename.endswith('.shp'):
                tmp_base_filename = tmp_filename[:-len('.shp')]
                if os.path.isfile(tmp_base_filename + '.dbf'):
                    os.remove(tmp_base_filename + '.dbf')
                if os.path.isfile(tmp_base_filename + '.prj'):
                    os.remove(tmp_base_filename + '.prj')
                if os.path.isfile(tmp_base_filename + '.shx'):
                    os.remove(tmp_base_filename + '.shx')
        
        # Test read/write to different format (eg, GPML, Shapefile, GeoJSON, etc).
        _internal_test_read_write(self, feature_collection, 'tmp.gpml')  # GPML
        _internal_test_read_write(self, feature_collection, 'tmp.gpmlz')  # GPMLZ
        _internal_test_read_write(self, feature_collection, 'tmp.dat')  # PLATES4
        _internal_test_read_write(self, feature_collection, 'tmp.shp')  # Shapefile
        _internal_test_read_write(self, feature_collection, 'tmp.gmt')  # OGRGMT
        _internal_test_read_write(self, feature_collection, 'tmp.geojson')  # GeoJSON
        _internal_test_read_write(self, feature_collection, 'tmp.json')  # GeoJSON
        _internal_test_read_write(self, feature_collection, 'tmp.gpkg')  # GeoPackage

        # Test PathLike file paths (see PEP 519 and https://docs.python.org/3/library/os.html#os.PathLike).
        # For example, "pathlib.Path" imported with "from pathlib import Path".
        if sys.version_info >= (3, 6):  # os.PathLike new in Python 3.6
            # Test anything that is PathLike.
            class PathLike(object):
                def __init__(self, path):
                    self.path = path
                def __fspath__(self):
                    return str(self.path)
            
            feature_collection = pygplates.FeatureCollection(self.volcanoes_filename)
            tmp_filename = 'tmp.gpml'

            # Test write and then read of PathLike.
            feature_collection.write(PathLike(tmp_filename))
            self.assertTrue(os.path.isfile(tmp_filename))
            feature_collection_from_pathlike = pygplates.FeatureCollection.read(PathLike(tmp_filename))
            self.assertTrue(len(feature_collection_from_pathlike) == self.feature_count)
            os.remove(tmp_filename)
            # Test write and then read of pathlib.Path.
            from pathlib import Path  # pathlib new in Python 3.4
            feature_collection.write(Path(tmp_filename))
            self.assertTrue(os.path.isfile(tmp_filename))
            feature_collection_from_path = pygplates.FeatureCollection.read(Path(tmp_filename))
            self.assertTrue(len(feature_collection_from_path) == self.feature_count)
            os.remove(tmp_filename)

    @staticmethod
    def _get_poles(feature_collection):
        # Each pole as (fixed plate, moving plate, time, enabled), in file order.
        poles = []
        for feature in feature_collection:
            total_reconstruction_pole = feature.get_total_reconstruction_pole()
            if total_reconstruction_pole is None:  # eg, the '.grot' header's metadata feature
                continue
            fixed_plate_id, moving_plate_id, rotation_sampling = total_reconstruction_pole
            for time_sample in rotation_sampling:
                poles.append((fixed_plate_id, moving_plate_id, time_sample.get_time(), time_sample.is_enabled()))
        return poles

    def test_grot_round_trip(self):
        # A '.grot' written by pyGPlates must read back with the same poles: it once used the '.rot'
        # syntax for disabled poles ('999' plate IDs and '!' markers), which the '.grot' reader takes
        # as enabled poles of plate 999 (and whose multi-line attributes made it read forever).
        grot_text = (
                '@GPLATESROTATIONFILE:version"1.0"\n'
                '@DC:namespace"http://purl.org/dc/elements/1.1/"\n'
                '\n'
                '> @MPRS:pid"801" @MPRS:code"AUS" @MPRS:name"Australia"\n'
                '801  0.0   90.0    0.0    0.0  000 @C"present day"\n'
                '801 10.0   10.0   20.0    5.0  000 @C"one"\n'
                '@REF"""a multi-line\n'
                'reference"""\n'
                '801 20.0   11.0   21.0    9.0  000 @C"two"\n'
                '#801 30.0  12.0   22.0   13.0  000 @C"disabled"\n'
                '@REF"""opened and closed on one line"""\n'
                '801 40.0   13.0   23.0   17.0  000\n')
        expected_poles = [
                (0, 801, 0.0, True),
                (0, 801, 10.0, True),
                (0, 801, 20.0, True),
                (0, 801, 30.0, False),
                # Not swallowed by the one-line triple-quoted attribute before it.
                (0, 801, 40.0, True)]

        with tempfile.TemporaryDirectory() as tmp_dir:
            grot_filename = os.path.join(tmp_dir, 'rotations.grot')
            with open(grot_filename, 'w') as grot_file:
                grot_file.write(grot_text)
            self.assertEqual(self._get_poles(pygplates.FeatureCollection(grot_filename)), expected_poles)

            written_filename = os.path.join(tmp_dir, 'written.grot')
            pygplates.FeatureCollection(grot_filename).write(written_filename)
            self.assertEqual(self._get_poles(pygplates.FeatureCollection(written_filename)), expected_poles)
            with open(written_filename) as written_file:
                written_text = written_file.read()
            self.assertNotIn(' !', written_text)
            self.assertNotIn('999', written_text)
            self.assertIn('#801 ', written_text)
            self.assertIn('\n@REF"""a multi-line\nreference"""\n', written_text)

            # Writing what was read back gives the same file.
            rewritten_filename = os.path.join(tmp_dir, 'rewritten.grot')
            pygplates.FeatureCollection(written_filename).write(rewritten_filename)
            with open(rewritten_filename) as rewritten_file:
                self.assertEqual(rewritten_file.read(), written_text)

    def test_ogr_reconstruction_method_round_trip(self):
        # The reconstruction method 'ByPlateId' (the GPGIM value) was lost when read back from an OGR format
        # (the reader only accepted 'ByPlateID').
        feature = pygplates.Feature.create_reconstructable_feature(
                pygplates.FeatureType.gpml_mid_ocean_ridge, pygplates.PointOnSphere(0, 0), reconstruction_plate_id=801)
        feature.set_enumeration(pygplates.PropertyName.gpml_reconstruction_method, 'ByPlateId')
        with tempfile.TemporaryDirectory() as tmp_dir:
            for extension in ('shp', 'geojson', 'gpkg'):
                filename = os.path.join(tmp_dir, 'reconstruction_method.' + extension)
                pygplates.FeatureCollection([feature]).write(filename)
                read_feature = next(iter(pygplates.FeatureCollection(filename)))
                self.assertEqual(read_feature.get_enumeration(pygplates.PropertyName.gpml_reconstruction_method), 'ByPlateId', extension)

    def test_gpml_write_prints_nothing(self):
        # Writing GPML once printed "Popping namespace stack." (a leftover debug line) to stdout whenever an
        # element declared a namespace (eg, a feature type that keeps the GPML namespace prefix of the file it
        # was read from). Check in a separate process, since it's printed by C++ (not to Python's 'sys.stdout').
        script = (
                'import os, sys, tempfile, pygplates\n'
                'feature = pygplates.Feature.create_reconstructable_feature(\n'
                '        pygplates.FeatureType.gpml_coastline, pygplates.PointOnSphere(0, 0), reconstruction_plate_id=801)\n'
                'with tempfile.TemporaryDirectory() as tmp_dir:\n'
                '    filename = os.path.join(tmp_dir, "feature.gpml")\n'
                '    pygplates.FeatureCollection([feature]).write(filename)\n'
                '    with open(filename, encoding="utf-8") as gpml_file:\n'
                '        gpml_text = gpml_file.read()\n'
                '    with open(filename, "w", encoding="utf-8") as gpml_file:\n'
                '        gpml_file.write(gpml_text.replace("xmlns:gpml=", "xmlns:gx=").replace("gpml:", "gx:"))\n'
                '    pygplates.FeatureCollection(filename).write(os.path.join(tmp_dir, "rewritten.gpml"))\n')
        environment = dict(os.environ, PYTHONPATH=os.pathsep.join(path for path in sys.path if path))
        result = subprocess.run([sys.executable, '-c', script], capture_output=True, text=True, env=environment)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, '')

    def test_grot_crossover_round_trip(self):
        # Two sequences of one moving plate (a crossover) share an 'MPRS:pid'. Writing the second one
        # once also wrote the first one's poles again (and more of them on every save).
        grot_text = (
                '> @MPRS:pid"801" @MPRS:code"AUS" @MPRS:name"Australia"\n'
                '801  0.0   90.0    0.0    0.0  701\n'
                '801 10.0   10.0   20.0    5.0  701\n'
                '> @MPRS:pid"801" @MPRS:code"AUS" @MPRS:name"Australia"\n'
                '801 10.0   10.0   20.0    5.0  501\n'
                '801 20.0   11.0   21.0    9.0  501\n')
        expected_poles = [
                (701, 801, 0.0, True),
                (701, 801, 10.0, True),
                (501, 801, 10.0, True),
                (501, 801, 20.0, True)]

        with tempfile.TemporaryDirectory() as tmp_dir:
            filename = os.path.join(tmp_dir, 'rotations.grot')
            with open(filename, 'w') as grot_file:
                grot_file.write(grot_text)
            self.assertEqual(self._get_poles(pygplates.FeatureCollection(filename)), expected_poles)

            # Saved twice, the poles are unchanged.
            for _ in range(2):
                written_filename = os.path.join(tmp_dir, 'written.grot')
                pygplates.FeatureCollection(filename).write(written_filename)
                self.assertEqual(self._get_poles(pygplates.FeatureCollection(written_filename)), expected_poles)
                filename = os.path.join(tmp_dir, 'rotations2.grot')
                os.replace(written_filename, filename)

    def test_grot_unclosed_multi_line_attribute(self):
        # An unclosed triple-quoted attribute on a pole line once made the reader loop forever.
        with tempfile.TemporaryDirectory() as tmp_dir:
            grot_filename = os.path.join(tmp_dir, 'rotations.grot')
            with open(grot_filename, 'w') as grot_file:
                grot_file.write(
                        '801  0.0   90.0    0.0    0.0  000\n'
                        '801 10.0   10.0   20.0    5.0  000 @REF"""never closed\n'
                        '801 20.0   11.0   21.0    9.0  000\n')
            self.assertEqual(
                    self._get_poles(pygplates.FeatureCollection(grot_filename)),
                    [(0, 801, 0.0, True), (0, 801, 10.0, True), (0, 801, 20.0, True)])

            # On a line of its own, it must not take the rest of the file (and its poles) with it.
            with open(grot_filename, 'w') as grot_file:
                grot_file.write(
                        '801  0.0   90.0    0.0    0.0  000\n'
                        '@REF"""never closed\n'
                        '801 10.0   10.0   20.0    5.0  000\n'
                        '801 20.0   11.0   21.0    9.0  000\n')
            self.assertEqual(
                    self._get_poles(pygplates.FeatureCollection(grot_filename)),
                    [(0, 801, 0.0, True), (0, 801, 10.0, True), (0, 801, 20.0, True)])

    def test_grot_rejected_pole_line(self):
        # A pole line the reader rejects (here moving plate equals fixed plate, as in a '999 ... 999'
        # comment line) once added the previous pole again, with the rejected line's attributes.
        with tempfile.TemporaryDirectory() as tmp_dir:
            grot_filename = os.path.join(tmp_dir, 'rotations.grot')
            with open(grot_filename, 'w') as grot_file:
                grot_file.write(
                        '801  0.0   90.0    0.0    0.0  000\n'
                        '801 10.0   10.0   20.0    5.0  000\n'
                        '999  0.0    0.0    0.0    0.0  999 @C"a comment line"\n'
                        '801 20.0   11.0   21.0    9.0  000\n')
            self.assertEqual(
                    self._get_poles(pygplates.FeatureCollection(grot_filename)),
                    [(0, 801, 0.0, True), (0, 801, 10.0, True), (0, 801, 20.0, True)])

    def test_grot_line_closing_and_opening_attributes(self):
        # A line can close one multi-line attribute and open another; the reader must not stop there.
        with tempfile.TemporaryDirectory() as tmp_dir:
            grot_filename = os.path.join(tmp_dir, 'rotations.grot')
            with open(grot_filename, 'w') as grot_file:
                grot_file.write(
                        '801  0.0   90.0    0.0    0.0  000\n'
                        '@A"""a1\n'
                        'a2""" @B"""b1\n'
                        'b2"""\n'
                        '801 10.0   10.0   20.0    5.0  000\n')
            self.assertEqual(
                    self._get_poles(pygplates.FeatureCollection(grot_filename)),
                    [(0, 801, 0.0, True), (0, 801, 10.0, True)])
            # Both attributes are kept, with their content (pole metadata isn't in the pyGPlates API).
            written_filename = os.path.join(tmp_dir, 'written.grot')
            pygplates.FeatureCollection(grot_filename).write(written_filename)
            with open(written_filename) as written_file:
                written_text = written_file.read()
            self.assertIn('@A"""a1\na2"""\n', written_text)
            self.assertIn('@B"""b1\nb2"""\n', written_text)

    def test_rot_to_grot(self):
        # A '.rot' comment is written to '.grot' as a 'C' attribute. Written bare after the fixed
        # plate ID, a comment starting with digits would read back as part of that plate ID.
        with tempfile.TemporaryDirectory() as tmp_dir:
            rot_filename = os.path.join(tmp_dir, 'rotations.rot')
            with open(rot_filename, 'w') as rot_file:
                rot_file.write(
                        '801  0.0 90.0  0.0  0.0 000 !present day\n'
                        '801 10.0 10.0 20.0  5.0 000 !123 starts with digits\n'
                        '999 20.0 11.0 21.0  9.0 000 !disabled\n'
                        '801 30.0 12.0 22.0 13.0 000 !a "quoted" word\n')
            expected_poles = [
                    (0, 801, 0.0, True),
                    (0, 801, 10.0, True),
                    (0, 801, 20.0, False),
                    (0, 801, 30.0, True)]
            rotations = pygplates.FeatureCollection(rot_filename)
            self.assertEqual(self._get_poles(rotations), expected_poles)

            grot_filename = os.path.join(tmp_dir, 'rotations.grot')
            rotations.write(grot_filename)
            self.assertEqual(self._get_poles(pygplates.FeatureCollection(grot_filename)), expected_poles)
            with open(grot_filename) as grot_file:
                grot_text = grot_file.read()
            self.assertIn(' @C"123 starts with digits"', grot_text)
            # An attribute value can't hold a double quote.
            self.assertIn(' @C"a \'quoted\' word"', grot_text)

    def test_write_no_geometries_to_ogr(self):
        # With nothing an OGR format can hold, writing raises rather than creating no file.
        topologies = pygplates.FeatureCollection(os.path.join(FIXTURES, 'topologies.gpml'))
        topological_features = pygplates.FeatureCollection([
                feature for feature in topologies
                if feature.get_feature_type().get_name().startswith('Topological')])
        self.assertTrue(len(topological_features) > 0)
        self.assertTrue(len(topological_features) < len(topologies))  # the fixture also has plain geometries

        with tempfile.TemporaryDirectory() as tmp_dir:
            for feature_collection in (topological_features, pygplates.FeatureCollection()):
                for basename in ('tmp.shp', 'tmp.geojson', 'tmp.gpkg', 'tmp.gmt'):
                    self.assertRaises(pygplates.GPlatesError, feature_collection.write, os.path.join(tmp_dir, basename))
            # Not even the '.gplates.xml' attribute mapping file.
            self.assertEqual(os.listdir(tmp_dir), [])

            # And an existing file of that name is left as it was.
            existing_filename = os.path.join(tmp_dir, 'existing.shp')
            existing_features = pygplates.FeatureCollection(self.volcanoes_filename)
            existing_features.write(existing_filename)
            self.assertRaises(pygplates.GPlatesError, topological_features.write, existing_filename)
            self.assertEqual(len(pygplates.FeatureCollection(existing_filename)), len(existing_features))

    def test_write_points_and_multi_points_to_ogr(self):
        # Multi-points go in a file of their own, not a second layer of the points' file: GeoJSON and
        # OGR GMT can't hold a second layer (writing raised), and only a file's first layer is read
        # (the multi-points in a GeoPackage were lost).
        def create_feature(geometry):
            return pygplates.Feature.create_reconstructable_feature(
                    pygplates.FeatureType.gpml_unclassified_feature, geometry, reconstruction_plate_id=801)
        features = [
                create_feature(pygplates.PointOnSphere(10, 20)),
                create_feature(pygplates.MultiPointOnSphere([(0, 0), (5, 5)])),
                create_feature(pygplates.PolylineOnSphere([(0, 0), (10, 10)]))]

        def read_back_files(tmp_dir, extension):
            # Each geometry type is in its own file, in a sub-directory named after the file.
            return {filename: pygplates.FeatureCollection(os.path.join(tmp_dir, 'tmp', filename))
                    for filename in os.listdir(os.path.join(tmp_dir, 'tmp'))
                    if filename.endswith('.' + extension)}

        for extension in ('shp', 'geojson', 'gpkg', 'gmt'):
            with tempfile.TemporaryDirectory() as tmp_dir:
                pygplates.FeatureCollection(features).write(os.path.join(tmp_dir, 'tmp.' + extension))
                read_back = read_back_files(tmp_dir, extension)
                self.assertEqual(
                        sorted(read_back),
                        ['tmp_multi_point.' + extension, 'tmp_point.' + extension, 'tmp_polyline.' + extension])
                self.assertEqual(len(read_back['tmp_point.' + extension]), 1)
                self.assertEqual(len(read_back['tmp_polyline.' + extension]), 1)
                # GDAL reads an OGR GMT multi-point back with no points, so pyGPlates gets no feature.
                if extension != 'gmt':
                    self.assertEqual(len(read_back['tmp_multi_point.' + extension]), 1)
                    self.assertEqual(
                            read_back['tmp_multi_point.' + extension][0].get_geometry(),
                            pygplates.MultiPointOnSphere([(0, 0), (5, 5)]))

            # Exporting reconstructed geometries uses the same writer (but has no GeoPackage export).
            if extension == 'gpkg':
                continue
            with tempfile.TemporaryDirectory() as tmp_dir:
                snapshot = pygplates.ReconstructSnapshot(features, pygplates.RotationModel([]), 0)
                snapshot.export_reconstructed_geometries(os.path.join(tmp_dir, 'tmp.' + extension))
                self.assertEqual(
                        sorted(read_back_files(tmp_dir, extension)),
                        ['tmp_multi_point.' + extension, 'tmp_point.' + extension, 'tmp_polyline.' + extension])

            # Points and multi-points only. The export counts geometry types by visiting the
            # reconstructed geometries, and that once missed multi-points, so this looked like one
            # geometry type, and both went to the one file.
            with tempfile.TemporaryDirectory() as tmp_dir:
                snapshot = pygplates.ReconstructSnapshot(features[:2], pygplates.RotationModel([]), 0)
                snapshot.export_reconstructed_geometries(os.path.join(tmp_dir, 'tmp.' + extension))
                self.assertEqual(
                        sorted(read_back_files(tmp_dir, extension)),
                        ['tmp_multi_point.' + extension, 'tmp_point.' + extension])

            # Points only, but the export writes a feature's two points as one multi-point, so a
            # multi-point arrives where only points were expected. It goes in a file beside the
            # points' file (there is no sub-directory, since the export saw one geometry type).
            two_point_feature = create_feature(pygplates.PointOnSphere(30, 40))
            two_point_feature.set_geometry([pygplates.PointOnSphere(30, 40), pygplates.PointOnSphere(35, 45)])
            with tempfile.TemporaryDirectory() as tmp_dir:
                snapshot = pygplates.ReconstructSnapshot(
                        [features[0], two_point_feature], pygplates.RotationModel([]), 0)
                snapshot.export_reconstructed_geometries(os.path.join(tmp_dir, 'tmp.' + extension))
                exported = sorted(filename for filename in os.listdir(tmp_dir) if filename.endswith('.' + extension))
                self.assertEqual(exported, ['tmp.' + extension, 'tmp_multi_point.' + extension])
                self.assertEqual(len(pygplates.FeatureCollection(os.path.join(tmp_dir, 'tmp.' + extension))), 1)
                if extension != 'gmt':  # GDAL reads OGR GMT multi-points back empty (see above)
                    self.assertEqual(
                            len(pygplates.FeatureCollection(os.path.join(tmp_dir, 'tmp_multi_point.' + extension))), 1)

    def test_rewrite_ogr_gmt_keeps_files_in_current_directory(self):
        # Rewriting an OGR GMT file of several geometry types removes the old files in its
        # sub-directory. It once removed files of those names in the current directory instead.
        features = pygplates.FeatureCollection([
                pygplates.Feature.create_reconstructable_feature(
                        pygplates.FeatureType.gpml_unclassified_feature, geometry, reconstruction_plate_id=801)
                for geometry in (pygplates.PointOnSphere(10, 20), pygplates.PolylineOnSphere([(0, 0), (10, 10)]))])
        original_working_dir = os.getcwd()
        with tempfile.TemporaryDirectory() as tmp_dir:
            os.chdir(tmp_dir)
            try:
                unrelated_filename = os.path.join(tmp_dir, 'tmp_point.gmt')
                with open(unrelated_filename, 'w') as unrelated_file:
                    unrelated_file.write('not written by this test')
                features.write(os.path.join(tmp_dir, 'tmp.gmt'))
                features.write(os.path.join(tmp_dir, 'tmp.gmt'))  # the second write removes the old files
                self.assertTrue(os.path.isfile(unrelated_filename))
                self.assertEqual(len(pygplates.FeatureCollection(os.path.join(tmp_dir, 'tmp', 'tmp_point.gmt'))), 1)
            finally:
                os.chdir(original_working_dir)

    def test_construct(self):
        # Create new empty feature collection.
        new_feature_collection = pygplates.FeatureCollection()
        self.assertEqual(len(new_feature_collection), 0)
        # Create new feature collection from existing features.
        new_feature_collection = pygplates.FeatureCollection([feature for feature in self.feature_collection])
        self.assertEqual(len(new_feature_collection), len(self.feature_collection))
        # A feature collection is also an iterable over features.
        new_feature_collection = pygplates.FeatureCollection(self.feature_collection)
        self.assertEqual(len(new_feature_collection), len(self.feature_collection))
        # Modifications to feature list (not features themselves) should not affect original
        # since 'new_feature_collection' is a shallow copy.
        new_feature_collection.remove(lambda feature: True)
        self.assertTrue(len(new_feature_collection) != len(self.feature_collection))

        feature_collection_from_file = pygplates.FeatureCollection(self.volcanoes_filename)
        self.assertTrue(len(feature_collection_from_file) == self.feature_count)

        # Test PathLike file paths (see PEP 519 and https://docs.python.org/3/library/os.html#os.PathLike).
        # For example, "pathlib.Path" imported with "from pathlib import Path".
        if sys.version_info >= (3, 6):  # os.PathLike new in Python 3.6
            # Test anything that is PathLike.
            class PathLike(object):
                def __init__(self, path):
                    self.path = path
                def __fspath__(self):
                    return str(self.path)
            
            feature_collection_from_pathlike = pygplates.FeatureCollection(PathLike(self.volcanoes_filename))
            self.assertTrue(len(feature_collection_from_pathlike) == self.feature_count)
            # Test pathlib.Path.
            from pathlib import Path  # pathlib new in Python 3.4
            feature_collection_from_path = pygplates.FeatureCollection(Path(self.volcanoes_filename))
            self.assertTrue(len(feature_collection_from_path) == self.feature_count)

    def test_clone(self):
        # Modify original and make sure clone is not affected.
        feature_collection_clone = self.feature_collection.clone()
        self.assertTrue(len(feature_collection_clone) == len(self.feature_collection))
        feature_collection_clone.remove(pygplates.FeatureType.create_gpml('Volcano'))
        self.assertTrue(len(feature_collection_clone) != len(self.feature_collection))

    def test_len(self):
        self.assertEqual(len(self.feature_collection), self.feature_count)

    def test_get_item(self):
        for feature_index, feature in enumerate(self.feature_collection):
            self.assertTrue(feature == self.feature_collection[feature_index])

    # Disabled until the 'feature/pygplates-model-revisions' branch lands, because currently
    # '*feature_iter = feature' does not do anything (since '*feature_iter' just returns a
    # non-null pointer).
    if (False):
        def test_set_item(self):
            shallow_copy_feature_collection = pygplates.FeatureCollection(self.feature_collection)

            self.assertTrue(len(shallow_copy_feature_collection) == len(self.feature_collection))
            for feature_index in range(len(shallow_copy_feature_collection)):
                shallow_copy_feature_collection[feature_index] = self.feature_collection[feature_index]
            self.assertTrue(len(shallow_copy_feature_collection) == len(self.feature_collection))
            for feature_index in range(len(shallow_copy_feature_collection)):
                self.assertTrue(shallow_copy_feature_collection[feature_index] == self.feature_collection[feature_index])
                self.assertTrue(shallow_copy_feature_collection[feature_index].get_feature_id() == self.feature_collection[feature_index].get_feature_id())

            self.assertTrue(len(shallow_copy_feature_collection) == len(self.feature_collection))
            for feature_index in range(len(shallow_copy_feature_collection)):
                shallow_copy_feature_collection[feature_index] = self.feature_collection[feature_index].clone()  # Cloned feature
            self.assertTrue(len(shallow_copy_feature_collection) == len(self.feature_collection))
            for feature_index in range(len(shallow_copy_feature_collection)):
                self.assertTrue(shallow_copy_feature_collection[feature_index] != self.feature_collection[feature_index])
                self.assertTrue(shallow_copy_feature_collection[feature_index].get_feature_id() != self.feature_collection[feature_index].get_feature_id())

    def test_is_iterable(self):
        """
        Feature collections provide iteration over the features they contain.
        """
        iter(self.feature_collection) # Raises TypeError if not iterable

    def test_get_features(self):
        counter = 0
        for feature in self.feature_collection:
            self.assertTrue(isinstance(feature, pygplates.Feature))
            counter += 1
        self.assertTrue(counter == self.feature_count, 
                "Expected " + str(self.feature_count) + " features, actual " + 
                str(counter) + " features")
    
    def test_add(self):
        # Create a feature with a new unique feature ID.
        feature_with_integer_property = pygplates.Feature()
        feature_with_integer_property.add(
                pygplates.PropertyName.create_gpml('integer'),
                pygplates.XsInteger(100),
                # 'gpml:integer' is not a (GPGIM) recognised property name...
                pygplates.VerifyInformationModel.no)
        self.feature_collection.add(feature_with_integer_property)
        self.assertTrue(len(self.feature_collection) == self.feature_count + 1)
        # Should be able to find it in the collection.
        found_feature_with_integer_property = None
        for feature in self.feature_collection:
            if feature.get_feature_id() == feature_with_integer_property.get_feature_id():
                found_feature_with_integer_property = feature
                break
        self.assertTrue(found_feature_with_integer_property)
        # Added feature should have one property.
        self.assertTrue(len(found_feature_with_integer_property) == 1)
        self.assertTrue(next(iter(found_feature_with_integer_property)).get_value().get_integer() == 100)
        
        # Remove and add again as a list.
        self.feature_collection.remove(feature_with_integer_property)
        self.assertTrue(len(self.feature_collection) == self.feature_count)
        self.feature_collection.add([feature_with_integer_property])
        self.assertTrue(len(self.feature_collection) == self.feature_count + 1)
    
    def test_remove(self):
        # Get the first and second features.
        feature_iter = iter(self.feature_collection)
        feature_to_remove1 = next(feature_iter)
        feature_to_remove2 = next(feature_iter)
        
        # Should not raise ValueError.
        self.feature_collection.remove(feature_to_remove2)
        self.assertTrue(len(self.feature_collection) == self.feature_count - 1)
        # Should not be able to find it now.
        missing_feature = None
        for feature in self.feature_collection:
            if feature.get_feature_id() == feature_to_remove2.get_feature_id():
                missing_feature = feature
                break
        self.assertFalse(missing_feature)
        # Should now raise ValueError.
        self.assertRaises(ValueError, self.feature_collection.remove, feature_to_remove2)
        
        # Add and remove again as a list.
        self.feature_collection.add(feature_to_remove2)
        self.assertTrue(len(self.feature_collection) == self.feature_count)
        # Duplicates list entries will be removed.
        self.feature_collection.remove([feature_to_remove2, feature_to_remove2])
        self.assertTrue(len(self.feature_collection) == self.feature_count - 1)
        self.feature_collection.add(feature_to_remove2)
        self.assertTrue(len(self.feature_collection) == self.feature_count)
        self.feature_collection.remove([feature_to_remove1, feature_to_remove2])
        self.assertTrue(len(self.feature_collection) == self.feature_count - 2)
    
    def test_remove_by_feature_type(self):
        # Get the first and second features.
        feature_iter = iter(self.feature_collection)
        feature_to_remove1 = next(feature_iter)
        feature_to_remove2 = next(feature_iter)
        
        self.assertTrue(len(self.feature_collection) > 0)
        self.feature_collection.remove(feature_to_remove2.get_feature_type())
        self.assertTrue(len(self.feature_collection) == 0)
        
        # Add and remove again as a list.
        self.feature_collection.add(feature_to_remove2)
        self.assertTrue(len(self.feature_collection) == 1)
        # Duplicates list entries will be removed.
        self.feature_collection.remove([feature_to_remove2.get_feature_type(), feature_to_remove2.get_feature_type()])
        self.assertTrue(len(self.feature_collection) == 0)
        self.feature_collection.add(feature_to_remove1)
        self.assertTrue(len(self.feature_collection) == 1)
        self.feature_collection.remove([feature_to_remove1.get_feature_type(), feature_to_remove2.get_feature_type()])
        self.assertTrue(len(self.feature_collection) == 0)
    
    def test_remove_by_feature_id(self):
        # Get the first and second features.
        feature_iter = iter(self.feature_collection)
        feature_to_remove1 = next(feature_iter)
        feature_to_remove2 = next(feature_iter)
        
        self.assertTrue(len(self.feature_collection) > 0)
        self.feature_collection.remove(feature_to_remove2.get_feature_id())
        self.assertTrue(len(self.feature_collection) == self.feature_count - 1)
        
        # Add and remove again as a list.
        self.feature_collection.add(feature_to_remove2)
        self.assertTrue(len(self.feature_collection) == self.feature_count)
        # Duplicates list entries will be removed.
        self.feature_collection.remove([feature_to_remove2.get_feature_id(), feature_to_remove2.get_feature_id()])
        self.assertTrue(len(self.feature_collection) == self.feature_count - 1)
        self.feature_collection.add(feature_to_remove2)
        self.assertTrue(len(self.feature_collection) == self.feature_count)
        self.feature_collection.remove([feature_to_remove1.get_feature_id(), feature_to_remove2.get_feature_id()])
        self.assertTrue(len(self.feature_collection) == self.feature_count - 2)
    
    def test_remove_instances(self):
        feature_iter = iter(self.feature_collection)
        feature1 = next(feature_iter)
        feature2 = next(feature_iter)
        feature3 = next(feature_iter)

        # The same instance more than once in the list (not adjacent).
        feature_collection = pygplates.FeatureCollection(list(self.feature_collection))
        feature_collection.remove([feature1, feature2, feature1])
        self.assertEqual(len(feature_collection), self.feature_count - 2)

        # A feature instance not found raises ValueError and removes nothing.
        feature_collection = pygplates.FeatureCollection([feature1, feature2, feature3])
        self.assertRaises(ValueError, feature_collection.remove, [feature1, pygplates.Feature()])
        self.assertRaises(ValueError, feature_collection.remove,
                          [feature1, feature2, pygplates.FeatureType.gpml_unclassified_feature, pygplates.Feature()])
        self.assertEqual(len(feature_collection), 3)
        self.assertRaises(ValueError, feature_collection.remove, pygplates.Feature())
        self.assertEqual(len(feature_collection), 3)

        # A feature added twice is in the collection twice, and removing it removes both copies.
        feature_collection = pygplates.FeatureCollection([feature1, feature2])
        feature_collection.add(feature1)
        self.assertEqual(len(feature_collection), 3)
        feature_collection.remove(feature1)
        self.assertEqual(list(feature_collection), [feature2])
        feature_collection.add([feature2, feature1, feature1])
        feature_collection.remove([feature1, feature2])
        self.assertEqual(len(feature_collection), 0)

    def test_remove_by_predicate(self):
        # Get the first and second features.
        feature_iter = iter(self.feature_collection)
        feature_to_remove1 = next(feature_iter)
        feature_to_remove2 = next(feature_iter)
        
        self.assertTrue(len(self.feature_collection) > 0)
        self.feature_collection.remove(
                lambda feature: feature.get_feature_id() == feature_to_remove2.get_feature_id())
        self.assertTrue(len(self.feature_collection) == self.feature_count - 1)
        
        # Add and remove again as a list.
        self.feature_collection.add(feature_to_remove2)
        self.assertTrue(len(self.feature_collection) == self.feature_count)
        self.feature_collection.remove([
                lambda feature: feature.get_feature_id() == feature_to_remove1.get_feature_id(),
                lambda feature: feature.get_feature_id() == feature_to_remove2.get_feature_id()])
        self.assertTrue(len(self.feature_collection) == self.feature_count - 2)
        
        # Remove using mixed feature queries.
        self.feature_collection.add([feature_to_remove1, feature_to_remove2])
        self.assertTrue(len(self.feature_collection) == self.feature_count)
        self.feature_collection.remove([
                lambda feature: feature.get_feature_id() == feature_to_remove1.get_feature_id(),
                feature_to_remove2.get_feature_id()])
        self.assertTrue(len(self.feature_collection) == self.feature_count - 2)
    
    def test_get_by_feature_type(self):
        features = self.feature_collection.get(
                pygplates.FeatureType.create_gpml('Volcano'),
                pygplates.FeatureReturn.all)
        self.assertTrue(len(features) == 4)
        # We won't get exactly one.
        self.assertFalse(self.feature_collection.get(pygplates.FeatureType.create_gpml('Volcano')))
        # There are no isochrons.
        self.assertFalse(self.feature_collection.get(
                pygplates.FeatureType.create_gpml('Isochron'),
                pygplates.FeatureReturn.all))
    
    def test_get_by_feature_id(self):
        # Get the first and second features.
        feature_iter = iter(self.feature_collection)
        feature1 = next(feature_iter)
        feature2 = next(feature_iter)
        
        feature = self.feature_collection.get(feature1.get_feature_id())
        self.assertTrue(feature.get_feature_id() == feature1.get_feature_id())
        self.assertTrue(len(self.feature_collection.get(feature1.get_feature_id(), pygplates.FeatureReturn.all)) == 1)
        feature = self.feature_collection.get(feature2.get_feature_id())
        self.assertTrue(feature.get_feature_id() == feature2.get_feature_id())
        self.assertFalse(self.feature_collection.get(pygplates.FeatureId.create_unique_id(), pygplates.FeatureReturn.all))
    
    def test_get_by_predicate(self):
        # Get the first and second features.
        feature_iter = iter(self.feature_collection)
        feature1 = next(feature_iter)
        feature2 = next(feature_iter)
        
        feature = self.feature_collection.get(
                lambda feature: feature.get_feature_id() == feature1.get_feature_id())
        self.assertTrue(feature.get_feature_id() == feature1.get_feature_id())
        feature = self.feature_collection.get(
                feature_query=lambda feature: feature.get_feature_id() == feature2.get_feature_id())
        self.assertTrue(feature.get_feature_id() == feature2.get_feature_id())
        self.assertFalse(self.feature_collection.get(
                lambda feature: feature.get_feature_id() == pygplates.FeatureId.create_unique_id(),
                feature_return=pygplates.FeatureReturn.all))
        # Of the four volcano features only two have reconstruction plate ids less than 800.
        features = self.feature_collection.get(
                feature_query=lambda feature: feature.get_feature_type() == pygplates.FeatureType.create_gpml('Volcano') and
                                feature.get_reconstruction_plate_id() < 800,
                feature_return=pygplates.FeatureReturn.all)
        self.assertTrue(len(features) == 2)
        # There are no isochrons.
        self.assertFalse(self.feature_collection.get(
                lambda feature: feature.get_feature_type() == pygplates.FeatureType.create_gpml('Isochron'),
                pygplates.FeatureReturn.all))
        # A predicate's result is tested for truth, so it need not be a 'bool'.
        num_features = len(self.feature_collection)
        self.assertEqual(len(self.feature_collection.get(lambda feature: 'yes', pygplates.FeatureReturn.all)), num_features)
        self.assertFalse(self.feature_collection.get(lambda feature: [], pygplates.FeatureReturn.all))
        self.assertEqual(len(self.feature_collection.get(lambda feature: numpy.bool_(True), pygplates.FeatureReturn.all)), num_features)
        # A query that isn't a FeatureType, FeatureId or callable raises TypeError
        # (rather than "'str' object is not callable", or no error at all on an empty collection).
        self.assertRaises(TypeError, self.feature_collection.get, 'gpml:Isochron')
        self.assertRaises(TypeError, pygplates.FeatureCollection().get, 'gpml:Isochron', pygplates.FeatureReturn.all)
        self.assertRaises(TypeError, self.feature_collection.remove, 'gpml:Isochron')
        # An exception raised by the truth test propagates.
        class NoTruth(object):
            def __bool__(self):
                raise ValueError('no truth value')
        self.assertRaises(ValueError, self.feature_collection.get, lambda feature: NoTruth())
        # The same for 'remove()'.
        feature_collection = self.feature_collection.clone()
        feature_collection.remove(lambda feature: [])
        self.assertEqual(len(feature_collection), num_features)
        feature_collection.remove(lambda feature: numpy.bool_(True))
        self.assertEqual(len(feature_collection), 0)
    
    def test_pickle(self):
        pickled_feature_collection = pickle.loads(pickle.dumps(self.feature_collection))
        self.assertTrue(len(pickled_feature_collection) == len(self.feature_collection))
        for feature_index, feature in enumerate(self.feature_collection):
            pickled_feature = pickled_feature_collection[feature_index]
            self.assertTrue(len(pickled_feature) == len(feature))
            for property_index, property in enumerate(feature):
                pickled_property = pickled_feature[property_index]
                self.assertTrue(pickled_property == property)


class FeatureCollectionFileFormatRegistryCase(unittest.TestCase):

    def setUp(self):
        self.volcanoes_filename = os.path.join(FIXTURES, 'volcanoes.gpml')
        self.rotations_filename = os.path.join(FIXTURES, 'rotations.rot')
        self.file_format_registry = pygplates.FeatureCollectionFileFormatRegistry()

    def test_read_feature_collection(self):
        volcanoes = self.file_format_registry.read(self.volcanoes_filename)
        self.assertTrue(len(volcanoes) == 4)
        volcanoes_and_rotations = self.file_format_registry.read([self.volcanoes_filename, self.rotations_filename])
        self.assertTrue(len(volcanoes_and_rotations) == 2)

    def test_write_feature_collection(self):
        volcanoes = self.file_format_registry.read(self.volcanoes_filename)
        self.assertTrue(len(volcanoes) == 4)
        tmp_filename = os.path.join(FIXTURES, 'tmp.gpml')
        volcanoes.write(tmp_filename)
        self.assertTrue(os.path.isfile(tmp_filename))
        volcanoes = pygplates.FeatureCollection.read(tmp_filename) 
        self.assertTrue(len(volcanoes) == 4)
        os.remove(tmp_filename)

    def test_read_rotation_model(self):
        rotations = self.file_format_registry.read(self.rotations_filename)
        self.assertTrue(rotations)

    def test_read_invalid_name(self):
        try:
            self.file_format_registry.read(None)
            self.assertTrue(False, "Loading invalid file name should fail")
        except Exception as e:
            self.assertEqual(e.__class__.__name__, 'TypeError')

    def test_unsupported_file_format(self):
        # Unsupported file format exception.
        self.assertRaises(
                pygplates.FileFormatNotSupportedError,
                self.file_format_registry.read,
                "this_file_format_is.unknown")

    def test_format_without_reader_or_writer(self):
        # A recognised format that can't be read, or can't be written, raises (rather than reading an
        # empty collection, or writing nothing).
        volcanoes = self.file_format_registry.read(self.volcanoes_filename)
        with tempfile.TemporaryDirectory() as tmp_dir:
            xy_filename = os.path.join(tmp_dir, 'volcanoes.xy')  # GMT xy is write only
            volcanoes.write(xy_filename)
            self.assertTrue(os.path.isfile(xy_filename))
            self.assertRaises(pygplates.FileFormatNotSupportedError, pygplates.FeatureCollection, xy_filename)
            self.assertRaises(pygplates.FileFormatNotSupportedError, self.file_format_registry.read, xy_filename)
            # reverse_reconstruct() writes its input files back: it once read this one as empty and
            # wrote it back empty.
            with open(xy_filename) as xy_file:
                xy_text = xy_file.read()
            self.assertRaises(
                    pygplates.FileFormatNotSupportedError,
                    pygplates.reverse_reconstruct, xy_filename, pygplates.RotationModel([]), 10)
            with open(xy_filename) as xy_file:
                self.assertEqual(xy_file.read(), xy_text)

            for basename in ('volcanoes.vgp', 'volcanoes.gsml'):  # read only
                filename = os.path.join(tmp_dir, basename)
                self.assertRaises(pygplates.FileFormatNotSupportedError, volcanoes.write, filename)
                self.assertRaises(pygplates.FileFormatNotSupportedError, self.file_format_registry.write, volcanoes, filename)
                self.assertFalse(os.path.exists(filename))

    def test_unable_to_open_for_read(self):
        # Unable to open file for reading exception (using a supported file format).
        self.assertRaises(
                pygplates.OpenFileForReadingError,
                self.file_format_registry.read,
                "this_file_does_not_exist.gpml")
        # Every format that can be read, including '.grot' and '.gsml' (which read a missing file as empty,
        # so a mistyped rotation filename gave the identity rotation everywhere).
        with tempfile.TemporaryDirectory() as tmp_dir:
            for extension in ('gpml', 'gpmlz', 'rot', 'grot', 'gsml', 'dat', 'pla', 'shp', 'gmt', 'geojson', 'json', 'gpkg', 'vgp'):
                filename = os.path.join(tmp_dir, 'this_file_does_not_exist.' + extension)
                self.assertRaises(pygplates.OpenFileForReadingError, self.file_format_registry.read, filename)
                self.assertRaises(pygplates.OpenFileForReadingError, pygplates.FeatureCollection, filename)
            self.assertRaises(
                    pygplates.OpenFileForReadingError,
                    pygplates.RotationModel,
                    os.path.join(tmp_dir, 'this_file_does_not_exist.grot'))


class GeoTimeInstantCase(unittest.TestCase):

    def test_nan(self):
        # A NaN time raises ValueError (previously AbortError, with a call stack), wherever a time is taken.
        nan = float('nan')
        rotation_model = pygplates.RotationModel(os.path.join(FIXTURES, 'rotations.rot'))
        feature = pygplates.Feature.create_reconstructable_feature(
                pygplates.FeatureType.gpml_coastline, pygplates.PointOnSphere(0, 0), reconstruction_plate_id=801)
        for function in (
                lambda: pygplates.GeoTimeInstant(nan),
                lambda: pygplates.GmlTimePeriod(nan, 0),
                lambda: pygplates.GpmlTimeSample(pygplates.XsDouble(1), nan),
                lambda: feature.set_valid_time(nan, 0),
                lambda: feature.set_geometry(pygplates.PointOnSphere(0, 0), reverse_reconstruct=(rotation_model, nan)),
                lambda: pygplates.Feature.create_reconstructable_feature(
                        pygplates.FeatureType.gpml_coastline, pygplates.PointOnSphere(0, 0),
                        reconstruction_plate_id=801, reverse_reconstruct=(rotation_model, nan)),
                lambda: pygplates.reconstruct([feature], rotation_model, [], nan),
                lambda: rotation_model.get_rotation(nan, 801),
                lambda: pygplates.ReconstructSnapshot([feature], rotation_model, nan),
                lambda: pygplates.TopologicalSnapshot(os.path.join(FIXTURES, 'topologies.gpml'), rotation_model, nan)):
            self.assertRaises(ValueError, function)
        # But infinities are distant past and future.
        self.assertTrue(pygplates.GeoTimeInstant(float('inf')).is_distant_past())
        self.assertTrue(pygplates.GeoTimeInstant(float('-inf')).is_distant_future())

    def test_compare_with_nan(self):
        # As between two floats, a comparison with NaN is False, except '!=' (previously raised).
        nan = float('nan')
        for time in (pygplates.GeoTimeInstant(10), pygplates.GeoTimeInstant.create_distant_past(),
                     pygplates.GeoTimeInstant.create_distant_future()):
            self.assertFalse(time == nan)
            self.assertTrue(time != nan)
            self.assertFalse(time < nan)
            self.assertFalse(time <= nan)
            self.assertFalse(time > nan)
            self.assertFalse(time >= nan)
            # Reflected (float's own comparisons give way to GeoTimeInstant's).
            self.assertFalse(nan == time)
            self.assertTrue(nan != time)
            self.assertFalse(nan < time)
            self.assertFalse(nan <= time)
            self.assertFalse(nan > time)
            self.assertFalse(nan >= time)
            self.assertFalse(nan in [time])
            self.assertFalse(time in [nan])
        # Other floats still compare as before.
        self.assertTrue(pygplates.GeoTimeInstant(10) == 10)
        self.assertTrue(pygplates.GeoTimeInstant(10) > 5)
        self.assertTrue(pygplates.GeoTimeInstant(10) >= 10)
        self.assertFalse(pygplates.GeoTimeInstant(10) > 10)

    def test_create(self):
        age = 10.0
        instant = pygplates.GeoTimeInstant(age)
        self.assertAlmostEqual(instant.get_value(), age)

    def test_is_distant_future(self):
        instant = pygplates.GeoTimeInstant.create_distant_future()
        self.assertTrue(instant.is_distant_future())

    def test_is_distant_past(self):
        instant = pygplates.GeoTimeInstant.create_distant_past()
        self.assertTrue(instant.is_distant_past())


class PropertyCase(unittest.TestCase):
    def setUp(self):
        self.property1 = pygplates.Property(
                pygplates.PropertyName.create_gpml('reconstructionPlateId'),
                pygplates.GpmlPlateId(1))
        self.property2 = pygplates.Property(
                pygplates.PropertyName.create_gpml('test_integer'),
                pygplates.XsInteger(300))
        self.property3 = pygplates.Property(
                pygplates.PropertyName.create_gpml('plateId'),
                pygplates.GpmlPiecewiseAggregation([pygplates.GpmlTimeWindow(pygplates.GpmlPlateId(100), 10, 0)]))
        self.property4 = pygplates.Property(
                pygplates.PropertyName.create_gpml('double'),
                pygplates.GpmlIrregularSampling([
                        pygplates.GpmlTimeSample(pygplates.XsDouble(100), 0),
                        pygplates.GpmlTimeSample(pygplates.XsDouble(200), 10)]))
        self.property5 = pygplates.Property(
                pygplates.PropertyName.create_gpml('plateId'),
                pygplates.GpmlConstantValue(pygplates.GpmlPlateId(300)))
    
    def test_clone(self):
        property1_clone = self.property1.clone()
        self.assertTrue(property1_clone == self.property1)
        # Modify original and make sure clone is not affected.
        self.property1.get_value().set_plate_id(2)
        self.assertTrue(property1_clone != self.property1)

    def test_get_time_dependent_container(self):
        self.assertFalse(self.property1.get_time_dependent_container())
        self.assertFalse(self.property2.get_time_dependent_container())
        self.assertTrue(isinstance(self.property3.get_time_dependent_container(), pygplates.GpmlPiecewiseAggregation))
        self.assertTrue(isinstance(self.property4.get_time_dependent_container(), pygplates.GpmlIrregularSampling))
        self.assertTrue(isinstance(self.property5.get_time_dependent_container(), pygplates.GpmlConstantValue))
    
    def test_pickle(self):
        self.assertTrue(self.property1 == pickle.loads(pickle.dumps(self.property1)))
        self.assertTrue(self.property2 == pickle.loads(pickle.dumps(self.property2)))
        self.assertTrue(self.property3 == pickle.loads(pickle.dumps(self.property3)))
        self.assertTrue(self.property4 == pickle.loads(pickle.dumps(self.property4)))
        self.assertTrue(self.property5 == pickle.loads(pickle.dumps(self.property5)))


class PropertyNameCase(unittest.TestCase):

    def test_rift_edge_length_threshold_degrees_old_name(self):
        # The old name, which breaks the naming rule, still works (deprecated).
        self.assertEqual(pygplates.PropertyName.gpml_rift_edge_length_threshold_degrees,
                         pygplates.PropertyName.create_gpml('riftEdgeLengthThresholdDegrees'))
        self.assertEqual(pygplates.PropertyName.gpml_rift_edgeLength_threshold_degrees,
                         pygplates.PropertyName.gpml_rift_edge_length_threshold_degrees)

    def test_hash_with_another_prefix(self):
        # A GPML file can bind the GPML namespace to another prefix, which feature types keep when read.
        # Such a name equals the canonical one, so it also hashes equal (eg, for 'set' and 'dict' lookups).
        feature = pygplates.Feature.create_reconstructable_feature(
                pygplates.FeatureType.gpml_coastline, pygplates.PointOnSphere(0, 0), reconstruction_plate_id=801)
        with tempfile.TemporaryDirectory() as tmp_dir:
            filename = os.path.join(tmp_dir, 'prefix.gpml')
            pygplates.FeatureCollection([feature]).write(filename)
            with open(filename, encoding='utf-8') as gpml_file:
                gpml_text = gpml_file.read()
            with open(filename, 'w', encoding='utf-8') as gpml_file:
                gpml_file.write(gpml_text.replace('xmlns:gpml=', 'xmlns:gx=').replace('gpml:', 'gx:'))
            feature_type = next(iter(pygplates.FeatureCollection(filename))).get_feature_type()
        self.assertEqual(feature_type.to_qualified_string(), 'gx:Coastline')
        self.assertEqual(feature_type, pygplates.FeatureType.gpml_coastline)
        self.assertEqual(hash(feature_type), hash(pygplates.FeatureType.gpml_coastline))
        self.assertTrue(feature_type in {pygplates.FeatureType.gpml_coastline})

    def test_empty_name(self):
        # An empty name is rejected (creating), or gives None (parsing).
        self.assertRaises(ValueError, pygplates.PropertyName.create_gpml, '')
        self.assertRaises(ValueError, pygplates.PropertyName.create_gml, '')
        self.assertRaises(ValueError, pygplates.FeatureType.create_gpml, '')
        self.assertRaises(ValueError, pygplates.ScalarType.create_xsi, '')
        self.assertTrue(pygplates.PropertyName.create_from_qualified_string('') is None)
        self.assertTrue(pygplates.PropertyName.create_from_qualified_string('gpml:') is None)
        self.assertTrue(pygplates.FeatureType.create_from_qualified_string('gpml:') is None)
        self.assertEqual(pygplates.PropertyName.create_from_qualified_string('gpml:name'), pygplates.PropertyName.create_gpml('name'))

    def setUp(self):
        feature = next(iter(pygplates.FeatureCollectionFileFormatRegistry().read(
            os.path.join(FIXTURES, 'volcanoes.gpml'))))
        i = iter(feature)
        # From the first volcano: its name and valid time (name is blank)
        self.feature_name = next(i)
        self.feature_valid_time = next(i)

    def test_get_name(self):
        # Feature property: gml:name
        self.assertTrue(isinstance(self.feature_name.get_name(), 
            pygplates.PropertyName))
        self.assertEqual(self.feature_name.get_name().to_qualified_string(),
                'gml:name')
        # Feature property: gml:validTime
        self.assertTrue(isinstance(self.feature_valid_time.get_name(), 
            pygplates.PropertyName))
        self.assertEqual(self.feature_valid_time.get_name().to_qualified_string(),
                'gml:validTime')
    
    def test_pickle(self):
        self.assertTrue(self.feature_name.get_name() == pickle.loads(pickle.dumps(self.feature_name.get_name())))


class PropertyValueCase(unittest.TestCase):

    def setUp(self):
        feature = next(iter(pygplates.FeatureCollectionFileFormatRegistry().read(
            os.path.join(FIXTURES, 'volcanoes.gpml'))))
        i = iter(feature)
        # From the first volcano: its name and valid time (name is blank)
        self.feature_name = next(i)
        self.feature_valid_time = next(i)

    def test_get_value(self):
        # The volcano's name is blank so we expect an empty string
        self.assertTrue(isinstance(self.feature_name.get_value(), 
            pygplates.XsString))
        # The volcano has a valid time, so we expect a value for this
        valid_time = self.feature_valid_time.get_value()
        self.assertTrue(isinstance(valid_time, pygplates.PropertyValue))
        # Specifically, this should be a GmlTimePeriod value
        self.assertTrue(isinstance(valid_time, pygplates.GmlTimePeriod))
        begin_time = valid_time.get_begin_time()
        self.assertTrue(isinstance(begin_time, float))
        end_time = valid_time.get_end_time()
        self.assertTrue(isinstance(end_time, float))
        # Test the actual values of the time period
        self.assertAlmostEqual(begin_time, 40.0)
        self.assertAlmostEqual(end_time, 0.0)


class TopologyFeatureCase(unittest.TestCase):

    def setUp(self):
        self.topology_features = pygplates.FeatureCollection(
            os.path.join(FIXTURES, 'topologies.gpml'))

    def test_property_delegates(self):
        topologies_tested = 0
        for feature in self.topology_features:
            if feature.get_feature_id().get_string() == 'GPlates-93c09f1d-80b3-44e8-9c52-f50b4deffdaa':
                topologies_tested += 1
                topological_line = feature.get_value(pygplates.PropertyName.gpml_unclassified_geometry)
                sections = topological_line.get_sections()
                property_delegate0 = sections[0].get_property_delegate()
                self.assertTrue(property_delegate0.get_feature_id().get_string() == 'GPlates-84be6d41-6c32-4184-9c44-c38e399090a0')
                self.assertTrue(property_delegate0.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate0.get_property_type() == pygplates.GmlPoint)
                property_delegate1 = sections[1].get_property_delegate()
                self.assertTrue(property_delegate1.get_feature_id().get_string() == 'GPlates-3df7a9df-aefc-403e-a16c-faf203776fd1')
                self.assertTrue(property_delegate1.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate1.get_property_type() == pygplates.GmlPoint)
                property_delegate2 = sections[2].get_property_delegate()
                self.assertTrue(property_delegate2.get_feature_id().get_string() == 'GPlates-56f22e61-ddd5-4c2f-ae41-54e5f66f47ec')
                self.assertTrue(property_delegate2.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate2.get_property_type() == pygplates.GmlPoint)
            elif feature.get_feature_id().get_string() == 'GPlates-a6054d82-6e6d-4f59-9d24-4ab255ece477':
                topologies_tested += 1
                topological_polygon = feature.get_value(pygplates.PropertyName.gpml_boundary)
                exterior_sections = topological_polygon.get_exterior_sections()
                property_delegate0 = exterior_sections[0].get_property_delegate()
                self.assertTrue(property_delegate0.get_feature_id().get_string() == 'GPlates-aa1d0d5a-0445-4380-a516-d2bc66e477a7')
                self.assertTrue(property_delegate0.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate0.get_property_type() == pygplates.GmlLineString)
                self.assertTrue(exterior_sections[0].get_reverse_orientation() == False)
                property_delegate1 = exterior_sections[1].get_property_delegate()
                self.assertTrue(property_delegate1.get_feature_id().get_string() == 'GPlates-0bfc4f2b-c672-47e1-a29e-7214bea0521e')
                self.assertTrue(property_delegate1.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate1.get_property_type() == pygplates.GmlLineString)
                self.assertTrue(exterior_sections[1].get_reverse_orientation() == False)
                property_delegate2 = exterior_sections[2].get_property_delegate()
                self.assertTrue(property_delegate2.get_feature_id().get_string() == 'GPlates-48bd0e0f-e7c8-4dea-9e0a-4bc0e1403db6')
                self.assertTrue(property_delegate2.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate2.get_property_type() == pygplates.GmlLineString)
                self.assertTrue(exterior_sections[2].get_reverse_orientation() == False)
                property_delegate3 = exterior_sections[3].get_property_delegate()
                self.assertTrue(property_delegate3.get_feature_id().get_string() == 'GPlates-5369725b-5ca6-49b2-83c6-0417dbb5fca2')
                self.assertTrue(property_delegate3.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate3.get_property_type() == pygplates.GmlLineString)
                self.assertTrue(exterior_sections[3].get_reverse_orientation() == False)
                property_delegate4 = exterior_sections[4].get_property_delegate()
                self.assertTrue(property_delegate4.get_feature_id().get_string() == 'GPlates-e184b54d-abb0-465b-8820-c73c543d2562')
                self.assertTrue(property_delegate4.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate4.get_property_type() == pygplates.GmlLineString)
                self.assertTrue(exterior_sections[4].get_reverse_orientation() == True)
            elif feature.get_feature_id().get_string() == 'GPlates-4fe56a89-d041-4494-ab07-3abead642b8e':
                topologies_tested += 1
                topological_network = feature.get_value(pygplates.PropertyName.gpml_network)
                boundary_sections = topological_network.get_boundary_sections()
                property_delegate0 = boundary_sections[0].get_property_delegate()
                self.assertTrue(property_delegate0.get_feature_id().get_string() == 'GPlates-aa1d0d5a-0445-4380-a516-d2bc66e477a7')
                self.assertTrue(property_delegate0.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate0.get_property_type() == pygplates.GmlLineString)
                self.assertTrue(boundary_sections[0].get_reverse_orientation() == False)
                property_delegate1 = boundary_sections[1].get_property_delegate()
                self.assertTrue(property_delegate1.get_feature_id().get_string() == 'GPlates-e184b54d-abb0-465b-8820-c73c543d2562')
                self.assertTrue(property_delegate1.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate1.get_property_type() == pygplates.GmlLineString)
                self.assertTrue(boundary_sections[1].get_reverse_orientation() == False)
                property_delegate2 = boundary_sections[2].get_property_delegate()
                self.assertTrue(property_delegate2.get_feature_id().get_string() == 'GPlates-5369725b-5ca6-49b2-83c6-0417dbb5fca2')
                self.assertTrue(property_delegate2.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate2.get_property_type() == pygplates.GmlLineString)
                self.assertTrue(boundary_sections[2].get_reverse_orientation() == False)
                property_delegate3 = boundary_sections[3].get_property_delegate()
                self.assertTrue(property_delegate3.get_feature_id().get_string() == 'GPlates-56f3c23d-1ee5-47a9-a46e-006d2aa463c3')
                self.assertTrue(property_delegate3.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate3.get_property_type() == pygplates.GmlPoint)
                self.assertTrue(boundary_sections[3].get_reverse_orientation() == False)
                property_delegate4 = boundary_sections[4].get_property_delegate()
                self.assertTrue(property_delegate4.get_feature_id().get_string() == 'GPlates-0ba4c93d-474e-4d9b-8f1b-618cb21024de')
                self.assertTrue(property_delegate4.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate4.get_property_type() == pygplates.GmlPoint)
                self.assertTrue(boundary_sections[4].get_reverse_orientation() == False)
                property_delegate5 = boundary_sections[5].get_property_delegate()
                self.assertTrue(property_delegate5.get_feature_id().get_string() == 'GPlates-93c09f1d-80b3-44e8-9c52-f50b4deffdaa')
                self.assertTrue(property_delegate5.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate5.get_property_type() == pygplates.GpmlTopologicalLine)
                self.assertTrue(boundary_sections[5].get_reverse_orientation() == False)
                property_delegate6 = boundary_sections[6].get_property_delegate()
                self.assertTrue(property_delegate6.get_feature_id().get_string() == 'GPlates-cc5b9027-d227-4e97-bb06-df26786fd1ec')
                self.assertTrue(property_delegate6.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate6.get_property_type() == pygplates.GmlLineString)
                self.assertTrue(boundary_sections[6].get_reverse_orientation() == True)
                property_delegate7 = boundary_sections[7].get_property_delegate()
                self.assertTrue(property_delegate7.get_feature_id().get_string() == 'GPlates-63b81b91-b7a0-4ad7-908d-16db3c70e6ed')
                self.assertTrue(property_delegate7.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
                self.assertTrue(property_delegate7.get_property_type() == pygplates.GmlLineString)
                self.assertTrue(boundary_sections[7].get_reverse_orientation() == True)
        self.assertTrue(topologies_tested == 3)


def suite():
    suite = unittest.TestSuite()
    
    # Add test cases from this module.
    test_cases = [
            CreateFeatureCase,
            FeatureCase,
            FeatureCollectionCase,
            FeatureCollectionFileFormatRegistryCase,
            GeoTimeInstantCase,
            PropertyCase,
            PropertyNameCase,
            PropertyValueCase,
            TopologyFeatureCase
        ]

    for test_case in test_cases:
        suite.addTest(unittest.defaultTestLoader.loadTestsFromTestCase(test_case))
    
    # Add test suites from sibling modules.
    test_modules = [
            test_model.test_get_property_value,
            test_model.test_ids,
            test_model.test_property_values,
            test_model.test_revisioned_vector
            ]

    for test_module in test_modules:
        suite.addTest(test_module.suite())
    
    return suite
