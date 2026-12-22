//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "NEML2ModelHandle.h"

#ifdef NEML2_ENABLED

#include "MooseError.h"

#include <ATen/ExpandUtils.h>

#include <algorithm>
#include <functional>
#include <numeric>

namespace
{
/// The index of \p name in \p names
std::size_t
indexOf(const std::vector<std::string> & names, const std::string & name)
{
  const auto it = std::find(names.begin(), names.end(), name);
  if (it == names.end())
    mooseError("'", name, "' is not a variable of the NEML2 model.");
  return static_cast<std::size_t>(std::distance(names.begin(), it));
}

int64_t
product(const std::vector<int64_t> & shape)
{
  return std::accumulate(shape.begin(), shape.end(), int64_t(1), std::multiplies<>());
}

/// The per-batch-entry shape (*sub_batch_shape, *base_shape)
std::vector<int64_t>
entryShape(const std::vector<int64_t> & sub, const std::vector<int64_t> & base)
{
  auto shape = sub;
  shape.insert(shape.end(), base.begin(), base.end());
  return shape;
}

// AOTI's compiled IFT blocks use one dynamic batch axis. The per-entry axes (sub-batch and base,
// including both axes of a full rank-two tensor) must remain intact.
at::Tensor
flattenNEML2Batch(const at::Tensor & tensor, const std::vector<int64_t> & entry_shape)
{
  const auto entry_ndim = static_cast<int64_t>(entry_shape.size());
  TORCH_CHECK(tensor.dim() >= entry_ndim &&
                  tensor.sizes().slice(tensor.dim() - entry_ndim).equals(entry_shape),
              "NEML2 tensor has shape ",
              tensor.sizes(),
              "; expected trailing shape ",
              at::IntArrayRef(entry_shape));
  const auto batch_ndim = tensor.dim() - entry_ndim;
  return batch_ndim > 1 ? tensor.flatten(0, batch_ndim - 1) : tensor;
}

// Batch-independent outputs and derivative blocks retain their entry-only shape.
void
restoreNEML2Batch(at::Tensor & tensor,
                  const std::vector<int64_t> & batch_shape,
                  const std::size_t entry_ndim)
{
  if (batch_shape.size() <= 1 || !tensor.defined() ||
      tensor.dim() == static_cast<int64_t>(entry_ndim))
    return;
  auto shape = batch_shape;
  const auto entry = tensor.sizes().slice(1);
  shape.insert(shape.end(), entry.begin(), entry.end());
  tensor = tensor.reshape(shape);
}
}

std::size_t
NEML2ModelHandle::inputIndex(const std::string & name) const
{
  return indexOf(input_names(), name);
}

std::size_t
NEML2ModelHandle::outputIndex(const std::string & name) const
{
  return indexOf(output_names(), name);
}

std::vector<int64_t>
NEML2ModelHandle::inputEntryShape(const std::size_t i) const
{
  return entryShape(input_sub_batch_shapes()[i], input_base_shapes()[i]);
}

std::vector<int64_t>
NEML2ModelHandle::outputEntryShape(const std::size_t i) const
{
  return entryShape(output_sub_batch_shapes()[i], output_base_shapes()[i]);
}

int64_t
NEML2ModelHandle::inputEntrySize(const std::size_t i) const
{
  return product(inputEntryShape(i));
}

int64_t
NEML2ModelHandle::outputEntrySize(const std::size_t i) const
{
  return product(outputEntryShape(i));
}

bool
neml2DerivativeIsSubBatched(const NEML2ModelHandle & model,
                            const std::string & y,
                            const std::string & x)
{
  return !model.output_sub_batch_shapes()[model.outputIndex(y)].empty() ||
         !model.input_sub_batch_shapes()[model.inputIndex(x)].empty();
}

std::string
toString(const NEML2DerivativeForm form)
{
  switch (form)
  {
    case NEML2DerivativeForm::Plain:
      return "plain";
    case NEML2DerivativeForm::Paired:
      return "paired";
    case NEML2DerivativeForm::Full:
      return "full";
  }
  mooseError("Unknown NEML2 derivative form");
}

std::string
NEML2DerivativeLayout::mooseType() const
{
  if (form == NEML2DerivativeForm::Paired && (col_axes || block_rows != 1))
    return "BlockDiagonalMatrix";
  return row_axes && col_axes ? "RealEigenMatrix" : "RealEigenVector";
}

NEML2DerivativeLayout
neml2DerivativeLayout(const NEML2ModelHandle & model, const std::string & y, const std::string & x)
{
  const auto iy = model.outputIndex(y);
  const auto ix = model.inputIndex(x);
  const auto & y_sub = model.output_sub_batch_shapes()[iy];
  const auto & y_base = model.output_base_shapes()[iy];
  const auto & x_sub = model.input_sub_batch_shapes()[ix];
  const auto & x_base = model.input_base_shapes()[ix];

  NEML2DerivativeLayout layout;
  const auto & forms = model.derivative_forms();
  if (const auto row = forms.find(y); row != forms.end())
    if (const auto f = row->second.find(x); f != row->second.end())
    {
      if (f->second == "plain")
        layout.form = NEML2DerivativeForm::Plain;
      else if (f->second == "paired")
        layout.form = NEML2DerivativeForm::Paired;
      else if (f->second == "full")
        layout.form = NEML2DerivativeForm::Full;
      else
        mooseError("NEML2 reports the unknown block form '",
                   f->second,
                   "' for the derivative of ",
                   y,
                   " with respect to ",
                   x,
                   ".");
    }

  // The site axes of x appear in the block only when the sites are coupled ("full"); a "paired"
  // block shares y's site axes and a "plain" one has none.
  const bool x_sites = layout.form == NEML2DerivativeForm::Full;
  const bool paired = layout.form == NEML2DerivativeForm::Paired;
  layout.n_blocks = paired ? product(y_sub) : 1;
  layout.block_rows = model.outputEntrySize(iy) / layout.n_blocks;
  layout.block_cols = (x_sites ? product(x_sub) : 1) * product(x_base);
  layout.sub_batched = !y_sub.empty() || !x_sub.empty();
  layout.row_axes = !y_sub.empty() || !y_base.empty();
  layout.col_axes = (x_sites && !x_sub.empty()) || !x_base.empty();
  layout.ndim = y_sub.size() + y_base.size() + (x_sites ? x_sub.size() : 0) + x_base.size();
  return layout;
}

std::map<std::string, at::Tensor>
AOTIModelHandle::flattenInputs(const std::map<std::string, at::Tensor> & inputs,
                               std::vector<int64_t> & batch_shape) const
{
  const auto & names = input_names();
  std::vector<std::vector<int64_t>> shapes;
  for (const auto i : index_range(names))
    shapes.push_back(inputEntryShape(i));
  for (const auto i : index_range(names))
  {
    const auto & tensor = libmesh_map_find(inputs, names[i]);
    // Validate before interpreting the leading axes as a dynamic batch.
    const auto entry_ndim = static_cast<int64_t>(shapes[i].size());
    TORCH_CHECK(tensor.dim() >= entry_ndim &&
                    tensor.sizes().slice(tensor.dim() - entry_ndim).equals(shapes[i]),
                "NEML2 input '",
                names[i],
                "' has shape ",
                tensor.sizes(),
                "; expected trailing shape ",
                at::IntArrayRef(shapes[i]));
    batch_shape = at::infer_size(batch_shape, tensor.sizes().slice(0, tensor.dim() - entry_ndim));
  }

  if (batch_shape.empty())
    return inputs;
  if (batch_shape.size() == 1)
  {
    // A scheduler that splits the batch takes the leading axis of every input for it, so a
    // batch-independent input (e.g. a zero state seed) needs one of size 1
    auto batched = inputs;
    for (const auto i : index_range(names))
      if (auto & tensor = libmesh_map_find(batched, names[i]);
          tensor.dim() == static_cast<int64_t>(shapes[i].size()))
        tensor = tensor.unsqueeze(0);
    return batched;
  }

  for (const auto & [name, parameter] : _parameters)
  {
    const auto & base = libmesh_map_find(parameter_base_shapes(), name);
    if (parameter.dim() == static_cast<int64_t>(base.size()))
      continue;
    auto shape = batch_shape;
    shape.insert(shape.end(), base.begin(), base.end());
    _m.set_parameter(name, flattenNEML2Batch(parameter.expand(shape), base));
  }

  auto flattened = inputs;
  for (const auto i : index_range(names))
  {
    auto shape = batch_shape;
    shape.insert(shape.end(), shapes[i].begin(), shapes[i].end());
    auto & tensor = libmesh_map_find(flattened, names[i]);
    // Expand first: independently flattening [nelem, 1] and [1, nqp] would
    // destroy their broadcast relationship. This also batches constant state seeds.
    tensor = flattenNEML2Batch(tensor.expand(shape), shapes[i]);
  }
  return flattened;
}

void
AOTIModelHandle::restoreOutputs(std::map<std::string, at::Tensor> & outputs,
                                const std::vector<int64_t> & batch_shape) const
{
  const auto & names = output_names();
  for (const auto i : index_range(names))
    restoreNEML2Batch(libmesh_map_find(outputs, names[i]), batch_shape, outputEntryShape(i).size());
}

void
AOTIModelHandle::restoreJacobian(neml2::aoti::VariablePairJacobian & jacobian,
                                 const std::vector<int64_t> & batch_shape,
                                 bool parameters) const
{
  const auto & names = output_names();
  for (const auto i : index_range(names))
  {
    const auto it = jacobian.find(names[i]);
    if (it == jacobian.end())
      continue;
    const auto row_ndim = outputEntryShape(i).size();
    for (auto & [name, tensor] : it->second)
    {
      const auto entry_ndim =
          parameters ? row_ndim + libmesh_map_find(parameter_base_shapes(), name).size()
                     : neml2DerivativeLayout(*this, names[i], name).ndim;
      restoreNEML2Batch(tensor, batch_shape, entry_ndim);
    }
  }
}

std::map<std::string, at::Tensor>
AOTIModelHandle::value(const std::map<std::string, at::Tensor> & inputs) const
{
  std::vector<int64_t> batch_shape;
  auto out = _m.forward(flattenInputs(inputs, batch_shape));
  restoreOutputs(out, batch_shape);
  return out;
}

std::pair<std::map<std::string, at::Tensor>, neml2::aoti::VariablePairJacobian>
AOTIModelHandle::jacobian(const std::map<std::string, at::Tensor> & inputs,
                          const std::vector<std::string> & /*derivatives*/) const
{
  // A compiled artifact evaluates the pairs it was compiled with
  std::vector<int64_t> batch_shape;
  auto [out, jac] = _m.jacobian(flattenInputs(inputs, batch_shape));
  restoreOutputs(out, batch_shape);
  restoreJacobian(jac, batch_shape, false);
  return {std::move(out), std::move(jac)};
}

std::pair<std::map<std::string, at::Tensor>, neml2::aoti::VariablePairJacobian>
AOTIModelHandle::param_jacobian(const std::map<std::string, at::Tensor> & inputs) const
{
  std::vector<int64_t> batch_shape;
  auto [out, jac] = _m.param_jacobian(flattenInputs(inputs, batch_shape));
  restoreOutputs(out, batch_shape);
  restoreJacobian(jac, batch_shape, true);
  return {std::move(out), std::move(jac)};
}

void
AOTIModelHandle::set_parameter(const std::string & name, const at::Tensor & value)
{
  _m.set_parameter(name, flattenNEML2Batch(value, libmesh_map_find(parameter_base_shapes(), name)));
  _parameters[name] = value;
}
#endif // NEML2_ENABLED
