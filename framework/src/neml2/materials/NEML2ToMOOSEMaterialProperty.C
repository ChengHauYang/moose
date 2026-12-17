//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "NEML2ToMOOSEMaterialProperty.h"
#include "NEML2ModelExecutor.h"
#include "FEProblemBase.h"
#include "MaterialPropertyInterface.h"
#include "BoundaryRestrictable.h"

#define registerNEML2ToMOOSEMaterialProperty(alias)                                                \
  registerMooseObject("MooseApp", NEML2ToMOOSE##alias##MaterialProperty)

registerNEML2ToMOOSEMaterialProperty(Real);
registerNEML2ToMOOSEMaterialProperty(SymmetricRankTwoTensor);
registerNEML2ToMOOSEMaterialProperty(SymmetricRankFourTensor);
registerNEML2ToMOOSEMaterialProperty(RealVectorValue);
registerNEML2ToMOOSEMaterialProperty(RankTwoTensor);
registerNEML2ToMOOSEMaterialProperty(RankFourTensor);
registerNEML2ToMOOSEMaterialProperty(RealEigenVector);
registerNEML2ToMOOSEMaterialProperty(RealEigenMatrix);

template <typename T>
InputParameters
NEML2ToMOOSEMaterialProperty<T>::validParams()
{
  auto params = Material::validParams();
  params += NEML2OutputInterface::validParams();
  params.addClassDescription("Provide an output (or its derivative) from a NEML2 model as a MOOSE "
                             "material property of type " +
                             demangle(typeid(T).name()) + ".");

  params.addRequiredParam<MaterialPropertyName>(
      "to_moose",
      "MOOSE material property used to store the NEML2 output variable (or its derivative)");
  params.addParam<std::vector<BoundaryName>>(
      "evaluated_boundaries",
      {},
      "Boundaries where this NEML2 output is also evaluated at side quadrature points");
  // provide an optional initialization of the moose property (because we don't really know if it is
  // going to become stateful or not)
  params.addParam<MaterialPropertyName>("moose_material_property_init",
                                        "Optional material property as the initial condition");

  return params;
}

template <typename T>
NEML2ToMOOSEMaterialProperty<T>::NEML2ToMOOSEMaterialProperty(const InputParameters & params)
  : Material(params),
    NEML2OutputInterface(params, *this)
#ifdef NEML2_ENABLED
    ,
    _prop(declareProperty<T>(getParam<MaterialPropertyName>("to_moose"))),
    _prop0(isParamValid("moose_material_property_init")
               ? &getMaterialProperty<T>("moose_material_property_init")
               : nullptr),
    _evaluated_boundaries(getParam<std::vector<BoundaryName>>("evaluated_boundaries"))
#endif
{
  NEML2Utils::assertNEML2Enabled();
#ifdef NEML2_ENABLED
  requestNEML2OutputDevice(at::Device(at::kCPU));
  if constexpr (is_eigen)
  {
    const auto & y = getParam<std::string>("from_neml2");
    if (isParamValid("neml2_parameter_derivative"))
      paramError("neml2_parameter_derivative",
                 "Parameter derivatives are not available for sub-batched NEML2 outputs.");
    if (isParamValid("neml2_input_derivative"))
    {
      const auto layout =
          _execute_neml2_model.derivativeLayout(y, getParam<std::string>("neml2_input_derivative"));
      _rows = layout.rows;
      _cols = layout.cols;
    }
    else
      _rows = _execute_neml2_model.outputEntrySize(y);
  }
#endif
}

#ifdef NEML2_ENABLED
template <typename T>
void
NEML2ToMOOSEMaterialProperty<T>::setZero(T & v) const
{
  if constexpr (std::is_same_v<T, RealEigenMatrix>)
    v.setZero(_rows, _cols);
  else if constexpr (std::is_same_v<T, RealEigenVector>)
    v.setZero(_rows * _cols);
}
#endif

#ifdef NEML2_ENABLED
template <typename T>
void
NEML2ToMOOSEMaterialProperty<T>::initQpStatefulProperties()
{
  // Give a variable-size property its size, so that its old value can be gathered both at the
  // initial evaluation and on elements activated later. MOOSE initializes twice during setup; by
  // the second time the property may hold its initial condition, which must be kept.
  if constexpr (is_eigen)
    if (_prop[_qp].size() == 0)
      setZero(_prop[_qp]);
}

template <typename T>
void
NEML2ToMOOSEMaterialProperty<T>::initialSetup()
{
  const auto evaluated_boundary_ids = _mesh.getBoundaryIDs(_evaluated_boundaries);
  const std::set<BoundaryID> evaluated_boundaries(evaluated_boundary_ids.begin(),
                                                  evaluated_boundary_ids.end());

  const auto & property_name = getParam<MaterialPropertyName>("to_moose");
  for (const auto data_type :
       {Moose::BOUNDARY_MATERIAL_DATA, Moose::FACE_MATERIAL_DATA, Moose::INTERFACE_MATERIAL_DATA})
  {
    const auto & material_data = _fe_problem.getMaterialData(data_type, _tid, this);
    if (!material_data.hasProperty(property_name))
      continue;

    const auto property_id = material_data.getPropertyId(property_name);
    for (const auto * consumer : _fe_problem.getMaterialPropertyStorageConsumers(data_type))
    {
      const auto * material_property_consumer =
          dynamic_cast<const MaterialPropertyInterface *>(consumer);
      if (!material_property_consumer ||
          !material_property_consumer->getMatPropDependencies().count(property_id))
        continue;

      const auto * boundary_consumer = dynamic_cast<const BoundaryRestrictable *>(consumer);
      if (boundary_consumer && boundary_consumer->boundaryRestricted() &&
          (evaluated_boundaries.empty() ||
           !boundary_consumer->isBoundarySubset(evaluated_boundaries)))
        mooseError("NEML2 material property '",
                   property_name,
                   "' was requested at side quadrature points outside the NEML2 model's selected "
                   "boundaries.");
    }
  }
}

template <typename T>
void
NEML2ToMOOSEMaterialProperty<T>::computeProperties()
{
  // See issue #28971: Using _prop0 to set initial condition for this possibly stateful property may
  // not work. As a workaround, we set the initial condition here when _t_step == 0.
  if (_t_step == 0 && _prop0)
  {
    _prop.set() = _prop0->get();
    return;
  }

  if (!outputReady())
    return;

  const auto elem_side = NEML2BatchIndexGenerator::ElemSide(_current_elem->id(), _current_side);
  // MOOSE may reinitialize block materials as face material data without a property consumer.
  // NEML2 only creates batch entries for selected evaluation domains, so tolerate a missing entry
  // for such incidental reinitialization. This does not validate unrestricted face consumers.
  if ((_bnd && !_execute_neml2_model.hasSideBatchSpan(elem_side)) ||
      (!_bnd && !_execute_neml2_model.hasBatchSpan(_current_elem->id())))
    return;

  const auto span = _bnd ? _execute_neml2_model.getSideBatchSpan(elem_side)
                         : _execute_neml2_model.getBatchSpan(_current_elem->id());
  if (span.size != _qrule->n_points())
    mooseError("NEML2 material property '",
               getParam<MaterialPropertyName>("to_moose"),
               "' has a ",
               _bnd ? "side" : "volume",
               " batch span of ",
               span.size,
               " quadrature points for element ",
               _current_elem->id(),
               _bnd ? ", side " + std::to_string(_current_side) : std::string(),
               ", but the current quadrature rule has ",
               _qrule->n_points(),
               ".");

  // A derivative retriever's tensor is produced only on passes that compute the derivative (see
  // NEML2ModelExecutor::solve). If it has not been computed (e.g. an input derivative on a step
  // where no Jacobian was assembled), report the derivative as zero.
  if (!_value.defined())
  {
    for (_qp = 0; _qp < _qrule->n_points(); ++_qp)
      if constexpr (is_eigen)
        setZero(_prop[_qp]);
      else
        MathUtils::mooseSetToZero(_prop[_qp]);
    return;
  }

  const auto i = span.begin;
  if constexpr (is_eigen)
  {
    // A sub-batched output or derivative holds _rows x _cols values per batch entry, contiguous and
    // row-major on the host (see NEML2ModelExecutor::extractOutputs). A block that does not depend
    // on the batch is returned without a batch axis and shared by every quadrature point.
    const auto entry = _rows * _cols;
    const auto host = _value.is_cpu() ? _value : _value.to(at::kCPU).contiguous();
    const bool batched = host.numel() != entry;
    const auto n = batched ? host.numel() / entry : int64_t(1);
    const Real * data = host.template data_ptr<Real>();
    for (_qp = 0; _qp < _qrule->n_points(); ++_qp)
    {
      const auto b = batched ? static_cast<int64_t>(i + _qp) : int64_t(0);
      // Same recoverable out-of-range signal as the tensor copy below: a batch-index map that
      // outran the output tensor throws, and MOOSE cuts the time step.
      if (b >= n)
        throw MooseException("NEML2 output '",
                             getParam<std::string>("from_neml2"),
                             "' has no batch entry ",
                             b,
                             " (batch size ",
                             n,
                             ").");
      const Real * src = data + b * entry;
      if constexpr (std::is_same_v<T, RealEigenMatrix>)
        _prop[_qp] =
            Eigen::Map<const Eigen::Matrix<Real, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>>(
                src, _rows, _cols);
      else
        _prop[_qp] = Eigen::Map<const RealEigenVector>(src, entry);
    }
  }
  else
  {
    // The NEML2 output/derivative tensor is (batch, *base_shape) when batched; a leading batch
    // axis is present iff the tensor has more dims than the base shape of the MOOSE type T.
    const auto base_ndim = static_cast<int64_t>(NEML2Utils::Layout<T>::shape.size());
    const bool batched = _value.dim() > base_ndim;
    const auto base_size = NEML2Utils::Layout<T>::strides[0];
    const auto batch_size = batched ? _value.numel() / base_size : 1;
    const auto flat_value = batched ? _value.flatten(0, _value.dim() - base_ndim - 1) : _value;

    // Fast path: the retrieved output lives on the host (the default output_device) as a contiguous
    // double buffer (see NEML2ModelExecutor::extractOutputs), so copy each element's data with a
    // plain memcpy off data_ptr() rather than allocating an at::Tensor view per quadrature point.
    // Fall back to the generic tensor copy only when the output was kept on an accelerator.
    if (_value.is_cpu())
    {
      const Real * data = flat_value.template data_ptr<Real>();
      for (_qp = 0; _qp < _qrule->n_points(); ++_qp)
      {
        // The batch-index map can outrun a not-yet-recomputed output/derivative tensor when the set
        // of elements handled by the model grows mid-run (e.g. a moving subdomain adds elements
        // before the next model evaluation). The generic tensor copy below relies on
        // at::Tensor::operator[]'s bounds check throwing here; MOOSE catches that as a recoverable
        // failure and cuts the time step, after which the model re-evaluates on the enlarged batch.
        // The raw memcpy would instead read past the buffer, so guard it: on an out-of-range index
        // fall back to the throwing copy to preserve that cut-back signal.
        if (batched && static_cast<int64_t>(i + _qp) >= batch_size)
          NEML2Utils::copyTensorToMOOSEData(flat_value[static_cast<int64_t>(i + _qp)], _prop[_qp]);
        else
          NEML2Utils::copyBlobToMOOSEData<T>(
              batched ? data + static_cast<std::ptrdiff_t>(i + _qp) * base_size : data, _prop[_qp]);
      }
    }
    else
      for (_qp = 0; _qp < _qrule->n_points(); ++_qp)
        NEML2Utils::copyTensorToMOOSEData(
            batched ? flat_value[static_cast<int64_t>(i + _qp)] : flat_value, _prop[_qp]);
  }
}
#endif

#define instantiateNEML2ToMOOSEMaterialProperty(T) template class NEML2ToMOOSEMaterialProperty<T>

instantiateNEML2ToMOOSEMaterialProperty(Real);
instantiateNEML2ToMOOSEMaterialProperty(SymmetricRankTwoTensor);
instantiateNEML2ToMOOSEMaterialProperty(SymmetricRankFourTensor);
instantiateNEML2ToMOOSEMaterialProperty(RealVectorValue);
instantiateNEML2ToMOOSEMaterialProperty(RankTwoTensor);
instantiateNEML2ToMOOSEMaterialProperty(RankFourTensor);
instantiateNEML2ToMOOSEMaterialProperty(RealEigenVector);
instantiateNEML2ToMOOSEMaterialProperty(RealEigenMatrix);
