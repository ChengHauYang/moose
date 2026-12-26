//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "CrystalPlasticitySlipRate.h"
#include "libmesh/utility.h"

#include <fstream>

template <bool is_ad>
InputParameters
CrystalPlasticitySlipRateTempl<is_ad>::validParams()
{
  InputParameters params = CrystalPlasticityUOBase::validParams();
  params.addParam<unsigned int>("num_slip_sys_props",
                                0,
                                "Number of slip system specific properties provided in the file "
                                "containing slip system normals and directions");
  params.addParam<std::vector<Real>>("flowprops", "Parameters used in slip rate equations");
  params.addRequiredParam<FileName>("slip_sys_file_name",
                                    "Name of the file containing the slip system");
  params.addParam<FileName>(
      "slip_sys_flow_prop_file_name",
      "",
      "Name of the file containing the values of slip rate equation parameters");
  params.addParam<unsigned int>(
      "num_slip_sys_flowrate_props",
      2,
      "Number of flow rate properties for a slip system"); // Used for reading flow rate parameters
  params.addParam<Real>("slip_incr_tol", 2e-2, "Maximum allowable slip in an increment");
  params.addClassDescription(
      "Crystal plasticity slip rate class.  Override the virtual functions in your class");
  return params;
}

template <bool is_ad>
CrystalPlasticitySlipRateTempl<is_ad>::CrystalPlasticitySlipRateTempl(
    const InputParameters & parameters)
  : CrystalPlasticityUOBase(parameters),
    _num_slip_sys_props(this->template getParam<unsigned int>("num_slip_sys_props")),
    _flowprops(this->template getParam<std::vector<Real>>("flowprops")),
    _slip_sys_file_name(this->template getParam<FileName>("slip_sys_file_name")),
    _slip_sys_flow_prop_file_name(
        this->template getParam<FileName>("slip_sys_flow_prop_file_name")),
    _num_slip_sys_flowrate_props(
        this->template getParam<unsigned int>("num_slip_sys_flowrate_props")),
    _slip_incr_tol(this->template getParam<Real>("slip_incr_tol")),
    _mo(_variable_size * LIBMESH_DIM),
    _no(_variable_size * LIBMESH_DIM),
    _crysrot(getMaterialPropertyByName<RankTwoTensor>("crysrot"))
{
  getSlipSystems();
}

template <bool is_ad>
void
CrystalPlasticitySlipRateTempl<is_ad>::readFileFlowRateParams()
{
}

template <bool is_ad>
void
CrystalPlasticitySlipRateTempl<is_ad>::getFlowRateParams()
{
}

template <bool is_ad>
void
CrystalPlasticitySlipRateTempl<is_ad>::getSlipSystems()
{
  using std::abs, std::sqrt;
  Real vec[LIBMESH_DIM];
  std::ifstream fileslipsys;

  MooseUtils::checkFileReadable(_slip_sys_file_name);

  fileslipsys.open(_slip_sys_file_name.c_str());

  for (unsigned int i = 0; i < _variable_size; ++i)
  {
    // Read the slip normal
    for (const auto j : make_range(Moose::dim))
      if (!(fileslipsys >> vec[j]))
        mooseError(
            "CrystalPlasticitySlipRate Error: Premature end of file reading slip system file \n");

    // Normalize the vectors
    Real mag;
    mag = Utility::pow<2>(vec[0]) + Utility::pow<2>(vec[1]) + Utility::pow<2>(vec[2]);
    mag = sqrt(mag);

    for (unsigned j = 0; j < LIBMESH_DIM; ++j)
      _no(i * LIBMESH_DIM + j) = vec[j] / mag;

    // Read the slip direction
    for (const auto j : make_range(Moose::dim))
      if (!(fileslipsys >> vec[j]))
        mooseError(
            "CrystalPlasticitySlipRate Error: Premature end of file reading slip system file \n");

    // Normalize the vectors
    mag = Utility::pow<2>(vec[0]) + Utility::pow<2>(vec[1]) + Utility::pow<2>(vec[2]);
    mag = sqrt(mag);

    for (const auto j : make_range(Moose::dim))
      _mo(i * LIBMESH_DIM + j) = vec[j] / mag;

    mag = 0.0;
    for (const auto j : make_range(Moose::dim))
      mag += _mo(i * LIBMESH_DIM + j) * _no(i * LIBMESH_DIM + j);

    if (abs(mag) > 1e-8)
      mooseError("CrystalPlasticitySlipRate Error: Slip direction and normal not orthonormal, "
                 "System number = ",
                 i,
                 "\n");
  }

  fileslipsys.close();
}

template class CrystalPlasticitySlipRateTempl<false>;
template class CrystalPlasticitySlipRateTempl<true>;
