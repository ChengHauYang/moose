// This file is part of the MOOSE framework
// https://mooseframework.inl.gov
//
// All rights reserved, see COPYRIGHT for full restrictions
// https://github.com/idaholab/moose/blob/master/COPYRIGHT
//
// Licensed under LGPL 2.1, please see LICENSE for details
// https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosFaceMapVerifier.h"
#include "KokkosMesh.h"

registerKokkosUserObject("MooseTestApp", KokkosFaceMapVerifier);

InputParameters
KokkosFaceMapVerifier::validParams()
{
  InputParameters params = ElementVectorPostprocessor::validParams();
  params.addClassDescription("Compares cached and general Kokkos face physical maps for every "
                             "local element side and quadrature point.");
  return params;
}

KokkosFaceMapVerifier::KokkosFaceMapVerifier(const InputParameters & parameters)
  : ElementVectorPostprocessor(parameters),
    _max_jacobian_err(declareVector("max_jacobian_err")),
    _max_jxw_err(declareVector("max_jxw_err")),
    _max_normal_err(declareVector("max_normal_err")),
    _max_qp_err(declareVector("max_qp_err"))
{
}

void
KokkosFaceMapVerifier::initialSetup()
{
  const auto n = kokkosMesh().getNumSubdomains();
  _jacobian_acc.create(n);
  _jxw_acc.create(n);
  _normal_acc.create(n);
  _qp_acc.create(n);
}

void
KokkosFaceMapVerifier::initialize()
{
  _jacobian_acc = 0.0;
  _jxw_acc = 0.0;
  _normal_acc = 0.0;
  _qp_acc = 0.0;
  _jacobian_acc.copyToDevice();
  _jxw_acc.copyToDevice();
  _normal_acc.copyToDevice();
  _qp_acc.copyToDevice();
}

void
KokkosFaceMapVerifier::finalize()
{
  _jacobian_acc.copyToHost();
  _jxw_acc.copyToHost();
  _normal_acc.copyToHost();
  _qp_acc.copyToHost();

  Real max_jacobian = 0, max_jxw = 0, max_n = 0, max_qp = 0;
  for (const auto i : make_range(kokkosMesh().getNumSubdomains()))
  {
    max_jacobian = std::max(max_jacobian, _jacobian_acc[i]);
    max_jxw = std::max(max_jxw, _jxw_acc[i]);
    max_n = std::max(max_n, _normal_acc[i]);
    max_qp = std::max(max_qp, _qp_acc[i]);
  }

  comm().max(max_jacobian);
  comm().max(max_jxw);
  comm().max(max_n);
  comm().max(max_qp);

  _max_jacobian_err = {max_jacobian};
  _max_jxw_err = {max_jxw};
  _max_normal_err = {max_n};
  _max_qp_err = {max_qp};
}
