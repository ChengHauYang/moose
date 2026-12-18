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
registerNEML2ToMOOSEMaterialProperty(BlockDiagonalMatrix);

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
    NEML2OutputInterface(params, *this),
    VariableSizeMaterialPropertiesInterface(params)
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
  if (isParamValid("neml2_input_derivative"))
  {
    const auto & y = getParam<std::string>("from_neml2");
    const auto & x = getParam<std::string>("neml2_input_derivative");
    const auto layout = _execute_neml2_model.derivativeLayout(y, x);
    if (layout.sub_batched && NEML2Utils::mooseTypeName<T>() != layout.mooseType())
      paramError("neml2_input_derivative",
                 "The derivative of '",
                 y,
                 "' with respect to '",
                 x,
                 "' has the '",
                 layout.form ? toString(*layout.form) : "unreported",
                 "' block form and must be retrieved with NEML2ToMOOSE",
                 layout.mooseType(),
                 "MaterialProperty.");
  }
  if constexpr (is_variable_size)
  {
    const auto & y = getParam<std::string>("from_neml2");
    if (isParamValid("neml2_parameter_derivative"))
      paramError("neml2_parameter_derivative",
                 "Parameter derivatives are not available for sub-batched NEML2 outputs.");
    if (isParamValid("neml2_input_derivative"))
      _layout =
          _execute_neml2_model.derivativeLayout(y, getParam<std::string>("neml2_input_derivative"));
    else
    {
      const auto shape = _execute_neml2_model.outputEntryShape(y);
      _layout.block_rows = c10::multiply_integers(shape);
      _layout.ndim = shape.size();
    }
  }
#endif
}

#ifdef NEML2_ENABLED
template <typename T>
void
NEML2ToMOOSEMaterialProperty<T>::setZero(T & v) const
{
  if constexpr (std::is_same_v<T, BlockDiagonalMatrix>)
    v.setZero(_layout.n_blocks, _layout.block_rows, _layout.block_cols);
  else if constexpr (std::is_same_v<T, RealEigenMatrix>)
    v.setZero(_layout.rows(), _layout.cols());
  else if constexpr (std::is_same_v<T, RealEigenVector>)
    v.setZero(_layout.size());
}
#endif

#ifdef NEML2_ENABLED
template <typename T>
std::size_t
NEML2ToMOOSEMaterialProperty<T>::getVectorPropertySize(const MaterialPropertyName & prop_name) const
{
  if constexpr (std::is_same_v<T, RealEigenVector>)
    return _layout.size();
  else
    return VariableSizeMaterialPropertiesInterface::getVectorPropertySize(prop_name);
}

template <typename T>
std::pair<std::size_t, std::size_t>
NEML2ToMOOSEMaterialProperty<T>::getMatrixPropertySize(const MaterialPropertyName & prop_name) const
{
  if constexpr (std::is_same_v<T, RealEigenMatrix> || std::is_same_v<T, BlockDiagonalMatrix>)
    return {static_cast<std::size_t>(_layout.rows()), static_cast<std::size_t>(_layout.cols())};
  else
    return VariableSizeMaterialPropertiesInterface::getMatrixPropertySize(prop_name);
}

template <typename T>
void
NEML2ToMOOSEMaterialProperty<T>::initQpStatefulProperties()
{
  // Give a variable-size property its size, so that its old value can be gathered both at the
  // initial evaluation and on elements activated later. MOOSE initializes twice during setup; by
  // the second time the property may hold its initial condition, which must be kept.
  if constexpr (is_variable_size)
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

  // Nothing has been evaluated yet, e.g. when recovering: a variable-size property still needs its
  // size before others read it
  if (!outputReady())
  {
    for (_qp = 0; _qp < _qrule->n_points(); ++_qp)
      initQpStatefulProperties();
    return;
  }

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
      if constexpr (is_variable_size)
        setZero(_prop[_qp]);
      else
        MathUtils::mooseSetToZero(_prop[_qp]);
    return;
  }

  // The retrieved tensor is (*batch, *entry), or (*entry) when it does not depend on the batch; the
  // latter is shared by every quadrature point. An entry is contiguous and row-major.
  int64_t entry_ndim, entry_size;
  if constexpr (is_variable_size)
  {
    entry_ndim = _layout.ndim;
    entry_size = _layout.size();
  }
  else
  {
    entry_ndim = NEML2Utils::Layout<T>::shape.size();
    entry_size = NEML2Utils::Layout<T>::strides[0];
  }
  const bool batched = _value.dim() > entry_ndim;
  const auto batch_size = batched ? _value.numel() / entry_size : int64_t(1);

  // The output normally lives on the host as a contiguous double buffer (see
  // NEML2ModelExecutor::extractOutputs), which is read directly rather than through an at::Tensor
  // view per quadrature point.
  const Real * const data = _value.is_cpu() ? _value.template data_ptr<Real>() : nullptr;
  for (_qp = 0; _qp < _qrule->n_points(); ++_qp)
  {
    const auto b = batched ? static_cast<int64_t>(span.begin + _qp) : int64_t(0);
    // The batch-index map can outrun a not-yet-recomputed tensor when the set of elements handled
    // by the model grows mid-run (e.g. a moving subdomain adds elements before the next model
    // evaluation). This exception makes MOOSE cut the time step, after which the model is evaluated
    // on the enlarged batch.
    if (b >= batch_size)
      throw MooseException("NEML2 output '",
                           getParam<std::string>("from_neml2"),
                           "' has no batch entry ",
                           b,
                           " (batch size ",
                           batch_size,
                           ").");

    if (data)
      copyEntry(data + b * entry_size, _prop[_qp]);
    else
    {
      const auto entry = batched ? _value.flatten(0, _value.dim() - entry_ndim - 1)[b] : _value;
      copyEntry(entry.to(at::kCPU).contiguous().template data_ptr<Real>(), _prop[_qp]);
    }
  }
}

template <typename T>
void
NEML2ToMOOSEMaterialProperty<T>::copyEntry(const Real * const src, T & dest) const
{
  if constexpr (std::is_same_v<T, BlockDiagonalMatrix>)
  {
    // The layout is set at the first evaluation and does not change after it
    if (dest.numBlocks() != static_cast<std::size_t>(_layout.n_blocks) ||
        dest.blockRows() != static_cast<std::size_t>(_layout.block_rows) ||
        dest.blockCols() != static_cast<std::size_t>(_layout.block_cols))
      setZero(dest);
    std::copy(src, src + dest.size(), dest.data());
  }
  else if constexpr (std::is_same_v<T, RealEigenMatrix>)
    dest = Eigen::Map<const Eigen::Matrix<Real, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>>(
        src, _layout.rows(), _layout.cols());
  else if constexpr (is_variable_size)
    dest = Eigen::Map<const RealEigenVector>(src, _layout.size());
  else
    NEML2Utils::copyBlobToMOOSEData<T>(src, dest);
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
