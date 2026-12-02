"""
Unit tests for the pygplates property values.
"""

import os
import pickle
import tempfile
import unittest
import pygplates

# Fixture path
FIXTURES = os.path.join(os.path.dirname(__file__), '..', 'fixtures')


class PropertyValueCase(unittest.TestCase):
    def test_clone(self):
        plate_id = 701
        gpml_plate_id = pygplates.GpmlPlateId(plate_id)
        self.assertTrue(gpml_plate_id.clone().get_plate_id() == plate_id)
        
        gpml_array = pygplates.GpmlArray([pygplates.XsInteger(1), pygplates.XsInteger(2)])
        gpml_array_clone = gpml_array.clone()
        self.assertTrue(gpml_array_clone == pygplates.GpmlArray([pygplates.XsInteger(1), pygplates.XsInteger(2)]))
        # Modify original and make sure clone is not affected.
        gpml_array[0] = pygplates.XsInteger(100)
        self.assertTrue(gpml_array == pygplates.GpmlArray([pygplates.XsInteger(100), pygplates.XsInteger(2)]))
        self.assertTrue(gpml_array_clone == pygplates.GpmlArray([pygplates.XsInteger(1), pygplates.XsInteger(2)]))
        del gpml_array[0]
        self.assertTrue(gpml_array == pygplates.GpmlArray([pygplates.XsInteger(2)]))
        self.assertTrue(gpml_array_clone == pygplates.GpmlArray([pygplates.XsInteger(1), pygplates.XsInteger(2)]))

    def test_get_geometry(self):
        polyline = pygplates.PolylineOnSphere([(0,0), (10,0), (10,10)])
        gml_line_string = pygplates.GpmlConstantValue(pygplates.GmlLineString(polyline))
        # Using 'clone()' ensures C++ code returns a base PropertyValue
        # (which boost-python converts to derived).
        self.assertTrue(gml_line_string.clone().get_geometry() == polyline)


class EnumerationCase(unittest.TestCase):
    def setUp(self):
        self.enum_type = pygplates.EnumerationType.create_gpml('DipSlipEnumeration')
        self.enum_content = 'Extension'
        self.enumeration = pygplates.Enumeration(self.enum_type, self.enum_content)

    def test_get_type(self):
        self.assertTrue(self.enumeration.get_type() == self.enum_type)

    def test_get_content(self):
        self.assertTrue(self.enumeration.get_content() == self.enum_content)

    def test_set_content(self):
        new_content = 'Compression'
        self.enumeration.set_content(new_content)
        self.assertTrue(self.enumeration.get_content() == new_content)

    def test_information_model(self):
        unknown_enum_type = pygplates.EnumerationType.create_gpml('UnknownEnumType')
        unknown_enum_content = 'UnknownContent'
        self.assertRaises(pygplates.InformationModelError, pygplates.Enumeration, unknown_enum_type, 'Extension')
        new_enumeration = pygplates.Enumeration(unknown_enum_type, unknown_enum_content, pygplates.VerifyInformationModel.no)
        self.assertTrue(new_enumeration.get_type() == unknown_enum_type)
        self.assertTrue(new_enumeration.get_content() == unknown_enum_content)
        self.assertRaises(pygplates.InformationModelError,
                pygplates.Enumeration.set_content, self.enumeration, unknown_enum_content)
        self.enumeration.set_content(unknown_enum_content, pygplates.VerifyInformationModel.no)
        self.assertTrue(self.enumeration.get_content() == unknown_enum_content)
    
    def test_pickle(self):
        self.assertTrue(self.enum_type == pickle.loads(pickle.dumps(self.enum_type)))
        self.assertTrue(self.enum_content == pickle.loads(pickle.dumps(self.enum_content)))
        self.assertTrue(self.enumeration == pickle.loads(pickle.dumps(self.enumeration)))


class GeoTimeInstantCase(unittest.TestCase):
    def setUp(self):
        self.distant_past = pygplates.GeoTimeInstant.create_distant_past()
        self.distant_future = pygplates.GeoTimeInstant.create_distant_future()
        self.real_time1 = pygplates.GeoTimeInstant(10.5)
        self.real_time2 = pygplates.GeoTimeInstant(5.5)

    def test_distant_past(self):
        self.assertTrue(self.distant_past.is_distant_past())
        self.assertFalse(self.distant_past.is_distant_future())
        self.assertFalse(self.distant_past.is_real())
        self.assertTrue(pygplates.GeoTimeInstant(float('inf')).is_distant_past())

    def test_distant_future(self):
        self.assertTrue(self.distant_future.is_distant_future())
        self.assertFalse(self.distant_future.is_distant_past())
        self.assertFalse(self.distant_past.is_real())
        self.assertTrue(pygplates.GeoTimeInstant(float('-inf')).is_distant_future())

    def test_real_time(self):
        self.assertFalse(self.real_time1.is_distant_past())
        self.assertFalse(self.real_time1.is_distant_future())
        self.assertTrue(self.real_time1.is_real())

    def test_comparisons(self):
        self.assertTrue(self.distant_past > self.distant_future)
        self.assertTrue(self.distant_past.get_value() > self.distant_future)
        self.assertTrue(self.distant_past > self.distant_future.get_value())
        self.assertTrue(self.distant_past.get_value() > self.distant_future.get_value())
        
        self.assertTrue(self.distant_past >= self.distant_future)
        self.assertTrue(self.distant_past.get_value() >= self.distant_future)
        self.assertTrue(self.distant_past >= self.distant_future.get_value())
        self.assertTrue(self.distant_past.get_value() >= self.distant_future.get_value())
        
        self.assertTrue(self.distant_past != self.distant_future)
        self.assertTrue(self.distant_past.get_value() != self.distant_future)
        self.assertTrue(self.distant_past != self.distant_future.get_value())
        self.assertTrue(self.distant_past.get_value() != self.distant_future.get_value())
        
        self.assertTrue(self.distant_future < self.distant_past)
        self.assertTrue(self.distant_future.get_value() < self.distant_past)
        self.assertTrue(self.distant_future < self.distant_past.get_value())
        self.assertTrue(self.distant_future.get_value() < self.distant_past.get_value())
        
        self.assertTrue(self.distant_future <= self.distant_past)
        self.assertTrue(self.distant_future.get_value() <= self.distant_past)
        self.assertTrue(self.distant_future <= self.distant_past.get_value())
        self.assertTrue(self.distant_future.get_value() <= self.distant_past.get_value())
        
        self.assertTrue(self.distant_future != self.distant_past)
        self.assertTrue(self.distant_future.get_value() != self.distant_past)
        self.assertTrue(self.distant_future != self.distant_past.get_value())
        self.assertTrue(self.distant_future.get_value() != self.distant_past.get_value())
        
        self.assertTrue(self.real_time1 > self.distant_future)
        self.assertTrue(self.real_time1.get_value() > self.distant_future)
        self.assertTrue(self.real_time1 > self.distant_future.get_value())
        self.assertTrue(self.real_time1.get_value() > self.distant_future.get_value())
        
        self.assertTrue(self.real_time1 >= self.distant_future)
        self.assertTrue(self.real_time1.get_value() >= self.distant_future)
        self.assertTrue(self.real_time1 >= self.distant_future.get_value())
        self.assertTrue(self.real_time1.get_value() >= self.distant_future.get_value())

        self.assertTrue(self.real_time1 != self.distant_future)
        self.assertTrue(self.real_time1.get_value() != self.distant_future)
        self.assertTrue(self.real_time1 != self.distant_future.get_value())
        self.assertTrue(self.real_time1.get_value() != self.distant_future.get_value())
        
        self.assertTrue(self.real_time1 < self.distant_past)
        self.assertTrue(self.real_time1.get_value() < self.distant_past)
        self.assertTrue(self.real_time1 < self.distant_past.get_value())
        self.assertTrue(self.real_time1.get_value() < self.distant_past.get_value())
        
        self.assertTrue(self.real_time1 <= self.distant_past)
        self.assertTrue(self.real_time1.get_value() <= self.distant_past)
        self.assertTrue(self.real_time1 <= self.distant_past.get_value())
        self.assertTrue(self.real_time1.get_value() <= self.distant_past.get_value())
        
        self.assertTrue(self.real_time1 != self.distant_past)
        self.assertTrue(self.real_time1.get_value() != self.distant_past)
        self.assertTrue(self.real_time1 != self.distant_past.get_value())
        self.assertTrue(self.real_time1.get_value() != self.distant_past.get_value())
        
        self.assertTrue(self.real_time1 > self.real_time2)
        self.assertTrue(self.real_time1.get_value() > self.real_time2)
        self.assertTrue(self.real_time1 > self.real_time2.get_value())
        self.assertTrue(self.real_time1.get_value() > self.real_time2.get_value())
        
        self.assertTrue(self.real_time1 >= self.real_time2)
        self.assertTrue(self.real_time1.get_value() >= self.real_time2)
        self.assertTrue(self.real_time1 >= self.real_time2.get_value())
        self.assertTrue(self.real_time1.get_value() >= self.real_time2.get_value())
        
        self.assertTrue(self.real_time1 != self.real_time2)
        self.assertTrue(self.real_time1.get_value() != self.real_time2)
        self.assertTrue(self.real_time1 != self.real_time2.get_value())
        self.assertTrue(self.real_time1.get_value() != self.real_time2.get_value())
        
        self.assertTrue(self.real_time1 == self.real_time1)
        self.assertTrue(self.real_time1.get_value() == self.real_time1)
        self.assertTrue(self.real_time1 == self.real_time1.get_value())
        self.assertTrue(self.real_time1.get_value() == self.real_time1.get_value())
        
        self.assertTrue(self.real_time1 <= self.real_time1)
        self.assertTrue(self.real_time1.get_value() <= self.real_time1)
        self.assertTrue(self.real_time1 <= self.real_time1.get_value())
        self.assertTrue(self.real_time1.get_value() <= self.real_time1.get_value())
        
        self.assertTrue(self.real_time1 >= self.real_time1)
        self.assertTrue(self.real_time1.get_value() >= self.real_time1)
        self.assertTrue(self.real_time1 >= self.real_time1.get_value())
        self.assertTrue(self.real_time1.get_value() >= self.real_time1.get_value())
    
    def test_pickle(self):
        self.assertTrue(self.real_time1 == pickle.loads(pickle.dumps(self.real_time1)))
        self.assertTrue(self.distant_past == pickle.loads(pickle.dumps(self.distant_past)))
        self.assertTrue(self.distant_future == pickle.loads(pickle.dumps(self.distant_future)))


class GmlDataBlockCase(unittest.TestCase):
    def setUp(self):
        self.velocity_colat_type = pygplates.ScalarType.create_gpml('VelocityColat')
        self.velocity_lon_type = pygplates.ScalarType.create_gpml('VelocityLon')
        self.velocity_colat_values = [1,2,3,4]
        self.velocity_lon_values = [10,20,30,40]
        self.gml_data_block = pygplates.GmlDataBlock([
                (self.velocity_colat_type, self.velocity_colat_values),
                (self.velocity_lon_type, self.velocity_lon_values)])

    def test_construct_from_dict(self):
        self.assertRaises(ValueError, pygplates.GmlDataBlock, [])
        self.assertRaises(ValueError, pygplates.GmlDataBlock, {})
        self.assertRaises(ValueError, pygplates.GmlDataBlock,
                {self.velocity_colat_type : [1,2,3], self.velocity_lon_type : [1,2,3,4]})
        gml_data_block = pygplates.GmlDataBlock(
                {self.velocity_colat_type : self.velocity_colat_values, self.velocity_colat_type : self.velocity_colat_values})
        self.assertTrue(len(gml_data_block) == 1)
        gml_data_block = pygplates.GmlDataBlock(dict([
                (self.velocity_colat_type, self.velocity_colat_values),
                (self.velocity_lon_type, self.velocity_lon_values)]))
        self.assertTrue(len(gml_data_block) == 2)
        self.assertTrue(gml_data_block.get_scalar_values(self.velocity_colat_type) == self.velocity_colat_values)
        self.assertTrue(gml_data_block.get_scalar_values(self.velocity_lon_type) == self.velocity_lon_values)

    def test_len(self):
        self.assertTrue(len(self.gml_data_block) == 2)

    def test_contains(self):
        self.assertTrue(self.velocity_colat_type in self.gml_data_block)
        self.assertTrue(self.velocity_lon_type in self.gml_data_block)
        self.assertTrue(pygplates.ScalarType.create_gpml('UnknownType') not in self.gml_data_block)

    def test_iter(self):
        self.assertTrue(len(self.gml_data_block) == 2)
        count = 0
        for scalar_type in self.gml_data_block:
            count += 1
            self.assertTrue(scalar_type in self.gml_data_block)
            self.assertTrue(scalar_type in [self.velocity_colat_type, self.velocity_lon_type])
        self.assertTrue(count == 2)

    def test_get(self):
        self.assertTrue(self.gml_data_block.get_scalar_values(self.velocity_colat_type) == self.velocity_colat_values)
        self.assertTrue(self.gml_data_block.get_scalar_values(self.velocity_lon_type) == self.velocity_lon_values)

    def test_set(self):
        # Override existing value.
        self.assertTrue(len(self.gml_data_block) == 2)
        self.gml_data_block.set(self.velocity_colat_type, [-1,-2,-3,-4])
        self.assertTrue(len(self.gml_data_block) == 2)
        self.assertTrue(self.gml_data_block.get_scalar_values(self.velocity_colat_type) == [-1,-2,-3,-4])
        self.assertTrue(len(self.gml_data_block) == 2)
        self.assertRaises(ValueError, self.gml_data_block.set, self.velocity_colat_type, [-1,-2,-3])
        self.assertTrue(len(self.gml_data_block) == 2)
        self.gml_data_block.set(pygplates.ScalarType.create_gpml('TestType'), [100,200,300,400])
        self.assertTrue(len(self.gml_data_block) == 3)
        self.assertTrue(self.gml_data_block.get_scalar_values(pygplates.ScalarType.create_gpml('TestType')) == [100,200,300,400])
        # Replacing a scalar type keeps its place in the order of scalar types.
        scalar_types = list(self.gml_data_block)
        self.gml_data_block.set(self.velocity_colat_type, [1,2,3,4])
        self.assertTrue(list(self.gml_data_block) == scalar_types)
        # The only scalar type can change its number of scalar values (there's nothing else to match).
        gml_data_block = pygplates.GmlDataBlock([(self.velocity_colat_type, [1,2])])
        gml_data_block.set(self.velocity_colat_type, [1,2,3])
        self.assertTrue(gml_data_block.get_scalar_values(self.velocity_colat_type) == [1,2,3])

    def test_remove(self):
        self.assertTrue(len(self.gml_data_block) == 2)
        self.assertTrue(self.velocity_colat_type in self.gml_data_block)
        self.gml_data_block.remove(self.velocity_colat_type)
        self.assertTrue(len(self.gml_data_block) == 1)
        self.assertTrue(self.velocity_colat_type not in self.gml_data_block)
        self.assertTrue(self.gml_data_block.get_scalar_values(self.velocity_colat_type) is None)
        # Removing same attribute twice should be fine.
        self.gml_data_block.remove(self.velocity_colat_type)
        self.assertTrue(len(self.gml_data_block) == 1)
        self.assertTrue(self.velocity_colat_type not in self.gml_data_block)
        self.assertTrue(self.gml_data_block.get_scalar_values(self.velocity_colat_type) is None)
        self.assertTrue(self.gml_data_block.get_scalar_values(self.velocity_lon_type) == self.velocity_lon_values)

    def test_pickle(self):
        self.assertTrue(self.gml_data_block == pickle.loads(pickle.dumps(self.gml_data_block)))


class IteratorCase(unittest.TestCase):
    def test_iterate_temporary(self):
        # Iterating over a temporary keeps it alive (previously its iterator could read freed memory).
        scalar_type = pygplates.ScalarType.create_gpml('VelocityColat')
        for _ in range(20):
            self.assertEqual(sorted(key for key in pygplates.GpmlKeyValueDictionary({'a': 1, 'b': 2})), ['a', 'b'])
            self.assertEqual([st for st in pygplates.GmlDataBlock([(scalar_type, [1, 2])])], [scalar_type])

    def test_iter_returns_self(self):
        gpml_irregular_sampling = pygplates.GpmlIrregularSampling(
                [pygplates.GpmlTimeSample(pygplates.XsDouble(n), n) for n in range(4)])
        gpml_key_value_dictionary = pygplates.GpmlKeyValueDictionary({'a': 1, 'b': 2, 'c': 3, 'd': 4})
        gml_data_block = pygplates.GmlDataBlock([
                (pygplates.ScalarType.create_gpml('VelocityColat'), [1, 2]),
                (pygplates.ScalarType.create_gpml('VelocityLon'), [1, 2])])
        for iterable in (gpml_irregular_sampling, gpml_irregular_sampling.get_time_samples(),
                         gpml_key_value_dictionary, gml_data_block):
            iterator = iter(iterable)
            self.assertIs(iter(iterator), iterator)
            # So 'zip' over the same iterator groups consecutive items (rather than pairing each item with itself).
            pairs = list(zip(*[iter(iterable)] * 2))
            self.assertEqual(len(pairs), len(iterable) // 2)
            for item1, item2 in pairs:
                self.assertFalse(item1 is item2 or item1 == item2)


class GmlLineStringCase(unittest.TestCase):
    def setUp(self):
        self.polyline = pygplates.PolylineOnSphere(
                [pygplates.PointOnSphere(1, 0, 0),
                pygplates.PointOnSphere(0, 1, 0),
                pygplates.PointOnSphere(0, 0, 1)])
        self.gml_line_string = pygplates.GmlLineString(self.polyline)

    def test_get(self):
        self.assertTrue(self.gml_line_string.get_polyline() == self.polyline)

    def test_set(self):
        new_polyline = pygplates.PolylineOnSphere(
                [pygplates.PointOnSphere(-1, 0, 0),
                pygplates.PointOnSphere(0, -1, 0),
                pygplates.PointOnSphere(0, 0, 1)])
        self.gml_line_string.set_polyline(new_polyline)
        self.assertTrue(self.gml_line_string.get_polyline() == new_polyline)
    
    def test_pickle(self):
        self.assertTrue(self.gml_line_string == pickle.loads(pickle.dumps(self.gml_line_string)))


class GmlMultiPointCase(unittest.TestCase):
    def setUp(self):
        self.multi_point = pygplates.MultiPointOnSphere(
                [pygplates.PointOnSphere(1, 0, 0),
                pygplates.PointOnSphere(0, 1, 0),
                pygplates.PointOnSphere(0, 0, 1)])
        self.gml_multi_point = pygplates.GmlMultiPoint(self.multi_point)

    def test_get(self):
        self.assertTrue(self.gml_multi_point.get_multi_point() == self.multi_point)

    def test_set(self):
        new_multi_point = pygplates.MultiPointOnSphere(
                [pygplates.PointOnSphere(-1, 0, 0), pygplates.PointOnSphere(0, -1, 0)])
        self.gml_multi_point.set_multi_point(new_multi_point)
        self.assertTrue(self.gml_multi_point.get_multi_point() == new_multi_point)
    
    def test_pickle(self):
        self.assertTrue(self.gml_multi_point == pickle.loads(pickle.dumps(self.gml_multi_point)))


class GmlOrientableCurveCase(unittest.TestCase):
    def setUp(self):
        self.polyline = pygplates.PolylineOnSphere(
                [pygplates.PointOnSphere(1, 0, 0),
                pygplates.PointOnSphere(0, 1, 0),
                pygplates.PointOnSphere(0, 0, 1)])
        self.gml_line_string = pygplates.GmlLineString(self.polyline)
        self.gml_orientable_curve = pygplates.GmlOrientableCurve(self.gml_line_string)

    def test_get(self):
        self.assertTrue(self.gml_orientable_curve.get_base_curve() == self.gml_line_string)

    def test_set(self):
        new_polyline = pygplates.PolylineOnSphere(
                [pygplates.PointOnSphere(-1, 0, 0),
                pygplates.PointOnSphere(0, -1, 0),
                pygplates.PointOnSphere(0, 0, 1)])
        new_gml_line_string = pygplates.GmlLineString(new_polyline)
        self.gml_orientable_curve.set_base_curve(new_gml_line_string)
        self.assertTrue(self.gml_orientable_curve.get_base_curve() == new_gml_line_string)
    
    def test_pickle(self):
        self.assertTrue(self.gml_orientable_curve == pickle.loads(pickle.dumps(self.gml_orientable_curve)))


class GmlPointCase(unittest.TestCase):
    def setUp(self):
        self.point = pygplates.PointOnSphere(1,0,0)
        self.gml_point = pygplates.GmlPoint(self.point)

    def test_convert(self):
        self.assertTrue(pygplates.GmlPoint([0, 0]) == self.gml_point)
        self.assertTrue(pygplates.GmlPoint([1, 0, 0]) == self.gml_point)
        self.assertTrue(pygplates.GmlPoint((90, 0)) == pygplates.GmlPoint(pygplates.PointOnSphere(0, 0, 1)))
        self.assertTrue(pygplates.GmlPoint((0, 0, 1)) == pygplates.GmlPoint(pygplates.PointOnSphere(0, 0, 1)))

    def test_get(self):
        self.assertTrue(self.gml_point.get_point() == self.point)

    def test_set(self):
        new_point = pygplates.PointOnSphere(0,0,1)
        self.gml_point.set_point(new_point)
        self.assertTrue(self.gml_point.get_point() == new_point)
    
    def test_pickle(self):
        self.assertTrue(self.gml_point == pickle.loads(pickle.dumps(self.gml_point)))


class GmlPolygonCase(unittest.TestCase):
    def setUp(self):
        self.polygon = pygplates.PolygonOnSphere(
                [pygplates.PointOnSphere(1, 0, 0),
                pygplates.PointOnSphere(0, 1, 0),
                pygplates.PointOnSphere(0, 0, 1)])
        self.gml_polygon = pygplates.GmlPolygon(self.polygon)

    def test_get(self):
        self.assertTrue(self.gml_polygon.get_polygon() == self.polygon)

    def test_set(self):
        new_polygon = pygplates.PolygonOnSphere(
                [pygplates.PointOnSphere(-1, 0, 0),
                pygplates.PointOnSphere(0, -1, 0),
                pygplates.PointOnSphere(0, 0, 1)])
        self.gml_polygon.set_polygon(new_polygon)
        self.assertTrue(self.gml_polygon.get_polygon() == new_polygon)
    
    def test_pickle(self):
        self.assertTrue(self.gml_polygon == pickle.loads(pickle.dumps(self.gml_polygon)))


class GmlTimeInstantCase(unittest.TestCase):
    def setUp(self):
        self.geo_time_instant = pygplates.GeoTimeInstant(10)
        self.gml_time_instant1 = pygplates.GmlTimeInstant(self.geo_time_instant)
        self.gml_time_instant2 = pygplates.GmlTimeInstant(self.geo_time_instant.get_value())

    def test_get(self):
        self.assertTrue(self.gml_time_instant1.get_time() == self.geo_time_instant)
        self.assertTrue(self.gml_time_instant2.get_time() == self.geo_time_instant)

    def test_set(self):
        new_geo_time_instant = pygplates.GeoTimeInstant(20)
        self.gml_time_instant1.set_time(new_geo_time_instant)
        self.assertTrue(self.gml_time_instant1.get_time() == new_geo_time_instant)
    
    def test_pickle(self):
        self.assertTrue(self.gml_time_instant1 == pickle.loads(pickle.dumps(self.gml_time_instant1)))


class GmlTimePeriodCase(unittest.TestCase):
    def setUp(self):
        self.begin_time_position = 20
        self.end_geo_time_instant = pygplates.GeoTimeInstant.create_distant_future()
        self.gml_time_period = pygplates.GmlTimePeriod(
                self.begin_time_position, self.end_geo_time_instant)

    def test_contains(self):
        self.assertTrue(self.gml_time_period.contains(self.begin_time_position))
        self.assertTrue(self.gml_time_period.contains(self.end_geo_time_instant))
        self.assertTrue(self.gml_time_period.contains(10))
        self.assertTrue(self.gml_time_period.contains(pygplates.GeoTimeInstant(10)))
        self.assertFalse(self.gml_time_period.contains(30))
        self.assertFalse(self.gml_time_period.contains(pygplates.GeoTimeInstant(30)))

    def test_get(self):
        self.assertTrue(self.gml_time_period.get_begin_time() == self.begin_time_position)
        self.assertTrue(self.gml_time_period.get_end_time() == self.end_geo_time_instant)

    def test_set(self):
        new_begin_geo_time_instant = pygplates.GeoTimeInstant(5)
        new_end_geo_time_instant = pygplates.GeoTimeInstant(1.5)
        self.gml_time_period.set_begin_time(new_begin_geo_time_instant)
        self.assertTrue(self.gml_time_period.get_begin_time() == new_begin_geo_time_instant)
        self.assertTrue(self.gml_time_period.get_end_time() == self.end_geo_time_instant)
        self.gml_time_period.set_end_time(new_end_geo_time_instant)
        self.assertTrue(self.gml_time_period.get_begin_time() == new_begin_geo_time_instant)
        self.assertTrue(self.gml_time_period.get_end_time() == new_end_geo_time_instant)
        
        # Violate the begin/end time class invariant.
        self.assertRaises(pygplates.GmlTimePeriodBeginTimeLaterThanEndTimeError,
                self.gml_time_period.set_begin_time, pygplates.GeoTimeInstant(1.0))
        self.assertRaises(pygplates.GmlTimePeriodBeginTimeLaterThanEndTimeError,
                self.gml_time_period.set_end_time, pygplates.GeoTimeInstant(5.5))
        self.assertRaises(pygplates.GmlTimePeriodBeginTimeLaterThanEndTimeError,
                pygplates.GmlTimePeriod, 1.0, 2.0)
    
    def test_pickle(self):
        self.assertTrue(self.gml_time_period == pickle.loads(pickle.dumps(self.gml_time_period)))


class GpmlArrayCase(unittest.TestCase):
    """Test GpmlArray.
    
    NOTE: The testing of the array elements list implementation is handled in 'test_revisioned_vector.py'.
    GpmlArray essentially just delegates to the RevisionedVector implementation so we just test a few delegate methods here."""
    
    def setUp(self):
        self.original_elements = []
        for i in range(4):
            element = pygplates.XsInteger(i)
            self.original_elements.append(element)
        
        self.gpml_array = pygplates.GpmlArray(self.original_elements)

    def test_get(self):
        self.assertTrue(list(self.gpml_array) == self.original_elements)
        self.assertTrue([element for element in self.gpml_array] == self.original_elements)

    def test_set(self):
        reversed_elements = list(reversed(self.gpml_array))
        self.gpml_array[:] = reversed_elements
        self.assertTrue(list(self.gpml_array) == reversed_elements)
        self.assertTrue(list(self.gpml_array) == [pygplates.XsInteger(i) for i in range(3,-1,-1)])
        
        self.gpml_array.sort(key = lambda i: i.get_integer())
        self.assertTrue(list(self.gpml_array) == [pygplates.XsInteger(i) for i in range(4)])
        
        # Need at least one time sample to create a GpmlArray.
        self.assertRaises(RuntimeError, pygplates.GpmlArray, [])
    
    def test_pickle(self):
        self.assertTrue(self.gpml_array == pickle.loads(pickle.dumps(self.gpml_array)))


class GpmlConstantValueCase(unittest.TestCase):
    def setUp(self):
        self.property_value1 = pygplates.GpmlPlateId(701)
        self.description1 = 'A plate id'
        self.gpml_constant_value1 = pygplates.GpmlConstantValue(self.property_value1, self.description1)
        
        self.property_value2 = pygplates.GpmlPlateId(201)
        self.gpml_constant_value2 = pygplates.GpmlConstantValue(self.property_value2)
        
        # Create a property value in a constant value wrapper but then lose the reference to the wrapper
        # so that only the nested property value exists (this is to test that modifying the property value's
        # state doesn't crash due to a dangling parent reference to the non-existent parent constant value wrapper).
        self.property_value3 = pygplates.GpmlPlateId(201)
        # Note there's no 'self.' on the constant value wrapper.
        gpml_constant_value2 = pygplates.GpmlConstantValue(self.property_value3)
        del gpml_constant_value2 # 'del' doesn't really guarantee anything though.

    def test_get(self):
        self.assertTrue(self.gpml_constant_value1.get_value() == self.property_value1)
        self.assertTrue(self.gpml_constant_value1.get_description() == self.description1)
        self.assertTrue(self.gpml_constant_value2.get_value() == self.property_value2)
        self.assertTrue(self.gpml_constant_value2.get_description() is None)

    def test_set(self):
        new_property_value = pygplates.GpmlPlateId(801)
        self.gpml_constant_value1.set_value(new_property_value)
        self.assertTrue(self.gpml_constant_value1.get_value() == new_property_value)
        new_description = 'Another plate id'
        self.gpml_constant_value1.set_description(new_description)
        self.assertTrue(self.gpml_constant_value1.get_description() == new_description)
        self.gpml_constant_value1.set_description()
        self.assertTrue(self.gpml_constant_value1.get_description() is None)
        new_description2 = 'Yet another plate id'
        self.gpml_constant_value1.set_description(new_description2)
        self.assertTrue(self.gpml_constant_value1.get_description() == new_description2)
        
        # Test that this does not crash due to dangling parent reference to non-existent constant value wrapper.
        self.property_value3.set_plate_id(101)
    
    def test_pickle(self):
        self.assertTrue(self.gpml_constant_value1 == pickle.loads(pickle.dumps(self.gpml_constant_value1)))
        self.assertTrue(self.gpml_constant_value2 == pickle.loads(pickle.dumps(self.gpml_constant_value2)))


class GpmlFiniteRotationCase(unittest.TestCase):
    def setUp(self):
        self.finite_rotation = pygplates.FiniteRotation(pygplates.PointOnSphere(1,0,0), 0.3)
        self.gpml_finite_rotation = pygplates.GpmlFiniteRotation(self.finite_rotation)

    def test_get(self):
        self.assertTrue(pygplates.FiniteRotation.are_equivalent(
                self.gpml_finite_rotation.get_finite_rotation(), self.finite_rotation))

    def test_set(self):
        new_finite_rotation = pygplates.FiniteRotation(pygplates.PointOnSphere(0,1,0), 0.4)
        self.gpml_finite_rotation.set_finite_rotation(new_finite_rotation)
        self.assertTrue(pygplates.FiniteRotation.are_equivalent(
                self.gpml_finite_rotation.get_finite_rotation(), new_finite_rotation))
    
    def test_pickle(self):
        self.assertTrue(self.gpml_finite_rotation == pickle.loads(pickle.dumps(self.gpml_finite_rotation)))


# Not including interpolation function since it is not really used (yet) in GPlates and hence
# is just extra baggage for the python API user (we can add it later though)...
#class GpmlFiniteRotationSlerpCase(unittest.TestCase):
#    def test_create(self):
#        gpml_finite_rotation_slerp = pygplates.GpmlFiniteRotationSlerp()
#        self.assertTrue(isinstance(gpml_finite_rotation_slerp, pygplates.GpmlFiniteRotationSlerp))
#        self.assertTrue(isinstance(gpml_finite_rotation_slerp, pygplates.GpmlInterpolationFunction))


class GpmlIrregularSamplingCase(unittest.TestCase):
    """Test GpmlIrregularSampling.
    
    NOTE: The testing of the time sample list (GpmlTimeSampleList) is handled in 'test_revisioned_vector.py'."""
    
    def setUp(self):
        self.original_time_samples = []
        for i in range(4):
            ts = pygplates.GpmlTimeSample(pygplates.XsInteger(i), i)
            self.original_time_samples.append(ts)
        
        self.gpml_irregular_sampling = pygplates.GpmlIrregularSampling(
                self.original_time_samples
                # Not including interpolation function since it is not really used (yet) in GPlates and hence
                # is just extra baggage for the python API user (we can add it later though)...
                #, pygplates.GpmlFiniteRotationSlerp()
                )

    def test_get(self):
        # Not including interpolation function since it is not really used (yet) in GPlates and hence
        # is just extra baggage for the python API user (we can add it later though)...
        #self.assertTrue(isinstance(self.gpml_irregular_sampling.get_interpolation_function(), pygplates.GpmlInterpolationFunction))
        
        self.assertTrue(self.gpml_irregular_sampling.get_value_type() == pygplates.XsInteger)
        self.assertTrue(list(self.gpml_irregular_sampling.get_time_samples()) == self.original_time_samples)
        self.assertTrue(list(self.gpml_irregular_sampling) == self.original_time_samples)
        self.assertTrue([time_sample for time_sample in self.gpml_irregular_sampling] == self.original_time_samples)

    def test_sorted_at_creation(self):
        # The constructor sorts the time samples from most recent to least recent
        # (keeping time samples with equal times in the order given).
        time_samples = [pygplates.GpmlTimeSample(pygplates.XsDouble(value), time)
                        for value, time in ((1, 10), (2, 0), (3, 5), (4, 0))]
        gpml_irregular_sampling = pygplates.GpmlIrregularSampling(time_samples)
        self.assertEqual([time_sample.get_time() for time_sample in gpml_irregular_sampling], [0, 0, 5, 10])
        self.assertEqual([time_sample.get_value().get_double() for time_sample in gpml_irregular_sampling], [2, 4, 3, 1])
        self.assertAlmostEqual(gpml_irregular_sampling.get_value(7.5).get_double(), 2)
        # Reordered least recent first afterwards (eg, reversed), it still interpolates.
        gpml_irregular_sampling.reverse()
        self.assertEqual([time_sample.get_time() for time_sample in gpml_irregular_sampling], [10, 5, 0, 0])
        self.assertAlmostEqual(gpml_irregular_sampling.get_value(7.5).get_double(), 2)
        self.assertEqual(len(gpml_irregular_sampling.get_time_samples_bounding_time(7.5)), 2)
        # So a sampling given least recent first works too (previously its samples were kept in that order).
        gpml_irregular_sampling = pygplates.GpmlIrregularSampling(list(reversed(time_samples[:3])))
        self.assertEqual([time_sample.get_time() for time_sample in gpml_irregular_sampling], [0, 5, 10])

    def test_sorted_when_read(self):
        # A sampling written out of time order (by changing the list directly) is sorted when read.
        gpml_irregular_sampling = pygplates.GpmlIrregularSampling(
                [pygplates.GpmlTimeSample(pygplates.GpmlFiniteRotation(pygplates.FiniteRotation((0, 0), time)), time)
                 for time in (0, 5, 10)])
        gpml_irregular_sampling[:] = list(reversed(gpml_irregular_sampling))
        self.assertEqual([time_sample.get_time() for time_sample in gpml_irregular_sampling], [10, 5, 0])
        feature = pygplates.Feature.create_total_reconstruction_sequence(0, 801, gpml_irregular_sampling)
        filename = os.path.join(tempfile.mkdtemp(), 'sorted_when_read.gpml')
        try:
            pygplates.FeatureCollection([feature]).write(filename)
            read_feature = next(iter(pygplates.FeatureCollection(filename)))
        finally:
            os.remove(filename)
            os.rmdir(os.path.dirname(filename))
        _, _, read_gpml_irregular_sampling = read_feature.get_total_reconstruction_pole()
        self.assertEqual([time_sample.get_time() for time_sample in read_gpml_irregular_sampling], [0, 5, 10])

    def test_get_value_distant_times(self):
        # A time sample bounding 'time' at distant past raises InterpolationError...
        gpml_irregular_sampling = pygplates.GpmlIrregularSampling([
                pygplates.GpmlTimeSample(pygplates.XsDouble(1), 0),
                pygplates.GpmlTimeSample(pygplates.XsDouble(2), pygplates.GeoTimeInstant.create_distant_past())])
        self.assertRaises(pygplates.InterpolationError, gpml_irregular_sampling.get_value, 10)
        # ...but a distant past (or future) 'time' is just outside the time range of the time samples.
        gpml_irregular_sampling = pygplates.GpmlIrregularSampling([
                pygplates.GpmlTimeSample(pygplates.XsDouble(1), 0),
                pygplates.GpmlTimeSample(pygplates.XsDouble(2), 10)])
        self.assertTrue(gpml_irregular_sampling.get_value(pygplates.GeoTimeInstant.create_distant_past()) is None)
        self.assertTrue(gpml_irregular_sampling.get_value(float('-inf')) is None)

    def test_set_value_is_enabled(self):
        # 'is_enabled=None' means enabled (the default), both for a new and an existing time sample.
        self.gpml_irregular_sampling.set_value(pygplates.XsInteger(10), 10, is_enabled=None)
        self.assertTrue(self.gpml_irregular_sampling[-1].is_enabled())
        self.gpml_irregular_sampling[0].set_disabled()
        self.gpml_irregular_sampling.set_value(pygplates.XsInteger(10), 0, None, None)
        self.assertTrue(self.gpml_irregular_sampling[0].is_enabled())
        self.gpml_irregular_sampling.set_value(pygplates.XsInteger(10), 0, is_enabled=False)
        self.assertTrue(self.gpml_irregular_sampling[0].is_disabled())

    def test_set_value_type(self):
        # A value of another type is refused at an existing time, and also where a new time sample would be inserted
        # (between time samples, or before or after all of them), leaving the time samples unchanged.
        time_samples = list(self.gpml_irregular_sampling)
        for time in (2, 1.5, -1, 10):
            self.assertRaises(ValueError, self.gpml_irregular_sampling.set_value, pygplates.XsString('x'), time)
        self.assertTrue(list(self.gpml_irregular_sampling) == time_samples)
        self.gpml_irregular_sampling.set_value(pygplates.XsInteger(10), 1.5)
        self.assertTrue(len(self.gpml_irregular_sampling) == 5)
        # The check leaves the existing time samples' values attached to their samples: a value held before an insert,
        # and changed after it, is still the sample's value when the sample's value is replaced.
        sampling = pygplates.GpmlIrregularSampling([pygplates.GpmlTimeSample(pygplates.XsInteger(1), 0),
                                                    pygplates.GpmlTimeSample(pygplates.XsInteger(2), 10)])
        value = sampling[0].get_value()
        sampling.set_value(pygplates.XsInteger(5), 5)
        value.set_integer(100)
        sampling[0].set_value(pygplates.XsInteger(7))
        self.assertTrue(value.get_integer() == 100)
        # Enumerations of different enumeration types are different types (and have no class of their own).
        enumeration_sampling = pygplates.GpmlIrregularSampling([pygplates.GpmlTimeSample(
                pygplates.Enumeration(pygplates.EnumerationType.create_gpml('SubductionPolarityEnumeration'), 'Left'), 0)])
        self.assertRaises(ValueError, enumeration_sampling.set_value,
                pygplates.Enumeration(pygplates.EnumerationType.create_gpml('DipSlipEnumeration'), 'Extension'), 10)
        enumeration_sampling.set_value(
                pygplates.Enumeration(pygplates.EnumerationType.create_gpml('SubductionPolarityEnumeration'), 'Right'), 10)
        self.assertTrue(len(enumeration_sampling) == 2)

    def test_set(self):
        gpml_time_sample_list = self.gpml_irregular_sampling.get_time_samples()
        reversed_time_samples = list(reversed(self.original_time_samples))
        gpml_time_sample_list[:] = reversed_time_samples
        self.assertTrue(list(self.gpml_irregular_sampling.get_time_samples()) == reversed_time_samples)
        self.assertTrue(list(self.gpml_irregular_sampling.get_time_samples()) ==
                [pygplates.GpmlTimeSample(pygplates.XsInteger(i), i) for i in range(3,-1,-1)])

        reversed_time_samples = list(reversed(self.gpml_irregular_sampling))
        self.gpml_irregular_sampling[:] = reversed_time_samples
        self.assertTrue(list(self.gpml_irregular_sampling) == reversed_time_samples)
        self.assertTrue(list(self.gpml_irregular_sampling) ==
                [pygplates.GpmlTimeSample(pygplates.XsInteger(i), i) for i in range(4)])
        
        # Should be able to do list operations directly on the GpmlIrregularSampling instance.
        self.gpml_irregular_sampling.sort(key = lambda ts: -ts.get_time())
        self.assertTrue(list(self.gpml_irregular_sampling) ==
                [pygplates.GpmlTimeSample(pygplates.XsInteger(i), i) for i in range(3,-1,-1)])
        
        # Not including interpolation function since it is not really used (yet) in GPlates and hence
        # is just extra baggage for the python API user (we can add it later though)...
        #self.gpml_irregular_sampling.set_interpolation_function()
        #self.assertTrue(self.gpml_irregular_sampling.get_interpolation_function() is None)
        #interpolation_func = pygplates.GpmlFiniteRotationSlerp()
        #self.gpml_irregular_sampling.set_interpolation_function(interpolation_func)
        #self.assertTrue(self.gpml_irregular_sampling.get_interpolation_function() == interpolation_func)
        
        # Need at least one time sample to create a GpmlIrregularSampling.
        self.assertRaises(RuntimeError, pygplates.GpmlIrregularSampling, [])
    
    def test_pickle(self):
        self.assertTrue(self.gpml_irregular_sampling == pickle.loads(pickle.dumps(self.gpml_irregular_sampling)))
        # Test pickling of list of GpmlTimeSample (returned by GpmlIrregularSampling.get_enabled_time_samples())...
        self.assertTrue(self.gpml_irregular_sampling.get_enabled_time_samples() == pickle.loads(pickle.dumps(self.gpml_irregular_sampling.get_enabled_time_samples())))
        # Test pickling of GpmlTimeSampleList (returned by GpmlIrregularSampling.get_time_samples())...
        self.assertTrue(self.gpml_irregular_sampling.get_time_samples() == pickle.loads(pickle.dumps(self.gpml_irregular_sampling.get_time_samples())))


class GpmlKeyValueDictionaryCase(unittest.TestCase):
    def setUp(self):
        self.gpml_key_value_dictionary = pygplates.GpmlKeyValueDictionary()
        for i in range(4):
            self.gpml_key_value_dictionary.set(str(i), i)

    def test_construct(self):
        gpml_key_value_dictionary = pygplates.GpmlKeyValueDictionary(
                [('name', 'Test')])
        self.assertTrue(len(gpml_key_value_dictionary) == 1)
        
        gpml_key_value_dictionary = pygplates.GpmlKeyValueDictionary(
                {'name' : 'Test'})
        self.assertTrue(len(gpml_key_value_dictionary) == 1)
        
        gpml_key_value_dictionary = pygplates.GpmlKeyValueDictionary(
                [('name', 'Test'), ('id', 23)])
        self.assertTrue(len(gpml_key_value_dictionary) == 2)
        self.assertTrue(gpml_key_value_dictionary.get('name') == 'Test')
        self.assertTrue(gpml_key_value_dictionary.get('id') == 23)
        
        gpml_key_value_dictionary = pygplates.GpmlKeyValueDictionary(
                {'name' : 'Test', 'id' : 23})
        self.assertTrue(len(gpml_key_value_dictionary) == 2)
        self.assertTrue(gpml_key_value_dictionary.get('name') == 'Test')
        self.assertTrue(gpml_key_value_dictionary.get('id') == 23)

        # Each (key, value) pair can be any 2-element iterable (eg, an iterator).
        gpml_key_value_dictionary = pygplates.GpmlKeyValueDictionary(
                [iter(('name', 'Test')), (x for x in ('id', 23))])
        self.assertTrue(gpml_key_value_dictionary.get('name') == 'Test')
        self.assertTrue(gpml_key_value_dictionary.get('id') == 23)
        # Even a 'dict' with two keys (iterating a 'dict' gives its keys).
        gpml_key_value_dictionary = pygplates.GpmlKeyValueDictionary([{'name' : 1, 'Test' : 2}])
        self.assertTrue(gpml_key_value_dictionary.get('name') == 'Test')

    def test_len(self):
        self.assertTrue(len(self.gpml_key_value_dictionary) == 4)
        self.assertTrue(len(pygplates.GpmlKeyValueDictionary()) == 0)

    def test_contains(self):
        for i in range(4):
            self.assertTrue(str(i) in self.gpml_key_value_dictionary)
        self.assertTrue(str(4) not in self.gpml_key_value_dictionary)

    def test_iter(self):
        self.assertTrue(len(self.gpml_key_value_dictionary) == 4)
        count = 0
        for key in self.gpml_key_value_dictionary:
            count += 1
            self.assertTrue(key in self.gpml_key_value_dictionary)
            self.assertTrue(key in [str(i) for i in range(4)])
            self.assertTrue(self.gpml_key_value_dictionary.get(key) in range(4))
        self.assertTrue(count == 4)

    def test_get(self):
        for i in range(4):
            self.assertTrue(self.gpml_key_value_dictionary.get(str(i)) == i)
        self.assertFalse(self.gpml_key_value_dictionary.get(str(4)))
        self.assertTrue(self.gpml_key_value_dictionary.get(str(4), 4) == 4)

    def test_set(self):
        # Override existing value.
        self.assertTrue(len(self.gpml_key_value_dictionary) == 4)
        self.gpml_key_value_dictionary.set(str(1), 10)
        self.assertTrue(len(self.gpml_key_value_dictionary) == 4)
        for i in range(4):
            if i == 1:
                self.assertTrue(self.gpml_key_value_dictionary.get(str(1)) == 10)
                self.assertTrue(isinstance(self.gpml_key_value_dictionary.get(str(1)), int))
            else:
                self.assertTrue(self.gpml_key_value_dictionary.get(str(i)) == i)
        self.gpml_key_value_dictionary.set('test_key', 10.2)
        self.assertTrue(self.gpml_key_value_dictionary.get('test_key') == 10.2)
        self.gpml_key_value_dictionary.set('test_key', 'test_value')
        self.assertTrue(self.gpml_key_value_dictionary.get('test_key') == 'test_value')
        self.gpml_key_value_dictionary.set('test_key2', 'test_value2')
        self.assertTrue(self.gpml_key_value_dictionary.get('test_key') == 'test_value')
        self.assertTrue(self.gpml_key_value_dictionary.get('test_key2') == 'test_value2')

    def test_remove(self):
        self.assertTrue(len(self.gpml_key_value_dictionary) == 4)
        self.gpml_key_value_dictionary.remove(str(1))
        self.assertTrue(len(self.gpml_key_value_dictionary) == 3)
        # Removing same attribute twice should be fine.
        self.gpml_key_value_dictionary.remove(str(1))
        self.assertTrue(len(self.gpml_key_value_dictionary) == 3)
        for i in range(4):
            if i != 1:
                self.assertTrue(self.gpml_key_value_dictionary.get(str(i)) == i)
        self.assertFalse(self.gpml_key_value_dictionary.get(str(1)))
        self.assertTrue(self.gpml_key_value_dictionary.get(str(1), 1) == 1)
    
    def test_pickle(self):
        self.assertTrue(self.gpml_key_value_dictionary == pickle.loads(pickle.dumps(self.gpml_key_value_dictionary)))


class GpmlOldPlatesHeaderCase(unittest.TestCase):
    def setUp(self):
        self.gpml_old_plates_header = pygplates.GpmlOldPlatesHeader(
                region_number=10,
                reference_number=11,
                string_number=12,
                geographic_description='geographic description',
                plate_id_number=201,
                age_of_appearance=20.6,
                age_of_disappearance=10.2,
                data_type_code='RI',
                data_type_code_number=13,
                data_type_code_number_additional='a',
                conjugate_plate_id_number=701,
                colour_code=14,
                number_of_points=15)

    def test_get(self):
        self.assertTrue(self.gpml_old_plates_header.get_region_number() == 10)
        self.assertTrue(self.gpml_old_plates_header.get_reference_number() == 11)
        self.assertTrue(self.gpml_old_plates_header.get_string_number() == 12)
        self.assertTrue(self.gpml_old_plates_header.get_geographic_description() == 'geographic description')
        self.assertTrue(self.gpml_old_plates_header.get_plate_id_number() == 201)
        self.assertAlmostEqual(self.gpml_old_plates_header.get_age_of_appearance(), 20.6)
        self.assertAlmostEqual(self.gpml_old_plates_header.get_age_of_disappearance(), 10.2)
        self.assertTrue(self.gpml_old_plates_header.get_data_type_code() == 'RI')
        self.assertTrue(self.gpml_old_plates_header.get_data_type_code_number() == 13)
        self.assertTrue(self.gpml_old_plates_header.get_data_type_code_number_additional() == 'a')
        self.assertTrue(self.gpml_old_plates_header.get_conjugate_plate_id_number() == 701)
        self.assertTrue(self.gpml_old_plates_header.get_colour_code() == 14)
        self.assertTrue(self.gpml_old_plates_header.get_number_of_points() == 15)

    def test_set(self):
        self.gpml_old_plates_header.set_region_number(20)
        self.assertTrue(self.gpml_old_plates_header.get_region_number() == 20)
        self.gpml_old_plates_header.set_reference_number(21)
        self.assertTrue(self.gpml_old_plates_header.get_reference_number() == 21)
        self.gpml_old_plates_header.set_string_number(22)
        self.assertTrue(self.gpml_old_plates_header.get_string_number() == 22)
        self.gpml_old_plates_header.set_geographic_description('another geographic description')
        self.assertTrue(self.gpml_old_plates_header.get_geographic_description() == 'another geographic description')
        self.gpml_old_plates_header.set_plate_id_number(202)
        self.assertTrue(self.gpml_old_plates_header.get_plate_id_number() == 202)
        self.gpml_old_plates_header.set_age_of_appearance(30.6)
        self.assertAlmostEqual(self.gpml_old_plates_header.get_age_of_appearance(), 30.6)
        self.gpml_old_plates_header.set_age_of_disappearance(20.2)
        self.assertAlmostEqual(self.gpml_old_plates_header.get_age_of_disappearance(), 20.2)
        self.gpml_old_plates_header.set_data_type_code('TF')
        self.assertTrue(self.gpml_old_plates_header.get_data_type_code() == 'TF')
        self.gpml_old_plates_header.set_data_type_code_number(23)
        self.assertTrue(self.gpml_old_plates_header.get_data_type_code_number() == 23)
        self.gpml_old_plates_header.set_data_type_code_number_additional('b')
        self.assertTrue(self.gpml_old_plates_header.get_data_type_code_number_additional() == 'b')
        self.gpml_old_plates_header.set_conjugate_plate_id_number(702)
        self.assertTrue(self.gpml_old_plates_header.get_conjugate_plate_id_number() == 702)
        self.gpml_old_plates_header.set_colour_code(24)
        self.assertTrue(self.gpml_old_plates_header.get_colour_code() == 24)
        self.gpml_old_plates_header.set_number_of_points(25)
        self.assertTrue(self.gpml_old_plates_header.get_number_of_points() == 25)
    
    def test_pickle(self):
        self.assertTrue(self.gpml_old_plates_header == pickle.loads(pickle.dumps(self.gpml_old_plates_header)))


class GpmlPiecewiseAggregationCase(unittest.TestCase):
    """Test GpmlPiecewiseAggregation.
    
    NOTE: The testing of the time window list (GpmlTimeWindowList) is handled in 'test_revisioned_vector.py'."""
    
    def setUp(self):
        self.original_time_windows = []
        for i in range(4):
            tw = pygplates.GpmlTimeWindow(
                pygplates.XsInteger(i),
                pygplates.GeoTimeInstant(i+1), # begin time - earlier
                i)   # end time - later
            self.original_time_windows.append(tw)
        
        self.gpml_piecewise_aggregation = pygplates.GpmlPiecewiseAggregation(self.original_time_windows)

    def test_get(self):
        self.assertTrue(self.gpml_piecewise_aggregation.get_value_type() == pygplates.XsInteger)
        self.assertTrue(list(self.gpml_piecewise_aggregation.get_time_windows()) == self.original_time_windows)
        self.assertTrue(list(self.gpml_piecewise_aggregation) == self.original_time_windows)
        self.assertTrue([time_window for time_window in self.gpml_piecewise_aggregation] == self.original_time_windows)

    def test_set(self):
        # Need at least one time sample to create a GpmlPiecewiseAggregation.
        self.assertRaises(RuntimeError, pygplates.GpmlPiecewiseAggregation, [])

        gpml_time_window_list = self.gpml_piecewise_aggregation.get_time_windows()
        reversed_time_windows = list(reversed(self.original_time_windows))
        gpml_time_window_list[:] = reversed_time_windows
        self.assertTrue(list(self.gpml_piecewise_aggregation.get_time_windows()) == reversed_time_windows)
        self.assertTrue(list(self.gpml_piecewise_aggregation.get_time_windows()) ==
                [pygplates.GpmlTimeWindow(pygplates.XsInteger(i), i+1, i) for i in range(3,-1,-1)])

        reversed_time_windows = list(reversed(self.gpml_piecewise_aggregation))
        self.gpml_piecewise_aggregation[:] = reversed_time_windows
        self.assertTrue(list(self.gpml_piecewise_aggregation) == reversed_time_windows)
        self.assertTrue(list(self.gpml_piecewise_aggregation) ==
                [pygplates.GpmlTimeWindow(pygplates.XsInteger(i), i+1, i) for i in range(4)])
        
        # Should be able to do list operations directly on the GpmlPiecewiseAggregation instance.
        self.gpml_piecewise_aggregation.sort(key = lambda tw: -tw.get_begin_time())
        self.assertTrue(list(self.gpml_piecewise_aggregation) ==
                [pygplates.GpmlTimeWindow(pygplates.XsInteger(i), i+1, i) for i in range(3,-1,-1)])
        self.gpml_piecewise_aggregation.sort(key = lambda tw: tw.get_begin_time())
        self.assertTrue(list(self.gpml_piecewise_aggregation) ==
                [pygplates.GpmlTimeWindow(pygplates.XsInteger(i), i+1, i) for i in range(4)])
        
        # Replace the second and third time windows with a new time window that spans both.
        self.gpml_piecewise_aggregation[1:3] = [
                pygplates.GpmlTimeWindow(pygplates.XsInteger(10),
                self.gpml_piecewise_aggregation[2].get_begin_time(),
                self.gpml_piecewise_aggregation[1].get_end_time())]
        self.assertTrue(list(self.gpml_piecewise_aggregation) ==
                [pygplates.GpmlTimeWindow(pygplates.XsInteger(i), bt, et) for i, bt, et in [(0,1,0), (10,3,1), (3,4,3)]])

    def test_set_value_type(self):
        # A value of another type is refused, leaving the time windows unchanged (a split or clipped window included).
        time_windows = list(self.gpml_piecewise_aggregation)
        self.assertRaises(ValueError, self.gpml_piecewise_aggregation.set_value, pygplates.XsString('x'), 2.5, 1.5)
        self.assertRaises(ValueError, self.gpml_piecewise_aggregation.set_value,
                pygplates.GpmlConstantValue(pygplates.XsString('x')), 10, 5)
        self.assertTrue(list(self.gpml_piecewise_aggregation) == time_windows)
        # Windows that are not wrapped get a value that is not wrapped.
        self.gpml_piecewise_aggregation.set_value(pygplates.XsInteger(10), 10, 5)
        self.assertTrue(self.gpml_piecewise_aggregation[-1].get_value() == pygplates.XsInteger(10))
        # Windows that are wrapped (as when read from a file) wrap a value given without a wrapper.
        aggregation = pygplates.GpmlPiecewiseAggregation([
                pygplates.GpmlTimeWindow(pygplates.GpmlConstantValue(pygplates.XsInteger(1)), 10, 0)])
        held_value = aggregation[0].get_value()
        new_time_window = aggregation.set_value(pygplates.XsInteger(2), 20, 10)
        self.assertTrue(isinstance(new_time_window.get_value(), pygplates.GpmlConstantValue))
        self.assertTrue(new_time_window.get_value().get_value() == pygplates.XsInteger(2))
        aggregation.set_value(pygplates.GpmlConstantValue(pygplates.XsInteger(3)), 30, 20)
        self.assertRaises(ValueError, aggregation.set_value, pygplates.XsString('x'), 40, 30)
        self.assertTrue(len(aggregation) == 3)
        # The check leaves the existing windows' values attached to their windows.
        held_value.set_value(pygplates.XsInteger(100))
        aggregation[0].set_value(pygplates.XsInteger(7))
        self.assertTrue(held_value.get_value() == pygplates.XsInteger(100))

    def test_pickle(self):
        self.assertTrue(self.gpml_piecewise_aggregation == pickle.loads(pickle.dumps(self.gpml_piecewise_aggregation)))
        # Test pickling of GpmlTimeSampleList (returned by GpmlIrregularSampling.get_time_samples())...
        self.assertTrue(self.gpml_piecewise_aggregation.get_time_windows() == pickle.loads(pickle.dumps(self.gpml_piecewise_aggregation.get_time_windows())))


class GpmlPlateIdCase(unittest.TestCase):
    def setUp(self):
        self.plate_id = 701
        self.gpml_plate_id = pygplates.GpmlPlateId(self.plate_id)

    def test_get(self):
        self.assertTrue(self.gpml_plate_id.get_plate_id() == self.plate_id)

    def test_set(self):
        new_plate_id = 201
        self.gpml_plate_id.set_plate_id(new_plate_id)
        self.assertTrue(self.gpml_plate_id.get_plate_id() == new_plate_id)
    
    def test_pickle(self):
        self.assertTrue(self.gpml_plate_id == pickle.loads(pickle.dumps(self.gpml_plate_id)))


class GpmlPolarityChronIdCase(unittest.TestCase):
    def setUp(self):
        self.era = 'Cenozoic'
        self.major_region = 34
        self.minor_region = 'ad'
        self.gpml_polarity_chron_id = pygplates.GpmlPolarityChronId(
                self.era, self.major_region, self.minor_region)

    def test_get(self):
        self.assertTrue(self.gpml_polarity_chron_id.get_era() == self.era)
        self.assertTrue(self.gpml_polarity_chron_id.get_major_region() == self.major_region)
        self.assertTrue(self.gpml_polarity_chron_id.get_minor_region() == self.minor_region)

    def test_set(self):
        new_era = 'Mesozoic'
        new_major_region = 20
        new_minor_region = 'c'
        self.gpml_polarity_chron_id.set_era(new_era)
        self.assertTrue(self.gpml_polarity_chron_id.get_era() == new_era)
        self.gpml_polarity_chron_id.set_major_region(new_major_region)
        self.assertTrue(self.gpml_polarity_chron_id.get_major_region() == new_major_region)
        self.gpml_polarity_chron_id.set_minor_region(new_minor_region)
        self.assertTrue(self.gpml_polarity_chron_id.get_minor_region() == new_minor_region)
        
        self.assertTrue(pygplates.GpmlPolarityChronId(major_region=34, minor_region='ad').get_era() is None)
        self.assertTrue(pygplates.GpmlPolarityChronId(era='Cenozoic', minor_region='ad').get_major_region() is None)
        self.assertTrue(pygplates.GpmlPolarityChronId(era='Cenozoic', major_region=34).get_minor_region() is None)
        
        # Violate the era class invariant.
        self.assertRaises(pygplates.InformationModelError, pygplates.GpmlPolarityChronId, 'UnknownEra')
        self.assertRaises(pygplates.InformationModelError, pygplates.GpmlPolarityChronId.set_era, self.gpml_polarity_chron_id, 'UnknownEra')
    
    def test_pickle(self):
        self.assertTrue(self.gpml_polarity_chron_id == pickle.loads(pickle.dumps(self.gpml_polarity_chron_id)))


class GpmlPropertyDelegateCase(unittest.TestCase):
    def setUp(self):
        self.feature_id = pygplates.FeatureId.create_unique_id()
        self.property_name = pygplates.PropertyName.gpml_center_line_of
        self.property_type = pygplates.GmlLineString
        self.gpml_property_delegate = pygplates.GpmlPropertyDelegate(
                self.feature_id, self.property_name, self.property_type)

    def test_get(self):
        self.assertTrue(self.gpml_property_delegate.get_feature_id() == self.feature_id)
        self.assertTrue(self.gpml_property_delegate.get_property_name() == self.property_name)
        self.assertTrue(self.gpml_property_delegate.get_property_type() == self.property_type)
    
    def test_pickle(self):
        self.assertTrue(self.gpml_property_delegate == pickle.loads(pickle.dumps(self.gpml_property_delegate)))


class SetValueTypeCase(unittest.TestCase):
    def test_set_value_of_another_type(self):
        # A time sample, time window or constant value wrapper only accepts a value of its own type,
        # and a rejected value changes nothing.
        for wrapper in (pygplates.GpmlTimeSample(pygplates.GpmlPlateId(701), 10),
                        pygplates.GpmlTimeWindow(pygplates.GpmlPlateId(701), 20, 10),
                        pygplates.GpmlConstantValue(pygplates.GpmlPlateId(701))):
            self.assertRaises(ValueError, wrapper.set_value, pygplates.XsInteger(801))
            self.assertEqual(wrapper.get_value(), pygplates.GpmlPlateId(701))
            wrapper.set_value(pygplates.GpmlPlateId(801))
            self.assertEqual(wrapper.get_value(), pygplates.GpmlPlateId(801))

    def test_set_value_round_trip(self):
        # A rotation sample replaced with 'set_value()' reads back from a file as a rotation.
        total_reconstruction_pole = pygplates.GpmlIrregularSampling([
                pygplates.GpmlTimeSample(pygplates.GpmlFiniteRotation(pygplates.FiniteRotation.create_identity_rotation()), 0),
                pygplates.GpmlTimeSample(pygplates.GpmlFiniteRotation(pygplates.FiniteRotation((0, 0), 0.1)), 10)])
        total_reconstruction_pole[1].set_value(pygplates.GpmlFiniteRotation(pygplates.FiniteRotation((0, 0), 0.2)))
        feature = pygplates.Feature.create_total_reconstruction_sequence(0, 801, total_reconstruction_pole)
        filename = os.path.join(tempfile.mkdtemp(), 'set_value_round_trip.gpml')
        try:
            pygplates.FeatureCollection([feature]).write(filename)
            read_feature = next(iter(pygplates.FeatureCollection(filename)))
        finally:
            os.remove(filename)
            os.rmdir(os.path.dirname(filename))
        _, _, read_total_reconstruction_pole = read_feature.get_total_reconstruction_pole()
        self.assertTrue(read_total_reconstruction_pole.get_value_type() == pygplates.GpmlFiniteRotation)
        self.assertTrue(read_total_reconstruction_pole[1].get_value().get_finite_rotation() == (
                pygplates.FiniteRotation((0, 0), 0.2)))

    # A time-dependent topological boundary, as GPlates writes it: the time window's value is wrapped
    # in a 'gpml:ConstantValue', which the reader requires.
    TIME_WINDOW_GPML = """<?xml version="1.0" encoding="UTF-8"?>
<gpml:FeatureCollection xmlns:gpml="http://www.gplates.org/gplates" xmlns:gml="http://www.opengis.net/gml" gpml:version="1.6.0322">
 <gml:featureMember>
  <gpml:TopologicalClosedPlateBoundary>
   <gpml:boundary>
    <gpml:PiecewiseAggregation>
     <gpml:valueType>gpml:TopologicalPolygon</gpml:valueType>
     <gpml:timeWindow>
      <gpml:TimeWindow>
       <gpml:timeDependentPropertyValue>
        <gpml:ConstantValue>
         <gpml:value>
          <gpml:TopologicalPolygon>
           <gpml:exterior>
            <gpml:TopologicalSections>
             <gpml:section>
              <gpml:TopologicalLineSection>
               <gpml:sourceGeometry>
                <gpml:PropertyDelegate>
                 <gpml:targetFeature>GPlates-section</gpml:targetFeature>
                 <gpml:targetProperty>gpml:centerLineOf</gpml:targetProperty>
                 <gpml:valueType>gml:LineString</gpml:valueType>
                </gpml:PropertyDelegate>
               </gpml:sourceGeometry>
               <gpml:reverseOrder>false</gpml:reverseOrder>
              </gpml:TopologicalLineSection>
             </gpml:section>
            </gpml:TopologicalSections>
           </gpml:exterior>
          </gpml:TopologicalPolygon>
         </gpml:value>
         <gpml:valueType>gpml:TopologicalPolygon</gpml:valueType>
        </gpml:ConstantValue>
       </gpml:timeDependentPropertyValue>
       <gpml:validTime>
        <gml:TimePeriod>
         <gml:begin><gml:TimeInstant><gml:timePosition>100</gml:timePosition></gml:TimeInstant></gml:begin>
         <gml:end><gml:TimeInstant><gml:timePosition>0</gml:timePosition></gml:TimeInstant></gml:end>
        </gml:TimePeriod>
       </gpml:validTime>
       <gpml:valueType>gpml:TopologicalPolygon</gpml:valueType>
      </gpml:TimeWindow>
     </gpml:timeWindow>
    </gpml:PiecewiseAggregation>
   </gpml:boundary>
  </gpml:TopologicalClosedPlateBoundary>
 </gml:featureMember>
</gpml:FeatureCollection>
"""

    def test_set_value_on_time_window_read_from_file(self):
        # A time window read from a file holds its value in a 'GpmlConstantValue', and its value type is the
        # type of the value inside. 'set_value()' accepts the value wrapped or not (wrapping it if not), so
        # that the boundary still reads back after a save, and rejects a value of another type.
        def read_boundary(filename):
            feature = next(iter(pygplates.FeatureCollection(filename)))
            return feature, feature.get(pygplates.PropertyName.gpml_boundary).get_time_dependent_value()

        with tempfile.TemporaryDirectory() as tmp_dir:
            filename = os.path.join(tmp_dir, 'time_window.gpml')
            with open(filename, 'w') as gpml_file:
                gpml_file.write(self.TIME_WINDOW_GPML)
            _, piecewise_aggregation = read_boundary(filename)
            self.assertTrue(isinstance(piecewise_aggregation, pygplates.GpmlPiecewiseAggregation))
            polygon = piecewise_aggregation[0].get_value().get_value()
            self.assertTrue(isinstance(polygon, pygplates.GpmlTopologicalPolygon))

            for new_value in (lambda window: window.get_value().clone(),
                              lambda window: pygplates.GpmlConstantValue(polygon.clone()),
                              lambda window: polygon.clone()):
                feature, piecewise_aggregation = read_boundary(filename)
                window = piecewise_aggregation[0]
                self.assertTrue(window.get_value_type() == pygplates.GpmlTopologicalPolygon)
                window.set_value(new_value(window))
                self.assertTrue(isinstance(window.get_value(), pygplates.GpmlConstantValue))
                self.assertTrue(window.get_value().get_value() == polygon)

                saved_filename = os.path.join(tmp_dir, 'time_window_saved.gpml')
                pygplates.FeatureCollection([feature]).write(saved_filename)
                saved_feature, saved_piecewise_aggregation = read_boundary(saved_filename)
                self.assertTrue(isinstance(saved_piecewise_aggregation, pygplates.GpmlPiecewiseAggregation))
                self.assertTrue(saved_feature.get_topological_geometry() == polygon)

            _, piecewise_aggregation = read_boundary(filename)
            window = piecewise_aggregation[0]
            self.assertRaises(ValueError, window.set_value, pygplates.GpmlPlateId(801))
            self.assertRaises(ValueError, window.set_value, pygplates.GpmlConstantValue(pygplates.GpmlPlateId(801)))
            self.assertTrue(window.get_value().get_value() == polygon)

    def test_time_window_created_around_constant_value(self):
        # A time window created around a 'GpmlConstantValue' has the type of the value inside it, as a window
        # read from a file has. So a piecewise aggregation of such windows passes verification, and survives a save.
        with tempfile.TemporaryDirectory() as tmp_dir:
            filename = os.path.join(tmp_dir, 'time_window.gpml')
            with open(filename, 'w') as gpml_file:
                gpml_file.write(self.TIME_WINDOW_GPML)
            feature = next(iter(pygplates.FeatureCollection(filename)))
            polygon = feature.get(pygplates.PropertyName.gpml_boundary).get_time_dependent_value()[0].get_value().get_value()

            window = pygplates.GpmlTimeWindow(pygplates.GpmlConstantValue(polygon.clone()), 100, 0)
            self.assertTrue(window.get_value_type() == pygplates.GpmlTopologicalPolygon)
            self.assertTrue(isinstance(window.get_value(), pygplates.GpmlConstantValue))
            # 'set_value()' compares a wrapped value by the type inside it.
            self.assertRaises(ValueError, window.set_value, pygplates.GpmlConstantValue(pygplates.GpmlPlateId(801)))
            window.set_value(pygplates.GpmlConstantValue(polygon.clone()))

            piecewise_aggregation = pygplates.GpmlPiecewiseAggregation([window])
            self.assertTrue(piecewise_aggregation.get_value_type() == pygplates.GpmlTopologicalPolygon)
            new_feature = pygplates.Feature(pygplates.FeatureType.gpml_topological_closed_plate_boundary)
            # Verifies the property value against the information model (which the wrapper's type failed).
            new_feature.add(pygplates.PropertyName.gpml_boundary, piecewise_aggregation)

            saved_filename = os.path.join(tmp_dir, 'time_window_saved.gpml')
            pygplates.FeatureCollection([new_feature]).write(saved_filename)
            saved_feature = next(iter(pygplates.FeatureCollection(saved_filename)))
            saved_piecewise_aggregation = saved_feature.get(pygplates.PropertyName.gpml_boundary).get_time_dependent_value()
            self.assertTrue(isinstance(saved_piecewise_aggregation, pygplates.GpmlPiecewiseAggregation))
            self.assertTrue(saved_feature.get_topological_geometry() == polygon)


class GpmlTimeSampleCase(unittest.TestCase):
    def setUp(self):
        self.property_value1 = pygplates.GpmlPlateId(701)
        self.time1 = pygplates.GeoTimeInstant(10)
        self.description1 = 'A plate id time sample'
        self.is_enabled1 = False
        self.gpml_time_sample1 = pygplates.GpmlTimeSample(
                self.property_value1, self.time1, self.description1, self.is_enabled1)
        
        self.property_value2 = pygplates.GpmlPlateId(201)
        self.time2 = 20
        self.gpml_time_sample2 = pygplates.GpmlTimeSample(self.property_value2, self.time2)

    def test_get(self):
        self.assertTrue(self.gpml_time_sample1.get_value() == self.property_value1)
        self.assertTrue(self.gpml_time_sample1.get_value_type() == pygplates.GpmlPlateId)
        self.assertTrue(self.gpml_time_sample1.get_time() == self.time1)
        self.assertTrue(self.gpml_time_sample1.get_description() == self.description1)
        self.assertTrue(self.gpml_time_sample1.is_disabled())
        
        self.assertTrue(self.gpml_time_sample2.get_value() == self.property_value2)
        self.assertTrue(self.gpml_time_sample2.get_value_type() == pygplates.GpmlPlateId)
        self.assertTrue(self.gpml_time_sample2.get_time() == self.time2)
        self.assertTrue(self.gpml_time_sample2.get_description() is None)
        self.assertTrue(not self.gpml_time_sample2.is_disabled())

    def test_set(self):
        new_property_value = pygplates.GpmlPlateId(801)
        new_time = pygplates.GeoTimeInstant(30)
        new_description = 'Another plate id time sample'
        self.gpml_time_sample1.set_value(new_property_value)
        self.gpml_time_sample1.set_time(new_time)
        self.gpml_time_sample1.set_description(new_description)
        self.gpml_time_sample1.set_disabled()
        self.assertTrue(self.gpml_time_sample1.get_value() == new_property_value)
        self.assertTrue(self.gpml_time_sample1.get_time() == new_time)
        self.assertTrue(self.gpml_time_sample1.get_description() == new_description)
        self.assertTrue(not self.gpml_time_sample1.is_enabled())
        self.assertTrue(self.gpml_time_sample1.is_disabled())
        self.gpml_time_sample1.set_enabled()
        self.assertTrue(self.gpml_time_sample1.is_enabled())
        self.assertTrue(not self.gpml_time_sample1.is_disabled())
        # The documented keyword works.
        self.gpml_time_sample1.set_enabled(is_enabled=False)
        self.assertTrue(self.gpml_time_sample1.is_disabled())
        self.gpml_time_sample1.set_enabled(is_enabled=True)
        self.assertTrue(self.gpml_time_sample1.is_enabled())
        
        self.gpml_time_sample1.set_description()
        self.assertTrue(self.gpml_time_sample1.get_description() is None)
        new_description2 = 'Yet another plate id time sample'
        self.gpml_time_sample1.set_description(new_description2)
        self.assertTrue(self.gpml_time_sample1.get_description() == new_description2)

    def test_comparison(self):
        self.assertTrue(self.gpml_time_sample1 == self.gpml_time_sample1)
        self.assertTrue(self.gpml_time_sample1 != self.gpml_time_sample2)
        
        self.gpml_time_sample1.set_time(self.gpml_time_sample2.get_time())
        self.gpml_time_sample1.set_description(self.gpml_time_sample2.get_description())
        self.gpml_time_sample1.set_disabled(self.gpml_time_sample2.is_disabled())
        # Different property value instance but same value (plate id).
        self.gpml_time_sample1.get_value().set_plate_id(self.gpml_time_sample2.get_value().get_plate_id())
        self.assertTrue(self.gpml_time_sample1 == self.gpml_time_sample2)
        
        # Same property value instance.
        self.gpml_time_sample1.set_value(self.gpml_time_sample2.get_value())
        self.assertTrue(self.gpml_time_sample1 == self.gpml_time_sample2)
    
    def test_pickle(self):
        self.assertTrue(self.gpml_time_sample1 == pickle.loads(pickle.dumps(self.gpml_time_sample1)))
        self.assertTrue(self.gpml_time_sample2 == pickle.loads(pickle.dumps(self.gpml_time_sample2)))


class GpmlTimeWindowCase(unittest.TestCase):
    def setUp(self):
        self.property_value = pygplates.GpmlPlateId(701)
        self.begin_time = pygplates.GeoTimeInstant(20)
        self.end_time = 10
        self.gpml_time_window = pygplates.GpmlTimeWindow(
                self.property_value, self.begin_time, self.end_time)

    def test_get(self):
        self.assertTrue(self.gpml_time_window.get_value() == self.property_value)
        self.assertTrue(self.gpml_time_window.get_value_type() == pygplates.GpmlPlateId)
        self.assertTrue(self.gpml_time_window.get_begin_time() == self.begin_time)
        self.assertTrue(self.gpml_time_window.get_end_time() == self.end_time)

    def test_set(self):
        # Violate the begin/end time class invariant.
        self.assertRaises(pygplates.GmlTimePeriodBeginTimeLaterThanEndTimeError,
                pygplates.GpmlTimeWindow, self.property_value, 1.0, 2.0)
        self.assertRaises(pygplates.GmlTimePeriodBeginTimeLaterThanEndTimeError,
                self.gpml_time_window.set_begin_time, 1.0)
        self.assertRaises(pygplates.GmlTimePeriodBeginTimeLaterThanEndTimeError,
                self.gpml_time_window.set_end_time, 30)

        new_property_value = pygplates.GpmlPlateId(801)
        new_begin_time = pygplates.GeoTimeInstant(40)
        new_end_time = pygplates.GeoTimeInstant(30)
        self.gpml_time_window.set_value(new_property_value)
        self.gpml_time_window.set_begin_time(new_begin_time)
        self.gpml_time_window.set_end_time(new_end_time)
        self.assertTrue(self.gpml_time_window.get_value() == new_property_value)
        self.assertTrue(self.gpml_time_window.get_begin_time() == new_begin_time)
        self.assertTrue(self.gpml_time_window.get_end_time() == new_end_time)

    def test_comparison(self):
        self.assertTrue(self.gpml_time_window == self.gpml_time_window)
        
        self.gpml_time_window2 = pygplates.GpmlTimeWindow(
                pygplates.GpmlPlateId(201), pygplates.GeoTimeInstant(40), pygplates.GeoTimeInstant(30))
        self.assertTrue(self.gpml_time_window != self.gpml_time_window2)
        
        self.gpml_time_window.set_begin_time(self.gpml_time_window2.get_begin_time())
        self.gpml_time_window.set_end_time(self.gpml_time_window2.get_end_time())
        # Different property value instance but same value (plate id).
        self.gpml_time_window.get_value().set_plate_id(self.gpml_time_window2.get_value().get_plate_id())
        self.assertTrue(self.gpml_time_window == self.gpml_time_window2)
        
        # Same property value instance.
        self.gpml_time_window.set_value(self.gpml_time_window2.get_value())
        self.assertTrue(self.gpml_time_window == self.gpml_time_window2)
    
    def test_pickle(self):
        self.assertTrue(self.gpml_time_window == pickle.loads(pickle.dumps(self.gpml_time_window)))


class GpmlTopologicalSectionCase(unittest.TestCase):
    def setUp(self):
        self.line_property_delegate = pygplates.GpmlPropertyDelegate(
                pygplates.FeatureId.create_unique_id(),
                pygplates.PropertyName.gpml_center_line_of,
                pygplates.GmlLineString)
        self.topological_line_section = pygplates.GpmlTopologicalLineSection(
                self.line_property_delegate,
                True)
        
        self.point_property_delegate = pygplates.GpmlPropertyDelegate(
                pygplates.FeatureId.create_unique_id(),
                pygplates.PropertyName.gpml_position,
                pygplates.GmlPoint)
        self.topological_point_section = pygplates.GpmlTopologicalPoint(self.point_property_delegate)

    def test_create(self):
        # Create a topological section that references a line.
        referenced_line_feature = pygplates.Feature.create_reconstructable_feature(
                pygplates.FeatureType.gpml_subduction_zone,
                pygplates.PolylineOnSphere([(0, 20), (10, 20)]))
        boundary_section = pygplates.GpmlTopologicalSection.create(
            referenced_line_feature, reverse_order=True, topological_geometry_type=pygplates.GpmlTopologicalPolygon)
        self.assertTrue(isinstance(boundary_section, pygplates.GpmlTopologicalLineSection))
        self.assertTrue(boundary_section.get_property_delegate().get_feature_id() == referenced_line_feature.get_feature_id())
        self.assertTrue(boundary_section.get_property_delegate().get_property_name() == pygplates.PropertyName.gpml_center_line_of)
        self.assertTrue(boundary_section.get_property_delegate().get_property_type() == pygplates.GmlLineString)
        self.assertTrue(boundary_section.get_reverse_orientation() == True)
        
        # Create a topological section that references a point.
        referenced_point_feature = pygplates.Feature.create_reconstructable_feature(
            pygplates.FeatureType.gpml_unclassified_feature,
            pygplates.PointOnSphere(10, 10))
        line_section = pygplates.GpmlTopologicalSection.create(
            referenced_point_feature, topological_geometry_type=pygplates.GpmlTopologicalLine)
        self.assertTrue(isinstance(line_section, pygplates.GpmlTopologicalPoint))
        self.assertTrue(line_section.get_property_delegate().get_feature_id() == referenced_point_feature.get_feature_id())
        self.assertTrue(line_section.get_property_delegate().get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
        self.assertTrue(line_section.get_property_delegate().get_property_type() == pygplates.GmlPoint)
        self.assertTrue(line_section.get_reverse_orientation() == False)
        self.assertRaises(ValueError,
            pygplates.GpmlTopologicalSection.create, referenced_point_feature, topological_geometry_type=pygplates.GmlLineString)
        
        # Cannot reference a multipoint geometry.
        referenced_multipoint_feature = pygplates.Feature(pygplates.FeatureType.gpml_unclassified_feature)
        referenced_multipoint_feature.set_geometry(pygplates.MultiPointOnSphere([(10, 10)]))
        self.assertFalse(pygplates.GpmlTopologicalSection.create(
            referenced_multipoint_feature, topological_geometry_type=pygplates.GpmlTopologicalLine))
        
        # Create a topological section that references a topological line.
        topological_line = pygplates.GpmlTopologicalLine([line_section])
        referenced_topological_line_feature = pygplates.Feature.create_topological_feature(
                pygplates.FeatureType.gpml_subduction_zone,
                topological_line)
        another_boundary_section = pygplates.GpmlTopologicalSection.create(
            referenced_topological_line_feature, reverse_order=True, topological_geometry_type=pygplates.GpmlTopologicalPolygon)
        self.assertTrue(isinstance(another_boundary_section, pygplates.GpmlTopologicalLineSection))
        self.assertTrue(another_boundary_section.get_property_delegate().get_feature_id() == referenced_topological_line_feature.get_feature_id())
        self.assertTrue(another_boundary_section.get_property_delegate().get_property_name() == pygplates.PropertyName.gpml_center_line_of)
        self.assertTrue(another_boundary_section.get_property_delegate().get_property_type() == pygplates.GpmlTopologicalLine)
        self.assertTrue(another_boundary_section.get_reverse_orientation() == True)

        # Create a topological section that references a polygon (it's a line section).
        referenced_polygon_feature = pygplates.Feature.create_reconstructable_feature(
            pygplates.FeatureType.gpml_unclassified_feature,
            pygplates.PolygonOnSphere([(0, 0), (10, 10), (20, 20)]))
        polygon_boundary_section = pygplates.GpmlTopologicalSection.create(
            referenced_polygon_feature, reverse_order=True, topological_geometry_type=pygplates.GpmlTopologicalPolygon)
        self.assertTrue(isinstance(polygon_boundary_section, pygplates.GpmlTopologicalLineSection))
        self.assertTrue(polygon_boundary_section.get_property_delegate().get_feature_id() == referenced_polygon_feature.get_feature_id())
        self.assertTrue(polygon_boundary_section.get_property_delegate().get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
        # The property type is 'gml:LinearRing' (as GPlates uses) but there's no Python equivalent for that (like there is for 'gml:Polygon').
        self.assertTrue(polygon_boundary_section.get_property_delegate().get_property_type() is None)
        self.assertTrue(polygon_boundary_section.get_reverse_orientation() == True)

        # A feature with two geometries under the same property name.
        referenced_two_lines_feature = pygplates.Feature(pygplates.FeatureType.gpml_unclassified_feature)
        referenced_two_lines_feature.set_geometry([
            pygplates.PolylineOnSphere([(0, 20), (10, 20)]),
            pygplates.PolylineOnSphere([(0, 30), (10, 30)])])
        # By default there must be exactly one.
        self.assertFalse(pygplates.GpmlTopologicalSection.create(referenced_two_lines_feature))
        self.assertFalse(pygplates.GpmlTopologicalSection.create(
            referenced_two_lines_feature, property_return=pygplates.PropertyReturn.exactly_one))
        # But the first one found can be asked for.
        two_lines_section = pygplates.GpmlTopologicalSection.create(
            referenced_two_lines_feature, property_return=pygplates.PropertyReturn.first)
        self.assertTrue(isinstance(two_lines_section, pygplates.GpmlTopologicalLineSection))
        self.assertTrue(two_lines_section.get_property_delegate().get_feature_id() == referenced_two_lines_feature.get_feature_id())
        self.assertTrue(two_lines_section.get_property_delegate().get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
        self.assertTrue(two_lines_section.get_property_delegate().get_property_type() == pygplates.GmlLineString)
        # A section cannot distinguish geometries with the same property name, so 'all' is not supported.
        self.assertRaises(ValueError,
            pygplates.GpmlTopologicalSection.create, referenced_two_lines_feature, property_return=pygplates.PropertyReturn.all)

        # A feature with two topological lines under the same property name.
        referenced_two_topological_lines_feature = pygplates.Feature(pygplates.FeatureType.gpml_subduction_zone)
        referenced_two_topological_lines_feature.set_topological_geometry([topological_line, topological_line])
        self.assertFalse(pygplates.GpmlTopologicalSection.create(
            referenced_two_topological_lines_feature, topological_geometry_type=pygplates.GpmlTopologicalPolygon))
        two_topological_lines_section = pygplates.GpmlTopologicalSection.create(
            referenced_two_topological_lines_feature,
            topological_geometry_type=pygplates.GpmlTopologicalPolygon,
            property_return=pygplates.PropertyReturn.first)
        self.assertTrue(isinstance(two_topological_lines_section, pygplates.GpmlTopologicalLineSection))
        self.assertTrue(two_topological_lines_section.get_property_delegate().get_property_type() == pygplates.GpmlTopologicalLine)

        # A feature type that's not in the information model has no default geometry property name,
        # so (without a geometry property name) there is nothing to reference, even though it has a geometry.
        unknown_type_feature = pygplates.Feature(
            pygplates.FeatureType.create_gpml('NotAFeatureType'),
            verify_information_model=pygplates.VerifyInformationModel.no)
        unknown_type_feature.add(
            pygplates.PropertyName.create_gpml('notAGeometryProperty'),
            pygplates.GmlLineString(pygplates.PolylineOnSphere([(0, 20), (10, 20)])),
            verify_information_model=pygplates.VerifyInformationModel.no)
        self.assertTrue(unknown_type_feature.get_geometry() is not None)
        self.assertTrue(pygplates.GpmlTopologicalSection.create(unknown_type_feature) is None)
        self.assertTrue(pygplates.GpmlTopologicalSection.create_network_interior(unknown_type_feature) is None)
        # ...but it can be referenced by its geometry property name.
        self.assertTrue(isinstance(
            pygplates.GpmlTopologicalSection.create(
                unknown_type_feature, pygplates.PropertyName.create_gpml('notAGeometryProperty')),
            pygplates.GpmlTopologicalLineSection))

        # Create a topological network interior that references a point.
        network_point_interior = pygplates.GpmlTopologicalSection.create_network_interior(referenced_point_feature)
        self.assertTrue(isinstance(network_point_interior, pygplates.GpmlPropertyDelegate))
        self.assertTrue(network_point_interior.get_feature_id() == referenced_point_feature.get_feature_id())
        self.assertTrue(network_point_interior.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
        self.assertTrue(network_point_interior.get_property_type() == pygplates.GmlPoint)
        
        # Create a topological network interior that references a polygon.
        network_polygon_interior = pygplates.GpmlTopologicalSection.create_network_interior(referenced_polygon_feature)
        self.assertTrue(isinstance(network_polygon_interior, pygplates.GpmlPropertyDelegate))
        self.assertTrue(network_polygon_interior.get_feature_id() == referenced_polygon_feature.get_feature_id())
        self.assertTrue(network_polygon_interior.get_property_name() == pygplates.PropertyName.gpml_unclassified_geometry)
        # The property type is actually 'gml:LinearRing' but we don't have a Python equivalent for that (like we do 'gml:Polygon').
        self.assertTrue(network_polygon_interior.get_property_type() is None)
        
        # Create a topological network interior that references a topological line.
        network_topological_line_interior = pygplates.GpmlTopologicalSection.create_network_interior(referenced_topological_line_feature)
        self.assertTrue(isinstance(network_topological_line_interior, pygplates.GpmlPropertyDelegate))
        self.assertTrue(network_topological_line_interior.get_feature_id() == referenced_topological_line_feature.get_feature_id())
        self.assertTrue(network_topological_line_interior.get_property_name() == pygplates.PropertyName.gpml_center_line_of)
        self.assertTrue(network_topological_line_interior.get_property_type() == pygplates.GpmlTopologicalLine)

        # Network interiors from a feature with two geometries under the same property name.
        self.assertFalse(pygplates.GpmlTopologicalSection.create_network_interior(referenced_two_lines_feature))
        network_two_lines_interior = pygplates.GpmlTopologicalSection.create_network_interior(
            referenced_two_lines_feature, property_return=pygplates.PropertyReturn.first)
        self.assertTrue(isinstance(network_two_lines_interior, pygplates.GpmlPropertyDelegate))
        self.assertTrue(network_two_lines_interior.get_feature_id() == referenced_two_lines_feature.get_feature_id())
        self.assertTrue(network_two_lines_interior.get_property_type() == pygplates.GmlLineString)
        self.assertRaises(ValueError,
            pygplates.GpmlTopologicalSection.create_network_interior, referenced_two_lines_feature,
            property_return=pygplates.PropertyReturn.all)
        self.assertFalse(pygplates.GpmlTopologicalSection.create_network_interior(referenced_two_topological_lines_feature))
        self.assertTrue(pygplates.GpmlTopologicalSection.create_network_interior(
            referenced_two_topological_lines_feature, property_return=pygplates.PropertyReturn.first))

    def test_get(self):
        self.assertTrue(self.topological_line_section.get_property_delegate() == self.line_property_delegate)
        self.assertTrue(self.topological_line_section.get_reverse_orientation() == True)
        
        self.assertTrue(self.topological_point_section.get_property_delegate() == self.point_property_delegate)
        self.assertTrue(self.topological_point_section.get_reverse_orientation() == False)

    def test_set(self):
        self.topological_line_section.set_reverse_orientation(False)
        self.assertTrue(self.topological_line_section.get_reverse_orientation() == False)
        new_line_property_delegate = pygplates.GpmlPropertyDelegate(
                pygplates.FeatureId.create_unique_id(),
                pygplates.PropertyName.gpml_unclassified_geometry,
                pygplates.GmlLineString)
        self.topological_line_section.set_property_delegate(new_line_property_delegate)
        self.assertTrue(self.topological_line_section.get_property_delegate() == new_line_property_delegate)
        
        new_point_property_delegate = pygplates.GpmlPropertyDelegate(
                pygplates.FeatureId.create_unique_id(),
                pygplates.PropertyName.gpml_unclassified_geometry,
                pygplates.GmlPoint)
        self.topological_point_section.set_property_delegate(new_point_property_delegate)
        self.assertTrue(self.topological_point_section.get_property_delegate() == new_point_property_delegate)
    
    def test_pickle(self):
        self.assertTrue(self.topological_point_section == pickle.loads(pickle.dumps(self.topological_point_section)))
        self.assertTrue(self.topological_line_section == pickle.loads(pickle.dumps(self.topological_line_section)))


class GpmlTopologicalGeometryCase(unittest.TestCase):
    def setUp(self):
        # Topological line.
        self.line_topological_sections = [
            pygplates.GpmlTopologicalPoint(
                pygplates.GpmlPropertyDelegate(
                    pygplates.FeatureId.create_unique_id(),
                    pygplates.PropertyName.gpml_position,
                    pygplates.GmlPoint)),
            pygplates.GpmlTopologicalPoint(
                pygplates.GpmlPropertyDelegate(
                    pygplates.FeatureId.create_unique_id(),
                    pygplates.PropertyName.gpml_unclassified_geometry,
                    pygplates.GmlPoint))]
        self.topological_line = pygplates.GpmlTopologicalLine(self.line_topological_sections)
        
        # Topological polygon.
        self.polygon_topological_sections = [
            pygplates.GpmlTopologicalLineSection(
                pygplates.GpmlPropertyDelegate(
                    pygplates.FeatureId.create_unique_id(),
                    pygplates.PropertyName.gpml_center_line_of,
                    pygplates.GmlLineString),
                False),
            pygplates.GpmlTopologicalLineSection(
                pygplates.GpmlPropertyDelegate(
                    pygplates.FeatureId.create_unique_id(),
                    pygplates.PropertyName.gpml_unclassified_geometry,
                    pygplates.GmlLineString),
                True)]
        self.topological_polygon = pygplates.GpmlTopologicalPolygon(self.polygon_topological_sections)
        
        # Topological network.
        self.network_boundary_sections = [
            pygplates.GpmlTopologicalLineSection(
                pygplates.GpmlPropertyDelegate(
                    pygplates.FeatureId.create_unique_id(),
                    pygplates.PropertyName.gpml_center_line_of,
                    pygplates.GmlLineString),
                False),
            pygplates.GpmlTopologicalLineSection(
                pygplates.GpmlPropertyDelegate(
                    pygplates.FeatureId.create_unique_id(),
                    pygplates.PropertyName.gpml_unclassified_geometry,
                    pygplates.GmlLineString),
                False)]
        self.network_interiors = [
            pygplates.GpmlPropertyDelegate(
                pygplates.FeatureId.create_unique_id(),
                pygplates.PropertyName.gpml_unclassified_geometry,
                pygplates.GmlPoint),
            pygplates.GpmlPropertyDelegate(
                pygplates.FeatureId.create_unique_id(),
                pygplates.PropertyName.gpml_unclassified_geometry,
                pygplates.GmlPoint)]
        self.topological_network = pygplates.GpmlTopologicalNetwork(
            self.network_boundary_sections,
            self.network_interiors)

    def test_get(self):
        self.assertTrue(list(self.topological_line.get_sections()) == self.line_topological_sections)
        self.assertTrue(list(self.topological_polygon.get_exterior_sections()) == self.polygon_topological_sections)
        self.assertTrue(list(self.topological_network.get_boundary_sections()) == self.network_boundary_sections)
        self.assertTrue(list(self.topological_network.get_interiors()) == self.network_interiors)

    def test_set(self):
        new_line_topological_section = pygplates.GpmlTopologicalLineSection(
            pygplates.GpmlPropertyDelegate(
                pygplates.FeatureId.create_unique_id(),
                pygplates.PropertyName.gpml_position,
                pygplates.GmlPoint),
            False)
        self.topological_line.get_sections().append(new_line_topological_section)
        self.assertTrue(self.topological_line.get_sections()[-1] == new_line_topological_section)
        
        new_polygon_topological_section = pygplates.GpmlTopologicalLineSection(
            pygplates.GpmlPropertyDelegate(
                pygplates.FeatureId.create_unique_id(),
                pygplates.PropertyName.gpml_center_line_of,
                pygplates.GmlLineString),
            True)
        self.topological_polygon.get_exterior_sections().insert(1, new_polygon_topological_section)
        self.assertTrue(self.topological_polygon.get_exterior_sections()[1] == new_polygon_topological_section)
        
        new_network_boundary_section = pygplates.GpmlTopologicalLineSection(
            pygplates.GpmlPropertyDelegate(
                pygplates.FeatureId.create_unique_id(),
                pygplates.PropertyName.gpml_center_line_of,
                pygplates.GmlLineString),
            False)
        self.topological_network.get_boundary_sections().insert(1, new_network_boundary_section)
        self.topological_network.get_boundary_sections().pop(0)
        self.assertTrue(self.topological_network.get_boundary_sections()[0] == new_network_boundary_section)
        self.assertTrue(len(self.topological_network.get_boundary_sections()) == 2)
        new_network_interior = pygplates.GpmlPropertyDelegate(
            pygplates.FeatureId.create_unique_id(),
            pygplates.PropertyName.gpml_unclassified_geometry,
            pygplates.GmlPoint)
        del self.topological_network.get_interiors()[-1]
        self.topological_network.get_interiors().insert(0, new_network_interior)
        self.assertTrue(self.topological_network.get_interiors()[0] == new_network_interior)
        self.assertTrue(len(self.topological_network.get_interiors()) == 2)
        
        # Should be able to create a network without interiors.
        topological_network_with_no_interiors = pygplates.GpmlTopologicalNetwork(self.network_boundary_sections)
        self.assertTrue(list(topological_network_with_no_interiors.get_boundary_sections()) == self.network_boundary_sections)
        self.assertFalse(topological_network_with_no_interiors.get_interiors())
    
    def test_pickle(self):
        self.assertTrue(self.topological_line == pickle.loads(pickle.dumps(self.topological_line)))
        self.assertTrue(self.topological_polygon == pickle.loads(pickle.dumps(self.topological_polygon)))
        self.assertTrue(self.topological_network == pickle.loads(pickle.dumps(self.topological_network)))
        # Pickle 'GpmlTopologicalSectionList'.
        self.assertTrue(self.topological_line.get_sections() == pickle.loads(pickle.dumps(self.topological_line.get_sections())))
        self.assertTrue(self.topological_polygon.get_exterior_sections() == pickle.loads(pickle.dumps(self.topological_polygon.get_exterior_sections())))
        self.assertTrue(self.topological_network.get_boundary_sections() == pickle.loads(pickle.dumps(self.topological_network.get_boundary_sections())))
        # Pickle 'GpmlPropertyDelegateList'.
        self.assertTrue(self.topological_network.get_interiors() == pickle.loads(pickle.dumps(self.topological_network.get_interiors())))


class XsBooleanCase(unittest.TestCase):
    def setUp(self):
        self.boolean = True
        self.xs_boolean = pygplates.XsBoolean(self.boolean)

    def test_get(self):
        self.assertTrue(self.xs_boolean.get_boolean() == self.boolean)

    def test_set(self):
        new_boolean = False
        self.xs_boolean.set_boolean(new_boolean)
        self.assertTrue(self.xs_boolean.get_boolean() == new_boolean)
    
    def test_pickle(self):
        self.assertTrue(self.xs_boolean == pickle.loads(pickle.dumps(self.xs_boolean)))


class XsDoubleCase(unittest.TestCase):
    def setUp(self):
        self.double = 10.5
        self.xs_double = pygplates.XsDouble(self.double)

    def test_get(self):
        self.assertTrue(self.xs_double.get_double() == self.double)

    def test_set(self):
        new_double = -100.2
        self.xs_double.set_double(new_double)
        self.assertTrue(self.xs_double.get_double() == new_double)
    
    def test_pickle(self):
        self.assertTrue(self.xs_double == pickle.loads(pickle.dumps(self.xs_double)))


class XsIntegerCase(unittest.TestCase):
    def setUp(self):
        self.integer = 10
        self.xs_integer = pygplates.XsInteger(self.integer)

    def test_get(self):
        self.assertTrue(self.xs_integer.get_integer() == self.integer)

    def test_set(self):
        new_integer = -100
        self.xs_integer.set_integer(new_integer)
        self.assertTrue(self.xs_integer.get_integer() == new_integer)
    
    def test_pickle(self):
        self.assertTrue(self.xs_integer == pickle.loads(pickle.dumps(self.xs_integer)))


class XsStringCase(unittest.TestCase):
    def setUp(self):
        self.string = 'test-string'
        self.xs_string = pygplates.XsString(self.string)

    def test_get(self):
        self.assertTrue(self.xs_string.get_string() == self.string)

    def test_set(self):
        new_string = 'another-string-for-testing'
        self.xs_string.set_string(new_string)
        self.assertTrue(self.xs_string.get_string() == new_string)
    
    def test_pickle(self):
        self.assertTrue(self.xs_string == pickle.loads(pickle.dumps(self.xs_string)))


def suite():
    suite = unittest.TestSuite()
    
    # Add test cases from this module.
    test_cases = [
            PropertyValueCase,
            EnumerationCase,
            GeoTimeInstantCase,
            IteratorCase,
            SetValueTypeCase,
            GmlDataBlockCase,
            GmlLineStringCase,
            GmlMultiPointCase,
            GmlOrientableCurveCase,
            GmlPointCase,
            GmlPolygonCase,
            GmlTimeInstantCase,
            GmlTimePeriodCase,
            GpmlArrayCase,
            GpmlConstantValueCase,
            GpmlFiniteRotationCase,
            # Not including interpolation function since it is not really used (yet) in GPlates and hence
            # is just extra baggage for the python API user (we can add it later though)...
            #GpmlFiniteRotationSlerpCase,
            
            GpmlIrregularSamplingCase,
            GpmlKeyValueDictionaryCase,
            GpmlOldPlatesHeaderCase,
            GpmlPiecewiseAggregationCase,
            GpmlPlateIdCase,
            GpmlPolarityChronIdCase,
            GpmlPropertyDelegateCase,
            GpmlTimeSampleCase,
            GpmlTimeWindowCase,
            GpmlTopologicalSectionCase,
            GpmlTopologicalGeometryCase,
            XsBooleanCase,
            XsDoubleCase,
            XsIntegerCase,
            XsStringCase
        ]

    for test_case in test_cases:
        suite.addTest(unittest.defaultTestLoader.loadTestsFromTestCase(test_case))
    
    return suite
