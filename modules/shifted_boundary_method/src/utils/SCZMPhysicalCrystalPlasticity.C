//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCZMPhysicalCrystalPlasticity.h"
#include "NEML2ModelHandle.h"
#ifdef NEML2_ENABLED
#include <c10/core/impl/VirtualGuardImpl.h>
#endif

namespace SCZM
{
#ifdef NEML2_ENABLED
namespace
{
class CrystalModel final : public PhysicalCrystalPlasticity
{
public:
  CrystalModel(const std::string & file,
               bool eager,
               const std::string & device,
               const std::vector<Real> & orientation)
    : model(makeNEML2ModelHandle(eager, file, "model_with_pk2_stress", {device}, {0}, nullptr, {})),
      opt(at::TensorOptions().dtype(at::kDouble).device(model->device()))
  {
    const auto n = static_cast<int64_t>(orientation.size() / 3);
    angles = at::tensor(orientation, opt).reshape({n, 3});
    std::set<std::string> required = {"deformation_gradient",
                                      "orientation",
                                      "plastic_deformation_gradient~1",
                                      "plastic_deformation_gradient~2",
                                      "tauc~1",
                                      "tauc~2",
                                      "t",
                                      "t~1",
                                      "t~2"};
    const auto & inputs = model->input_names();
    if (std::set<std::string>(inputs.begin(), inputs.end()) != required)
      mooseError(
          "Expected the multiplicative crystal model with two accepted Fp and hardening states.");
    auto & outputs = model->output_names();
    for (auto name : {"plastic_deformation_gradient", "neml2_stress", "tauc"})
      if (std::find(outputs.begin(), outputs.end(), name) == outputs.end())
        mooseError("Missing crystal model output ", name);
  }
  void evaluate(Real *,
                const std::string &,
                const std::vector<Real> &,
                const std::vector<Real> &,
                Real,
                Real,
                Real,
                bool,
                PhysicalConstitutiveResponse *,
                std::vector<Real> *) override;

private:
  std::unique_ptr<NEML2ModelHandle> model;
  at::TensorOptions opt;
  at::Tensor angles, previous, previous2, P, A;
  Real cached_time = std::numeric_limits<Real>::quiet_NaN();
};

void
CrystalModel::evaluate(Real * values,
                       const std::string & memory_device,
                       const std::vector<Real> & old,
                       const std::vector<Real> & older,
                       Real t,
                       Real t_old,
                       Real t_older,
                       bool jacobian,
                       PhysicalConstitutiveResponse * response,
                       std::vector<Real> * next_history)
{
  const auto n = angles.size(0);
  if (!n)
    return;
  const at::Device memory(memory_device);
  const auto phi = at::from_blob(values, {n, 3, 3}, opt.device(memory)).to(model->device());
  if (t_old != cached_time)
  {
    previous = at::tensor(old, opt).reshape({n, 10});
    previous2 = at::tensor(older, opt).reshape({n, 10});
    cached_time = t_old;
  }
  std::map<std::string, at::Tensor> inputs = {
      {"orientation", angles},
      {"deformation_gradient", phi},
      {"plastic_deformation_gradient~1", previous.slice(1, 0, 9).reshape({n, 3, 3})},
      {"plastic_deformation_gradient~2", previous2.slice(1, 0, 9).reshape({n, 3, 3})},
      {"tauc~1", previous.select(1, 9)},
      {"tauc~2", previous2.select(1, 9)},
      {"t", at::full({n}, t, opt)},
      {"t~1", at::full({n}, t_old, opt)},
      {"t~2", at::full({n}, t_older, opt)}};
  std::map<std::string, at::Tensor> out;
  neml2::aoti::VariablePairJacobian derivative;
  try
  {
    if (jacobian)
      std::tie(out, derivative) = model->jacobian(inputs);
    else
      out = model->value(inputs);
  }
  catch (const neml2::aoti::Exception & e)
  {
    if (e.recoverable())
      mooseException(e.what());
    throw;
  }
  const auto fp = libmesh_map_find(out, std::string("plastic_deformation_gradient"));
  if (next_history)
  {
    auto history =
        at::cat({fp.reshape({n, 9}), libmesh_map_find(out, std::string("tauc")).reshape({n, 1})}, 1)
            .cpu()
            .contiguous();
    next_history->assign(history.data_ptr<Real>(), history.data_ptr<Real>() + 10 * n);
  }
  if (!response)
    return;
  const auto B = at::linalg_inv(fp), S = libmesh_map_find(out, std::string("neml2_stress"));
  const auto Fe = phi.matmul(B), pk2 = B.matmul(S).matmul(B.transpose(1, 2));
  P = phi.matmul(pk2).to(memory).contiguous();
  if (jacobian)
  {
    auto d = [&](const std::string & key)
    {
      auto it = derivative.find(key);
      if (it == derivative.end() || !it->second.count("deformation_gradient"))
        mooseError("The NEML2 artifact must export d",
                   key,
                   "/d(deformation_gradient) for the complete nominal tangent.");
      return libmesh_map_find(it->second, std::string("deformation_gradient"));
    };
    const auto dB = -at::einsum("qim,qmnkl,qnj->qijkl", {B, d("plastic_deformation_gradient"), B});
    A = (at::einsum("ik,qlj->qijkl", {at::eye(3, opt), pk2}) +
         at::einsum("qim,qmnkl,qsn,qjs->qijkl", {phi, dB, S.transpose(1, 2), B}) +
         at::einsum("qim,qmnkl,qjn->qijkl", {Fe, d("neml2_stress"), B}) +
         at::einsum("qin,qjnkl->qijkl", {Fe.matmul(S), dB}))
            .to(memory)
            .contiguous();
  }
  // Kokkos borrows these contiguous output buffers through the following assembly.
  // Torch and Kokkos can use separate execution streams on the same device.
  if (!memory.is_cpu())
    c10::impl::VirtualGuardImpl(memory.type()).getStream(memory).synchronize();
  response->p = P.data_ptr<Real>();
  response->a = jacobian ? A.data_ptr<Real>() : nullptr;
}
}
#endif

std::unique_ptr<PhysicalCrystalPlasticity>
makePhysicalCrystalPlasticity(const std::string & file,
                              bool eager,
                              const std::string & device,
                              const std::vector<Real> & orientation)
{
#ifdef NEML2_ENABLED
  return std::make_unique<CrystalModel>(file, eager, device, orientation);
#else
  mooseError("The physical SCZM crystal model requires a NEML2-enabled build.");
#endif
}
}
