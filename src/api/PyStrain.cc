/**
 * Copyright (C) 2024 The University of Sydney, Australia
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

#include "PythonConverterUtils.h"
#include "PythonHashDefVisitor.h"
#include "PythonPickle.h"

#include "app-logic/DeformationStrain.h"
#include "app-logic/DeformationStrainRate.h"

#include "maths/MathsUtils.h"

#include "global/python.h"


namespace bp = boost::python;


namespace GPlatesApi
{
	// Zero strain rate.
	const GPlatesAppLogic::DeformationStrainRate zero_strain_rate;

	bp::tuple
	strain_rate_get_rate_of_deformation(
			const GPlatesAppLogic::DeformationStrainRate &strain_rate)
	{
		const GPlatesAppLogic::DeformationStrainRate::RateOfDeformation &rate_of_deformation =
				strain_rate.get_rate_of_deformation();

		return bp::make_tuple(
				rate_of_deformation.theta_theta,
				rate_of_deformation.theta_phi,
				rate_of_deformation.phi_theta,
				rate_of_deformation.phi_phi);
	}

	bp::tuple
	strain_rate_get_velocity_spatial_gradient(
			const GPlatesAppLogic::DeformationStrainRate &strain_rate)
	{
		const GPlatesAppLogic::DeformationStrainRate::VelocitySpatialGradient &velocity_spatial_gradient =
				strain_rate.get_velocity_spatial_gradient();

		return bp::make_tuple(
				velocity_spatial_gradient.theta_theta,
				velocity_spatial_gradient.theta_phi,
				velocity_spatial_gradient.phi_theta,
				velocity_spatial_gradient.phi_phi);
	}


	/**
	 * How to define a principal angle relative to the local spherical polar coordinate system.
	 */
	enum class PrincipalAngleType
	{
		//! -180 to +180 degrees anti-clockwise from North; 0 is South.
		MAJOR_SOUTH,

		//! -180 to +180 degrees anti-clockwise from West; 0 is East.
		MAJOR_EAST,

		//! 0 to 360 degrees clockwise from North; 0 is North.
		MAJOR_AZIMUTH
	};

	const GPlatesAppLogic::DeformationStrain identity_strain;

	/**
	 * This is called directly from Python via 'Strain.__init__()'.
	 */
	boost::shared_ptr<GPlatesAppLogic::DeformationStrain>
	strain_create(
			const double &deformation_gradient_theta_theta,
			const double &deformation_gradient_theta_phi,
			const double &deformation_gradient_phi_theta,
			const double &deformation_gradient_phi_phi)
	{
		// det(F) is the ratio of deformed to original area, so it's always positive physically.
		// Note: '!(x > 0)' also rejects NaN.
		const double deformation_gradient_determinant =
				deformation_gradient_theta_theta * deformation_gradient_phi_phi -
					deformation_gradient_theta_phi * deformation_gradient_phi_theta;
		if (!(deformation_gradient_determinant > 0))
		{
			PyErr_SetString(PyExc_ValueError,
					"The determinant of the deformation gradient (the ratio of deformed to original area) must be positive");
			bp::throw_error_already_set();
		}

		return boost::shared_ptr<GPlatesAppLogic::DeformationStrain>(
				new GPlatesAppLogic::DeformationStrain(
						deformation_gradient_theta_theta,
						deformation_gradient_theta_phi,
						deformation_gradient_phi_theta,
						deformation_gradient_phi_phi));
	}

	bp::tuple
	strain_get_principal_strain(
			const GPlatesAppLogic::DeformationStrain &strain,
			PrincipalAngleType principal_angle_type)
	{
		const GPlatesAppLogic::DeformationStrain::StrainPrincipal &strain_principal =
				strain.get_strain_principal();

		double major_principal_angle;
		switch (principal_angle_type)
		{
		case PrincipalAngleType::MAJOR_SOUTH:
			// Angle remains unchanged.
			major_principal_angle = strain_principal.angle;
			break;
		case PrincipalAngleType::MAJOR_EAST:
			// Convert angle such that -pi to +pi radians is counter-clockwise from West and 0 is East.
			major_principal_angle = strain_principal.angle - GPlatesMaths::HALF_PI;
			// Make sure in range [-pi, pi].
			if (major_principal_angle > GPlatesMaths::PI)
			{
				major_principal_angle -= 2 * GPlatesMaths::PI;
			}
			else if (major_principal_angle < -GPlatesMaths::PI)
			{
				major_principal_angle += 2 * GPlatesMaths::PI;
			}
			break;
		case PrincipalAngleType::MAJOR_AZIMUTH:
			// Convert angle such that 0 to 2pi radians clockwise from North and 0 is North.
			major_principal_angle = GPlatesMaths::PI - strain_principal.angle;
			// Make sure in range [0, 2pi].
			if (major_principal_angle > 2 * GPlatesMaths::PI)
			{
				major_principal_angle -= 2 * GPlatesMaths::PI;
			}
			else if (major_principal_angle < 0.0)
			{
				major_principal_angle += 2 * GPlatesMaths::PI;
			}
			break;
		}

		return bp::make_tuple(
				strain_principal.principal1,
				strain_principal.principal2,
				major_principal_angle);
	}

	bp::tuple
	strain_get_deformation_gradient(
			const GPlatesAppLogic::DeformationStrain &strain)
	{
		const GPlatesAppLogic::DeformationStrain::DeformationGradient &deformation_gradient =
				strain.get_deformation_gradient();

		return bp::make_tuple(
				deformation_gradient.theta_theta,
				deformation_gradient.theta_phi,
				deformation_gradient.phi_theta,
				deformation_gradient.phi_phi);
	}
}


void
export_strain()
{
	// An enumeration for the type of principal angle.
	bp::enum_<GPlatesApi::PrincipalAngleType>(
			"PrincipalAngleType",
			"How the angle of the major principal axis returned by :meth:`Strain.get_principal_strain` is measured.\n"
			"\n"
			"  ================================ ==============\n"
			"  Value                            Description\n"
			"  ================================ ==============\n"
			"  PrincipalAngleType.major_south   The major principal axis points South when the angle is zero. The angle ranges from :math:`0` to\n"
			"                                   :math:`\\pi` radians **anti**-clockwise (observed from above the globe).\n"
			"  PrincipalAngleType.major_east    The major principal axis points East when the angle is zero. The angle ranges from\n"
			"                                   :math:`-\\frac{\\pi}{2}` to :math:`\\frac{\\pi}{2}` radians **anti**-clockwise (observed from above\n"
			"                                   the globe). This is equivalent to *MajorAngle* in the GPlates deformation export.\n"
			"  PrincipalAngleType.major_azimuth The major principal axis points North when the angle is zero. The angle ranges from :math:`0` to\n"
			"                                   :math:`\\pi` radians **clockwise** (observed from above the globe). This is equivalent to\n"
			"                                   *MajorAzimuth* in the GPlates deformation export.\n"
			"  ================================ ==============\n"
			"\n"
			"  Each range is half a turn, since the two ends of an axis are :math:`\\pi` radians apart. Where the strain is the same in all\n"
			"  directions, such as for :attr:`Strain.identity`, the angle is that of an axis pointing South.\n"
			"\n"
			"  .. note:: Regardless of the value, the direction of the *minimum* principal axis is always an **anti-clockwise** rotation of\n"
			"     :math:`\\frac{\\pi}{2}` radians (90 degrees) of the *major* principal axis (observed from above the globe).\n"
			"\n"
			"  .. seealso:: :ref:`pygplates_primer_reading_a_strain` in the *Primer* documentation.\n")
			.value("major_south", GPlatesApi::PrincipalAngleType::MAJOR_SOUTH)
			.value("major_east", GPlatesApi::PrincipalAngleType::MAJOR_EAST)
			.value("major_azimuth", GPlatesApi::PrincipalAngleType::MAJOR_AZIMUTH);

	// Enable boost::optional<GPlatesApi::PrincipalAngleType> to be passed to and from python.
	GPlatesApi::PythonConverterUtils::register_optional_conversion<GPlatesApi::PrincipalAngleType>();


	//
	// StrainRate - docstrings in reStructuredText (see http://sphinx-doc.org/rest.html).
	//
	bp::class_<GPlatesAppLogic::DeformationStrainRate>(
					"StrainRate",
					"The strain rate at a particular location (parcel of crust) represents the rate at which deformation occurs at that parcel of\n"
					"crust.\n"
					"\n"
					"The strain rate is stored as the spatial gradients of velocity :math:`\\boldsymbol L` (in units of :math:`second^{-1}`), in\n"
					"spherical polar coordinates with the radial dimension ignored. Its elements are in the local South-East coordinate system at\n"
					"the location (:math:`\\theta` is co-latitude and :math:`\\phi` is longitude). It can be returned as :math:`\\boldsymbol L`\n"
					"(:meth:`get_velocity_spatial_gradient`), as the rate-of-deformation tensor :math:`\\boldsymbol D` that is the symmetric part\n"
					"of :math:`\\boldsymbol L` (:meth:`get_rate_of_deformation`), or as a single number that does not depend on the direction of\n"
					"the coordinate axes (:meth:`get_dilatation_rate`, :meth:`get_total_strain_rate` and :meth:`get_strain_rate_style`).\n"
					"\n"
					"The strain rate is zero at a location inside a rigid plate.\n"
					"\n"
					".. seealso:: :ref:`pygplates_primer_strain` in the *Primer* documentation, which includes\n"
					"   :ref:`the mathematics of strain rate<pygplates_primer_strain_rate_mathematics>`.\n"
					"\n"
					"Strain rates are equality (``==``, ``!=``) comparable (but not hashable - cannot be used as a key in a ``dict``).\n"
					"\n"
					"The zero strain rate is available as a class attribute, :attr:`zero`.\n"
					"\n"
					"A *StrainRate* can also be `pickled <https://docs.python.org/3/library/pickle.html>`_.\n"
					"\n"
					".. versionadded:: 0.46\n",
					bp::init<>(
							// General overloaded signature (must be in first overloaded 'def' - used by Sphinx)...
							"__init__(...)\n"
							"A *StrainRate* object can be constructed in more than one way...\n"
							"\n"
							// Specific overload signature...
							"__init__()\n"
							"  Construct a zero strain rate (non-deforming).\n"
							"\n"
							"  ::\n"
							"\n"
							"    zero_strain_rate = pygplates.StrainRate()\n"
							"\n"
							"  .. note:: Alternatively you can use ``zero_strain_rate = pygplates.StrainRate.zero``.\n"))
		.def(bp::init<double,double,double,double>(
				(bp::arg("velocity_gradient_theta_theta"), bp::arg("velocity_gradient_theta_phi"), bp::arg("velocity_gradient_phi_theta"), bp::arg("velocity_gradient_phi_phi")),
				// Specific overload signature...
				"__init__(velocity_gradient_theta_theta, velocity_gradient_theta_phi, velocity_gradient_phi_theta, velocity_gradient_phi_phi)\n"
				"  Create from the spatial gradients of velocity :math:`\\boldsymbol L` (in units of :math:`second^{-1}`) in spherical polar\n"
				"  coordinates (ignoring radial dimension).\n"
				"\n"
				"  .. math::\n"
				"\n"
				"     \\boldsymbol L = \\begin{bmatrix} L_{\\theta\\theta} & L_{\\theta\\phi} \\\\ L_{\\phi\\theta} & L_{\\phi\\phi} \\end{bmatrix}\n"
				"\n"
				"  :param velocity_gradient_theta_theta: :math:`L_{\\theta\\theta}`\n"
				"  :type velocity_gradient_theta_theta: float\n"
				"  :param velocity_gradient_theta_phi: :math:`L_{\\theta\\phi}`\n"
				"  :type velocity_gradient_theta_phi: float\n"
				"  :param velocity_gradient_phi_theta: :math:`L_{\\phi\\theta}`\n"
				"  :type velocity_gradient_phi_theta: float\n"
				"  :param velocity_gradient_phi_phi: :math:`L_{\\phi\\phi}`\n"
				"  :type velocity_gradient_phi_phi: float\n"
				"\n"
				"  .. seealso:: :meth:`get_velocity_spatial_gradient` for the spatial gradients of velocity in spherical polar coordinates\n"))
		// Pickle support...
		//
		// Note: This adds an __init__ method accepting a single argument (of type 'bytes') that supports pickling.
		//       So we define this *after* (higher priority) the other __init__ methods in case one of them accepts a single argument
		//       of type bp::object (which, being more general, would otherwise obscure the __init__ that supports pickling).
		.def(GPlatesApi::PythonPickle::PickleDefVisitor<boost::shared_ptr<GPlatesAppLogic::DeformationStrainRate>>())
		// Boost.Python can't document this (see *Class attributes* in docs/pygplates/README.md).
		// Static property 'pygplates.StrainRate.zero'...
		.def_readonly("zero", GPlatesApi::zero_strain_rate)
		.def("get_dilatation_rate",
				&GPlatesAppLogic::DeformationStrainRate::get_strain_rate_dilatation,
				"get_dilatation_rate()\n"
				"  Return the rate of change of crustal area per unit area (in units of :math:`second^{-1}`).\n"
				"\n"
				"  :rtype: float\n"
				"\n"
				"  The dilatation rate is the rate of increase (if positive) or decrease (if negative) of crustal area per unit area at the current\n"
				"  location (at which this strain rate was calculated).\n"
				"\n"
				"  The dilatation rate is the trace of the :meth:`rate-of-deformation tensor<get_rate_of_deformation>` :math:`\\boldsymbol D`. If\n"
				"  :math:`A` is the area of a parcel of crust at the current location then:\n"
				"\n"
				"  .. math::\n"
				"\n"
				"     \\frac{\\dot{A}}{A} = trace(\\boldsymbol D) = D_{\\theta\\theta} + D_{\\phi\\phi}\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_strain_rate_mathematics` in the *Primer* documentation.\n")
		.def("get_total_strain_rate",
				&GPlatesAppLogic::DeformationStrainRate::get_strain_rate_second_invariant,
				"get_total_strain_rate()\n"
				"  Return the total strain rate (in units of :math:`second^{-1}`).\n"
				"\n"
				"  :rtype: float\n"
				"\n"
				"  The total strain rate represents the magnitude, including both the normal (extension/compression) and shear components, of\n"
				"  strain rate.\n"
				"\n"
				"  The total strain rate is defined in terms of the :meth:`rate-of-deformation symmetric tensor<get_rate_of_deformation>`\n"
				"  :math:`\\boldsymbol D` as:\n"
				"\n"
				"  .. math::\n"
				"\n"
				"     \\sqrt{trace(\\boldsymbol{D}^2)} = \\sqrt{D_{\\theta\\theta}^2 + D_{\\phi\\phi}^2 + 2 D_{\\phi\\theta}^2}\n"
				"\n"
				"  ...where :math:`D_{\\phi\\theta} = D_{\\theta\\phi}` since :math:`\\boldsymbol D` is symmetric\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_strain_rate_mathematics` in the *Primer* documentation.\n")
		.def("get_strain_rate_style",
				&GPlatesAppLogic::DeformationStrainRate::get_strain_rate_style,
				"get_strain_rate_style()\n"
				"  Return a measure categorising the type of deformation.\n"
				"\n"
				"  :rtype: float\n"
				"\n"
				"  The strain rate *style* is that of *Kreemer, C., G. Blewitt, and E. C. Klein (2014),*\n"
				"  `A geodetic plate motion and Global Strain Rate Model <https://doi.org/10.1002/2014GC005407>`_:\n"
				"\n"
				"  .. math::\n"
				"\n"
				"     \\frac{D_{(1)} + D_{(2)}}{max(\\lvert D_{(1)} \\rvert, \\lvert D_{(2)} \\rvert)}\n"
				"\n"
				"  ...where :math:`D_{(1)}` and :math:`D_{(2)}` are the principal values of the\n"
				"  :meth:`rate-of-deformation tensor<get_rate_of_deformation>` :math:`\\boldsymbol D`.\n"
				"\n"
				"  A value of ``-1`` represents contraction (eg, pure reverse faulting), ``0`` represents pure strike-slip faulting and ``1``\n"
				"  represents extension (eg, pure normal faulting).\n"
				"\n"
				"  .. warning:: | If the :meth:`rate-of-deformation tensor<get_rate_of_deformation>` is zero (ie, no deformation) then ``NaN``\n"
				"                 (zero divided by zero) will be returned.\n"
				"               | Also, the returned value is **not** clamped to the range ``[-1, 1]`` when *both* principal values are non-zero\n"
				"                 and have the same sign.\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_strain_rate_mathematics` in the *Primer* documentation.\n")
		.def("get_rate_of_deformation",
				&GPlatesApi::strain_rate_get_rate_of_deformation,
				"get_rate_of_deformation()\n"
				"  Return the rate-of-deformation symmetric tensor :math:`\\boldsymbol D` (in units of :math:`second^{-1}`) in spherical polar\n"
				"  coordinates (ignoring radial dimension).\n"
				"\n"
				"  .. math::\n"
				"\n"
				"     \\boldsymbol D = \\begin{bmatrix} D_{\\theta\\theta} & D_{\\theta\\phi} \\\\ D_{\\phi\\theta} & D_{\\phi\\phi} \\end{bmatrix}\n"
				"\n"
				"  :returns: the tuple of :math:`(D_{\\theta\\theta}, D_{\\theta\\phi}, D_{\\phi\\theta}, D_{\\phi\\phi})`\n"
				"  :rtype: tuple (float, float, float, float)\n"
				"\n"
				"  .. note:: :math:`\\theta` is **co**-latitude and hence increases from North to South (and :math:`\\phi` increases from West to\n"
				"     East, as expected).\n")
		.def("get_velocity_spatial_gradient",
				&GPlatesApi::strain_rate_get_velocity_spatial_gradient,
				"get_velocity_spatial_gradient()\n"
				"  Return the spatial gradients of velocity tensor :math:`\\boldsymbol L` (in units of :math:`second^{-1}`) in spherical polar\n"
				"  coordinates (ignoring radial dimension).\n"
				"\n"
				"  .. math::\n"
				"\n"
				"     \\boldsymbol L = \\begin{bmatrix} L_{\\theta\\theta} & L_{\\theta\\phi} \\\\ L_{\\phi\\theta} & L_{\\phi\\phi} \\end{bmatrix}\n"
				"\n"
				"  :returns: the tuple of :math:`(L_{\\theta\\theta}, L_{\\theta\\phi}, L_{\\phi\\theta}, L_{\\phi\\phi})`\n"
				"  :rtype: tuple (float, float, float, float)\n"
				"\n"
				"  .. note:: :math:`\\theta` is **co**-latitude and hence increases from North to South (and :math:`\\phi` increases from West to\n"
				"     East, as expected).\n")
		// Comparisons...
		// Due to the numerical tolerance in comparisons we cannot make hashable.
		// Make unhashable, with no *equality* comparison operators (we explicitly define them)...
		.def(GPlatesApi::NoHashDefVisitor(false, true))
		.def(bp::self == bp::self)
		.def(bp::self != bp::self)
		// Generate '__str__' from 'operator<<'...
		// Note: Seems we need to qualify with 'self_ns::' to avoid MSVC compile error.
		.def(bp::self_ns::str(bp::self))
	;

	// Enable boost::optional<StrainRate> to be passed to and from python.
	GPlatesApi::PythonConverterUtils::register_optional_conversion<GPlatesAppLogic::DeformationStrainRate>();


	//
	// Strain - docstrings in reStructuredText (see http://sphinx-doc.org/rest.html).
	//
	bp::class_<GPlatesAppLogic::DeformationStrain>(
					"Strain",
					"The strain at a particular location (parcel of crust) is tracked over time and represents the accumulated deformation\n"
					"undergone by that parcel of crust.\n"
					"\n"
					"The strain is stored as the deformation gradient tensor :math:`\\boldsymbol F`, in spherical polar coordinates with the radial\n"
					"dimension ignored. It transforms a direction in the *initial* configuration (at a time before deformation began) to a\n"
					"direction in the *current* configuration, and stretches it. The initial direction is in the local South-East coordinate system\n"
					"at the location that the parcel of crust occupied initially, and the current direction is in the local South-East coordinate\n"
					"system at the location that it occupies currently.\n"
					"\n"
					"The strain is the identity strain where there has been no deformation.\n"
					"\n"
					".. seealso:: :ref:`pygplates_primer_strain` in the *Primer* documentation, which includes\n"
					"   :ref:`the mathematics of strain<pygplates_primer_strain_mathematics>`.\n"
					"\n"
					"Strains are equality (``==``, ``!=``) comparable (but not hashable - cannot be used as a key in a ``dict``).\n"
					"\n"
					"The identity strain is available as a class attribute, :attr:`identity`.\n"
					"\n"
					"A *Strain* can also be `pickled <https://docs.python.org/3/library/pickle.html>`_.\n"
					"\n"
					".. versionadded:: 0.46\n",
					bp::init<>(
							// General overloaded signature (must be in first overloaded 'def' - used by Sphinx)...
							"__init__(...)\n"
							"A *Strain* object can be constructed in more than one way...\n"
							"\n"
							// Specific overload signature...
							"__init__()\n"
							"  Construct an identity strain (no deformation).\n"
							"\n"
							"  ::\n"
							"\n"
							"    identity_strain = pygplates.Strain()\n"
							"\n"
							"  .. note:: Alternatively you can use ``identity_strain = pygplates.Strain.identity``.\n"))
		.def("__init__",
				bp::make_constructor(
						&GPlatesApi::strain_create,
						bp::default_call_policies(),
						(bp::arg("deformation_gradient_theta_theta"), bp::arg("deformation_gradient_theta_phi"),
							bp::arg("deformation_gradient_phi_theta"), bp::arg("deformation_gradient_phi_phi"))),
				// Specific overload signature...
				"__init__(deformation_gradient_theta_theta, deformation_gradient_theta_phi, deformation_gradient_phi_theta, deformation_gradient_phi_phi)\n"
				"  Create from the deformation gradient :math:`\\boldsymbol F` in spherical polar coordinates (ignoring radial dimension).\n"
				"\n"
				"  .. math::\n"
				"\n"
				"     \\boldsymbol F = \\begin{bmatrix} F_{\\theta\\theta} & F_{\\theta\\phi} \\\\ F_{\\phi\\theta} & F_{\\phi\\phi} \\end{bmatrix}\n"
				"\n"
				"  :param deformation_gradient_theta_theta: :math:`F_{\\theta\\theta}`\n"
				"  :type deformation_gradient_theta_theta: float\n"
				"  :param deformation_gradient_theta_phi: :math:`F_{\\theta\\phi}`\n"
				"  :type deformation_gradient_theta_phi: float\n"
				"  :param deformation_gradient_phi_theta: :math:`F_{\\phi\\theta}`\n"
				"  :type deformation_gradient_phi_theta: float\n"
				"  :param deformation_gradient_phi_phi: :math:`F_{\\phi\\phi}`\n"
				"  :type deformation_gradient_phi_phi: float\n"
				"  :raises ValueError: if :math:`\\det \\boldsymbol F` is not positive (it is the ratio of deformed to original area, so it is\n"
				"    always positive physically)\n"
				"\n"
				"  .. seealso:: :meth:`get_deformation_gradient`\n"
				"\n"
				"  .. note:: Typically you wouldn't need this since you can start with no deformation (``pygplates.Strain.identity``) at the\n"
				"     initial time and use :meth:`accumulate` to incrementally update strain over time using your own calculations of\n"
				"     :class:`strain rate <StrainRate>`.\n"
				"\n"
				"  .. versionchanged:: 1.1\n"
				"     Raises ``ValueError`` if :math:`\\det \\boldsymbol F` is not positive.\n")
		// Pickle support...
		//
		// Note: This adds an __init__ method accepting a single argument (of type 'bytes') that supports pickling.
		//       So we define this *after* (higher priority) the other __init__ methods in case one of them accepts a single argument
		//       of type bp::object (which, being more general, would otherwise obscure the __init__ that supports pickling).
		.def(GPlatesApi::PythonPickle::PickleDefVisitor<boost::shared_ptr<GPlatesAppLogic::DeformationStrain>>())
		// Boost.Python can't document this (see *Class attributes* in docs/pygplates/README.md).
		// Static property 'pygplates.Strain.identity'...
		.def_readonly("identity", GPlatesApi::identity_strain)
		.def("get_dilatation",
				&GPlatesAppLogic::DeformationStrain::get_strain_dilatation,
				"get_dilatation()\n"
				"  Return the change in crustal area with respect to the original area.\n"
				"\n"
				"  :rtype: float\n"
				"\n"
				"  The dilatation is the increase (if positive) or decrease (if negative) of crustal area with respect to the original area in the\n"
				"  initial configuration (eg, at a time before deformation began).\n"
				"\n"
				"  The dilatation is the absolute value of the determinant of the :meth:`deformation gradient tensor <get_deformation_gradient>`\n"
				"  :math:`\\boldsymbol F` minus one. If :math:`A` is the original area of a parcel of crust in the initial configuration then:\n"
				"\n"
				"  .. math::\n"
				"\n"
				"     \\frac{\\Delta A}{A} = \\lvert \\det \\boldsymbol F \\rvert - 1\n"
				"\n"
				"  .. note:: The absolute value makes no difference in practice, since :math:`\\det \\boldsymbol F` is positive physically (and\n"
				"     always is for a strain :meth:`created <__init__>`, or :meth:`accumulated <accumulate>` with a small enough strain rate and\n"
				"     time increment).\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_strain_mathematics` in the *Primer* documentation.\n")
		.def("get_principal_strain",
				&GPlatesApi::strain_get_principal_strain,
				(bp::arg("principal_angle_type") = GPlatesApi::PrincipalAngleType::MAJOR_SOUTH),
				"get_principal_strain([principal_angle_type=pygplates.PrincipalAngleType.major_south])\n"
				"  Return the maximum and minimum strains (along principal axes), and the angle of the major principal axis.\n"
				"\n"
				"  :param principal_angle_type: how the angle of the major principal axis is defined relative to the local coordinate system\n"
				"    (defaults to *PrincipalAngleType.major_south*)\n"
				"  :type principal_angle_type: PrincipalAngleType\n"
				"  :returns: the tuple of maximum strain, minimum strain and major axis angle :math:`(e_{(1)}, e_{(2)}, \\alpha)`\n"
				"  :rtype: tuple (float, float, float)\n"
				"\n"
				"  See :class:`PrincipalAngleType` for how each value defines the angle (and the direction of the *minimum* principal axis).\n"
				"\n"
				"  The principal strains are the maximum and minimum strains, and they occur along the principal axes (between which the shear\n"
				"  strain is zero). The principal axes are directions in the local South-East coordinate system at the *current* location. A\n"
				"  principal *stretch* is a principal strain plus one.\n"
				"\n"
				"  .. note:: If :math:`\\det \\boldsymbol F` is not positive (which can only happen if strain was :meth:`accumulated <accumulate>`\n"
				"     with too large a strain rate and time increment) then both principal strains are zero, and the angle is that of an axis\n"
				"     pointing South (so ``(0, 0, 0)`` is returned with the default *principal_angle_type*).\n"
				"\n"
				"  To get the principal *stretches* (ie, *strains* plus one) with the angle (in degrees) of the major principal axis clockwise\n"
				"  relative to North (ie, azimuth):\n"
				"  ::\n"
				"\n"
				"    import math\n"
				"    ...\n"
				"    max_strain, min_strain, major_azimuth_radians = strain.get_principal_strain(\n"
				"        principal_angle_type=pygplates.PrincipalAngleType.major_azimuth)\n"
				"\n"
				"    max_stretch = 1 + max_strain\n"
				"    min_stretch = 1 + min_strain\n"
				"    major_azimuth_degrees = math.degrees(major_azimuth_radians)\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_reading_a_strain` in the *Primer* documentation.\n")
		.def("get_deformation_gradient",
				&GPlatesApi::strain_get_deformation_gradient,
				"get_deformation_gradient()\n"
				"  Return the deformation gradient tensor :math:`\\boldsymbol F` in spherical polar coordinates (ignoring radial dimension).\n"
				"\n"
				"  .. math::\n"
				"\n"
				"     \\boldsymbol F = \\begin{bmatrix} F_{\\theta\\theta} & F_{\\theta\\phi} \\\\ F_{\\phi\\theta} & F_{\\phi\\phi} \\end{bmatrix}\n"
				"\n"
				"  :returns: the tuple of :math:`(F_{\\theta\\theta}, F_{\\theta\\phi}, F_{\\phi\\theta}, F_{\\phi\\phi})`\n"
				"  :rtype: tuple (float, float, float, float)\n"
				"\n"
				"  .. note:: :math:`\\theta` is **co**-latitude and hence increases from North to South (and :math:`\\phi` increases from West to\n"
				"     East, as expected).\n")
		.def("accumulate",
				&GPlatesAppLogic::accumulate_strain,
				(bp::arg("previous_strain"), bp::arg("previous_strain_rate"), bp::arg("current_strain_rate"), bp::arg("time_increment")),
				"accumulate(previous_strain, previous_strain_rate, current_strain_rate, time_increment)\n"
				"  Accumulate previous strain using both previous and current strain rates (in units of :math:`second^{-1}`) over a time increment\n"
				"  (in units of :math:`second`).\n"
				"\n"
				"  :param previous_strain: the *previous* strain\n"
				"  :type previous_strain: Strain\n"
				"  :param previous_strain_rate: the *previous* strain rate\n"
				"  :type previous_strain_rate: StrainRate\n"
				"  :param current_strain_rate: the *current* strain rate\n"
				"  :type current_strain_rate: StrainRate\n"
				"  :param time_increment: the time increment to accumulate strain over (in units of :math:`second`)\n"
				"  :type time_increment: float\n"
				"  :returns: the *current* strain (accumulated from *previous* strain)\n"
				"  :rtype: Strain\n"
				"\n"
				"  To accumulate strain from an initial undeformed state at 100Ma to its final deformed strain at present day:\n"
				"  ::\n"
				"\n"
				"    time_increment_1myr_in_seconds = 1e6 * 365.25 * 24 * 60 * 60\n"
				"    previous_strain = pygplates.Strain.identity  # undeformed at 100Ma\n"
				"    previous_strain_rate = pygplates.StrainRate(...)  # the strain rate at 100Ma\n"
				"\n"
				"    for time in range(99, -1, -1):\n"
				"        current_strain_rate = pygplates.StrainRate(...)  # the strain rate at 'time'\n"
				"        current_strain = pygplates.Strain.accumulate(previous_strain,\n"
				"            previous_strain_rate, current_strain_rate, time_increment_1myr_in_seconds)\n"
				"\n"
				"        previous_strain = current_strain\n"
				"        previous_strain_rate = current_strain_rate\n"
				"\n"
				"  Strain is accumulated with a central differencing scheme, which is why the strain rate is needed at both ends of the time\n"
				"  increment. *time_increment* is positive going forward in time, from the previous strain to the current strain.\n"
				"\n"
				"  .. note:: The strain rates multiplied by *time_increment* must stay small (well below one). Once a strain rate times half of\n"
				"     *time_increment* passes about one, the scheme gives a non-physical strain: usually :math:`\\det \\boldsymbol F` is then not\n"
				"     positive, but where both principal strain rates pass that limit together (as an isotropic strain rate does),\n"
				"     :math:`\\boldsymbol F` is turned through 180 degrees and its determinant stays positive.\n"
				"\n"
				"  .. seealso:: :ref:`pygplates_primer_strain_accumulation` in the *Primer* documentation.\n")
		.staticmethod("accumulate")
		// Comparisons...
		// Due to the numerical tolerance in comparisons we cannot make hashable.
		// Make unhashable, with no *equality* comparison operators (we explicitly define them)...
		.def(GPlatesApi::NoHashDefVisitor(false, true))
		.def(bp::self == bp::self)
		.def(bp::self != bp::self)
		// Generate '__str__' from 'operator<<'...
		// Note: Seems we need to qualify with 'self_ns::' to avoid MSVC compile error.
		.def(bp::self_ns::str(bp::self))
	;

	// Enable boost::optional<Strain> to be passed to and from python.
	GPlatesApi::PythonConverterUtils::register_optional_conversion<GPlatesAppLogic::DeformationStrain>();
}
