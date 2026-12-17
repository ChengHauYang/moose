//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "NEML2ModelExecutor.h"
#include "MOOSEToNEML2.h"
#include "MooseException.h"
#include "NEML2Utils.h"
#include "NonlinearSystemBase.h"
#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <utility>
#include <functional>
#include <numeric>

#ifdef NEML2_ENABLED
#include <ATen/ATen.h>
#include "libmesh/id_types.h"
#include "libmesh/petsc_solver_exception.h"
#include "neml2/csrc/aoti/Exception.h"

// torch::cuda::synchronize() and torch::xpu::synchronize() (declared in <torch/cuda.h> and
// <torch/xpu.h>, defined in libtorch) do a full device synchronization -- see deviceSynchronize().
// We cannot include those headers here: they live under torch/csrc/api/include (not necessarily on
// MOOSE's include path), and the lower-level c10/cuda sync headers transitively include
// <cuda_runtime.h>, which is not on the include path either. Forward-declare the stable frontend
// symbols instead; they are resolved from libtorch (always linked) and are present even in a
// CPU-only torch, where deviceSynchronize() never reaches the calls.
namespace torch
{
namespace cuda
{
void synchronize(int64_t device_index);
}
namespace xpu
{
void synchronize(int64_t device_index);
}
}

// parseLag / lagName / contains are shared with NEML2Action and live in NEML2Utils so the NEML2
// unity build does not see duplicate definitions.
using NEML2Utils::contains;
using NEML2Utils::lagName;
using NEML2Utils::parseLag;
#endif

registerMooseObject("MooseApp", NEML2ModelExecutor);

InputParameters
NEML2ModelExecutor::actionParams()
{
  auto params = emptyInputParameters();
  params.addParam<bool>(
      "manage_state_advance",
      false,
      "Keep state and forces on the device and advance them to old state and old forces without a "
      "roundtrip through MOOSE materials. State is advanced only after a successful timestep.");
  params.addParam<bool>(
      "dump_inputs_on_failure",
      false,
      "When a NEML2 constitutive solve fails (recoverable convergence failure), serialize the "
      "input "
      "tensors to a per-rank TorchScript file '<model>_count<c>_rank<r>.pt' (c is a persistent "
      "failure counter). The file can be loaded offline with torch.jit.load to re-evaluate the "
      "model "
      "on the failing batch, independently of MOOSE.");
  return params;
}

InputParameters
NEML2ModelExecutor::validParams()
{
  auto params = NEML2ModelInterface<GeneralUserObject>::validParams();
  params += NEML2ModelExecutor::actionParams();
  params.addClassDescription("Execute the specified NEML2 model");

  params.addRequiredParam<UserObjectName>(
      "batch_index_generator",
      "The NEML2BatchIndexGenerator used to generate the element-to-batch-index map.");
  params.addParam<std::vector<UserObjectName>>(
      "gatherers",
      {},
      "List of MOOSE*ToNEML2 user objects gathering MOOSE data as NEML2 input variables");
  params.addParam<std::vector<UserObjectName>>(
      "state_initializers",
      {},
      "List of MOOSE*ToNEML2 user objects gathering initial values for device-managed state");
  params.addParam<std::vector<UserObjectName>>(
      "output_initializers",
      {},
      "List of MOOSE*ToNEML2 user objects gathering the t == 0 initial value of output material "
      "properties. Gathered independently of manage_state_advance; a gatherer may also appear in "
      "state_initializers, in which case one gather serves both the device old state and the "
      "output "
      "material initialization.");
  params.addParam<std::vector<UserObjectName>>(
      "param_gatherers",
      {},
      "List of MOOSE*ToNEML2 user objects gathering MOOSE data as NEML2 model parameters");

  // The executor evaluates on EXEC_LINEAR (residual), EXEC_NONLINEAR (Jacobian), and timestep end
  // to stage on-device state until the timestep is known to be accepted.
  ExecFlagEnum execute_options = MooseUtils::getDefaultExecFlagEnum();
  execute_options = {EXEC_INITIAL, EXEC_LINEAR, EXEC_NONLINEAR, EXEC_TIMESTEP_END};
  params.set<ExecFlagEnum>("execute_on") = execute_options;

  return params;
}

NEML2ModelExecutor::NEML2ModelExecutor(const InputParameters & params)
  : NEML2ModelInterface<GeneralUserObject>(params)
#ifdef NEML2_ENABLED
    ,
    _batch_index_generator(getUserObject<NEML2BatchIndexGenerator>("batch_index_generator")),
    _manage_state_advance(getParam<bool>("manage_state_advance")),
    _dump_inputs_on_failure(getParam<bool>("dump_inputs_on_failure")),
    _output_ready(false),
    // No derivative retained yet -> nothing stale; the retriever's undefined-derivative path (zero
    // fill) covers the first steps. Only an actual batch resize (meshChanged) makes it invalid.
    _derivative_valid(true),
    _state_vars(declareRestartableData<std::map<std::string, at::Tensor>>("state_vars")),
    _pending_state_vars(
        declareRestartableData<std::map<std::string, at::Tensor>>("pending_state_vars")),
    _state_batch_indices(declareRestartableData<NEML2BatchIndexGenerator::StateBatchIndexMap>(
        "state_batch_indices")),
    _pending_state_batch_indices(
        declareRestartableData<NEML2BatchIndexGenerator::StateBatchIndexMap>(
            "pending_state_batch_indices")),
    _pending_state_t_step(declareRestartableData<int>("pending_state_t_step", 0)),
    _state_committed(declareRestartableData<bool>("state_committed", false)),
    _state_remap_pending(false),
    _error_message(""),
    _num_failed_dumps(0)
#endif
{
#ifdef NEML2_ENABLED
  validateModel();

  // add user object dependencies by name (the UOs do not need to exist yet for this)
  for (const auto & gatherer_name : getParam<std::vector<UserObjectName>>("gatherers"))
    _depend_uo.insert(gatherer_name);
  for (const auto & gatherer_name : getParam<std::vector<UserObjectName>>("state_initializers"))
    _depend_uo.insert(gatherer_name);
  for (const auto & gatherer_name : getParam<std::vector<UserObjectName>>("output_initializers"))
    _depend_uo.insert(gatherer_name);
  for (const auto & gatherer_name : getParam<std::vector<UserObjectName>>("param_gatherers"))
    _depend_uo.insert(gatherer_name);
#endif
}

#ifdef NEML2_ENABLED
void
NEML2ModelExecutor::initialSetup()
{
  // deal with user object provided inputs
  for (const auto & gatherer_name : getParam<std::vector<UserObjectName>>("gatherers"))
  {
    // gather coupled user objects late to ensure they are constructed. Do not add them as
    // dependencies (that's already done in the constructor).
    const auto & uo = getUserObjectByName<MOOSEToNEML2>(gatherer_name, /*is_dependency=*/false);

    // there's no need to gather old values if we're managing state advance
    const auto [base_name, lag] = parseLag(uo.NEML2Name());
    if (_manage_state_advance && lag > 0)
      paramError("gatherers",
                 "The gatherer for old variable `",
                 uo.NEML2Name(),
                 "` is not needed when `manage_state_advance = true`.");

    addGatheredVariable(gatherer_name, uo.NEML2Name());
    _gatherers.push_back(&uo);
  }

  for (const auto & gatherer_name : getParam<std::vector<UserObjectName>>("state_initializers"))
  {
    const auto & uo = getUserObjectByName<MOOSEToNEML2>(gatherer_name, /*is_dependency=*/false);
    const auto [base_name, lag] = parseLag(uo.NEML2Name());
    if (!_manage_state_advance || lag == 0)
      paramError("state_initializers",
                 "The state initializer target `",
                 uo.NEML2Name(),
                 "` must be an old variable with manage_state_advance = true.");
    _state_initializers.push_back(&uo);
  }

  for (const auto & gatherer_name : getParam<std::vector<UserObjectName>>("output_initializers"))
  {
    const auto & uo = getUserObjectByName<MOOSEToNEML2>(gatherer_name, /*is_dependency=*/false);
    // The gatherer targets the lag-1 old variable (it is shared with the state initializer), but an
    // output initial condition is keyed by the un-lagged output name, which is what a retriever
    // requests. Require an actual model output so a misconfiguration is caught here rather than
    // silently never matching a retriever.
    const auto [base_name, _] = parseLag(uo.NEML2Name());
    if (!contains(model().output_names(), base_name))
      paramError("output_initializers",
                 "The output initializer target `",
                 uo.NEML2Name(),
                 "` does not name a model output.");
    _output_initializers.push_back(&uo);
  }

  // deal with user object provided model parameters
  for (const auto & gatherer_name : getParam<std::vector<UserObjectName>>("param_gatherers"))
  {
    const auto & uo = getUserObjectByName<MOOSEToNEML2>(gatherer_name, /*is_dependency=*/false);
    addGatheredParameter(gatherer_name, uo.NEML2Name());
    _param_gatherers.push_back(&uo);
  }

  // A NEML2 order-0 input that is ALSO a model output is an in-place-updated unknown (e.g. an
  // ImplicitUpdate initial guess with no old counterpart). Such an input, if gathered, would read
  // its own stale output material -- the previous converged step's value -- as the "current"
  // initial guess, warm-starting a rate-like unknown from a value that can prevent the return-map
  // Newton solve from converging. NEML2Action skips the default gatherer for these, so here we
  // cold-start each at a base-shaped zero (broadcast over the batch) injected on every evaluation.
  // An input the user mapped explicitly IS gathered, so the !gathered guard leaves that override
  // untouched.
  {
    const auto & in_names = model().input_names();
    const auto & out_names = model().output_names();
    const auto opts = at::TensorOptions().dtype(at::kDouble).device(device());
    for (const auto i : index_range(in_names))
      if (parseLag(in_names[i]).second == 0 && contains(out_names, in_names[i]) &&
          !_gathered_variable_names.count(in_names[i]))
        _zero_seed_vars[in_names[i]] = at::zeros(inputEntryShape(i), opts);
  }

  // iterate over set of required inputs and error out if we find one that is not provided
  for (const auto & iname : model().input_names())
  {
    // if tensors are kept on device, we are not going to gather old values from moose
    if (_manage_state_advance && parseLag(iname).second > 0)
      continue;
    // in-place-updated unknowns are cold-started at zero by the executor, not gathered
    if (_zero_seed_vars.count(iname))
      continue;
    if (!_gathered_variable_names.count(iname))
      paramError("gatherers", "The required model input `", iname, "` is not gathered");
  }

  // The retrievers are constructed by now, so the requested derivative pairs are known
  for (const auto & [y, dy] : _retrieved_derivatives)
    for (const auto & [x, _] : dy)
    {
      _derivative_specs.push_back(y + ":" + x);
      if (neml2DerivativeIsSubBatched(model(), y, x))
        _sub_batched_layouts.emplace(std::make_pair(y, x), derivativeLayout(y, x));
    }

  // Keep track of stateful (old) variables if manage_state_advance is true. NEML2 v3's eager
  // runtime requires every declared input to be present on each call (unlike v2, which silently
  // zeroed undefined inputs), so we seed each lagged state variable with a zero tensor of one batch
  // entry's (*sub_batch, *base) shape
  // (the correct initial "old" value; it broadcasts over the batch). After each converged step
  // advanceState() overwrites these with the cached current values.
  if (_manage_state_advance)
  {
    const auto & in_names = model().input_names();
    const auto opts = at::TensorOptions().dtype(at::kDouble).device(device());
    for (const auto i : index_range(in_names))
      if (parseLag(in_names[i]).second > 0 && !_state_vars.count(in_names[i]))
        _state_vars[in_names[i]] = at::zeros(inputEntryShape(i), opts);
  }
}

std::vector<int64_t>
NEML2ModelExecutor::inputEntryShape(std::size_t i) const
{
  std::vector<int64_t> shape = model().input_sub_batch_shapes()[i];
  const auto & base = model().input_base_shapes()[i];
  shape.insert(shape.end(), base.begin(), base.end());
  return shape;
}

void
NEML2ModelExecutor::reshapeSubBatchedInputs()
{
  const auto & in_names = model().input_names();
  for (const auto i : index_range(in_names))
  {
    // Only gathered inputs arrive flattened; zero seeds and on-device state are already full-shape.
    if (model().input_sub_batch_shapes()[i].empty() || !_gathered_variable_names.count(in_names[i]))
      continue;
    auto it = _in.find(in_names[i]);
    if (it == _in.end())
      continue;
    const auto shape = inputEntryShape(i);
    const auto l = std::accumulate(shape.begin(), shape.end(), int64_t(1), std::multiplies<>());
    auto & val = it->second;
    // At the initial evaluation an old RealEigenVector property is still empty; like a plain old
    // value, it starts at zero.
    if (_t_step == 0 && val.dim() == 2 && val.size(1) == 0)
    {
      val = at::zeros(shape, val.options());
      continue;
    }
    if (val.dim() != 2 || val.size(1) != l)
      mooseError("NEML2 input '",
                 in_names[i],
                 "' is sub-batched with (sub_batch, base) shape ",
                 at::IntArrayRef(shape),
                 ", so it needs ",
                 l,
                 " values per quadrature point, but MOOSE provided a tensor of shape ",
                 val.sizes(),
                 ". Check the length of the RealEigenVector property that supplies it (e.g. "
                 "the material in initialize_output_values).");
    std::vector<int64_t> full{val.size(0)};
    full.insert(full.end(), shape.begin(), shape.end());
    val = val.reshape(full);
  }
}

std::size_t
NEML2ModelExecutor::batchNdim() const
{
  std::size_t ndim = 1;
  const auto & in_names = model().input_names();
  for (const auto i : index_range(in_names))
    if (const auto it = _in.find(in_names[i]); it != _in.end() && it->second.defined())
    {
      const auto entry_ndim = inputEntryShape(i).size();
      if (const auto dim = static_cast<std::size_t>(it->second.dim()); dim > entry_ndim)
        ndim = std::max(ndim, dim - entry_ndim);
    }
  return ndim;
}

void
NEML2ModelExecutor::checkOutputShapes() const
{
  const auto batch_ndim = batchNdim();
  const auto & out_names = model().output_names();
  for (const auto i : index_range(out_names))
  {
    // A derivative inherits the axes of its output, so an output needs the check even if only its
    // derivatives are retrieved
    const auto & y = out_names[i];
    if (!_retrieved_outputs.count(y) && !_retrieved_derivatives.count(y) &&
        !_retrieved_parameter_derivatives.count(y))
      continue;
    const auto it = _out.find(y);
    if (it == _out.end() || !it->second.defined())
      continue;
    const auto expected = batch_ndim + model().output_sub_batch_shapes()[i].size() +
                          model().output_base_shapes()[i].size();
    if (static_cast<std::size_t>(it->second.dim()) > expected)
      mooseError("NEML2 output '",
                 out_names[i],
                 "' was returned with shape ",
                 it->second.sizes(),
                 ", which has a sub-batch axis the model did not report. On the eager runtime "
                 "NEML2 knows sub-batch extents only from the NEML2 input file: declare them in "
                 "[Settings]/example_batch_shape, e.g. `x~1 = '(1; 4)'` for a variable x~1 with 4 "
                 "sites.");
  }
}

void
NEML2ModelExecutor::checkDerivativeShapes() const
{
  const auto batch_ndim = static_cast<int64_t>(batchNdim());
  for (const auto & [yx, layout] : _sub_batched_layouts)
  {
    const auto & [y, x] = yx;
    const auto & block = libmesh_map_find(libmesh_map_find(_retrieved_derivatives, y), x);
    if (!block.defined())
      continue;
    const auto ndim = static_cast<int64_t>(layout.ndim);
    const auto entry = layout.rows * layout.cols;
    // The block is (*batch, *entry) or, when it does not depend on the batch, (*entry).
    const auto lead = block.dim() - ndim;
    const bool ok = (lead == 0 || lead == batch_ndim) &&
                    c10::multiply_integers(block.sizes().slice(lead)) == entry;
    if (!ok)
      mooseError("The NEML2 derivative of '",
                 y,
                 "' with respect to '",
                 x,
                 "' was returned with shape ",
                 block.sizes(),
                 ", which does not match its '",
                 layout.form,
                 "' block form (",
                 layout.rows,
                 " x ",
                 layout.cols,
                 " values per batch entry).");
  }
}

NEML2DerivativeLayout
NEML2ModelExecutor::derivativeLayout(const std::string & y, const std::string & x) const
{
  return neml2DerivativeLayout(model(), y, x);
}

int64_t
NEML2ModelExecutor::outputEntrySize(const std::string & y) const
{
  const auto & names = model().output_names();
  const auto i = std::distance(names.begin(), std::find(names.begin(), names.end(), y));
  if (i == static_cast<std::ptrdiff_t>(names.size()))
    mooseError("Trying to retrieve a non-existent NEML2 output variable '", y, "'.");
  int64_t size = 1;
  for (const auto s : model().output_sub_batch_shapes()[i])
    size *= s;
  for (const auto s : model().output_base_shapes()[i])
    size *= s;
  return size;
}

bool
NEML2ModelExecutor::hasBatchSpan(dof_id_type elem_id) const
{
  return _batch_index_generator.hasBatchSpan(elem_id);
}

bool
NEML2ModelExecutor::hasSideBatchSpan(const NEML2BatchIndexGenerator::ElemSide & elem_side) const
{
  return _batch_index_generator.hasSideBatchSpan(elem_side);
}

NEML2BatchIndexGenerator::BatchSpan
NEML2ModelExecutor::getBatchSpan(dof_id_type elem_id) const
{
  return _batch_index_generator.getBatchSpan(elem_id);
}

NEML2BatchIndexGenerator::BatchSpan
NEML2ModelExecutor::getSideBatchSpan(const NEML2BatchIndexGenerator::ElemSide & elem_side) const
{
  return _batch_index_generator.getSideBatchSpan(elem_side);
}

std::string
NEML2ModelExecutor::inputForMaterialProperty(const std::string & prop_name) const
{
  std::string input;
  // The caller can query the mappings during initialSetup before this executor has initialized.
  for (const auto & name : getParam<std::vector<UserObjectName>>("gatherers"))
  {
    const auto & gatherer = getUserObjectByName<MOOSEToNEML2>(name, /*is_dependency=*/false);
    if (parseLag(gatherer.NEML2Name()).second != 0)
      continue;

    const auto & params = dynamic_cast<const MooseObject &>(gatherer).parameters();
    auto matches = [&](const std::string & param)
    {
      return params.have_parameter<MaterialPropertyName>(param) && params.isParamValid(param) &&
             params.get<MaterialPropertyName>(param) == prop_name;
    };
    const bool host_material = params.have_parameter<MooseEnum>("quantity_type") &&
                               params.get<MooseEnum>("quantity_type") == "MATERIAL" &&
                               params.have_parameter<std::string>("from_moose") &&
                               params.get<std::string>("from_moose") == prop_name;
    if (host_material || matches("from_moose") || matches("primary_from_moose") ||
        matches("neighbor_from_moose"))
    {
      if (!input.empty() && input != gatherer.NEML2Name())
        throw MooseException("NEML2 executor '",
                             this->name(),
                             "' gathers material property '",
                             prop_name,
                             "' for more than one current input.");
      input = gatherer.NEML2Name();
    }
  }
  return input;
}

bool
NEML2ModelExecutor::hasHistory() const
{
  const auto & inputs = model().input_names();
  return std::any_of(
      inputs.begin(), inputs.end(), [](const auto & input) { return parseLag(input).second > 0; });
}

void
NEML2ModelExecutor::checkTrialJump(const at::Tensor & local_jump) const
{
  const auto rows = static_cast<int64_t>(_batch_index_generator.getBatchIndex());
  if (!local_jump.defined() || local_jump.sizes() != at::IntArrayRef({rows, 3}) ||
      local_jump.scalar_type() != at::kDouble)
    throw MooseException(
        "NEML2 trial jump for executor '", name(), "' must be Float64 [batch, 3].");
}

const at::Tensor &
NEML2ModelExecutor::gatheredTrialInput(const std::string & jump_input) const
{
  const auto rows = static_cast<int64_t>(_batch_index_generator.getBatchIndex());
  const auto original = _in.find(jump_input);
  if (original == _in.end() || !original->second.defined() || original->second.dim() == 0 ||
      original->second.size(-1) != 3 || original->second.numel() != rows * 3)
    throw MooseException("NEML2 executor '",
                         name(),
                         "' has no compatible gathered vector for trial input '",
                         jump_input,
                         "'.");
  return original->second;
}

std::pair<at::Tensor, at::Tensor>
NEML2ModelExecutor::evaluateTrial(const std::string & jump_input,
                                  const std::string & traction_output,
                                  const at::Tensor & local_jump) const
{
  checkTrialJump(local_jump);
  const auto rows = static_cast<int64_t>(_batch_index_generator.getBatchIndex());
  const auto cpu_double = at::TensorOptions().device(at::kCPU).dtype(at::kDouble);
  if (rows == 0)
    return {at::empty({0, 3}, cpu_double), at::empty({0, 3, 3}, cpu_double)};

  gatheredTrialInput(jump_input);

  try
  {
    const NEML2Utils::ScopedNumThreads scoped_threads(neml2NumThreads());
    const NEML2Utils::ScopedDefaultDtype scoped_dtype;
    std::map<std::string, at::Tensor> inputs;
    // Each trial owns its tensors so a model's in-place updates cannot change the old state
    // or the gathered data used by the next trial.
    for (const auto & [key, value] : _in)
    {
      const auto input =
          key == jump_input ? local_jump.to(value.options()).reshape(value.sizes()) : value;
      inputs.emplace(key, input.defined() ? input.clone() : input);
    }
    const auto [outputs, derivatives] =
        model().jacobian(inputs, {traction_output + ":" + jump_input});
    const auto output = outputs.find(traction_output);
    const auto derivative_row = derivatives.find(traction_output);
    if (output == outputs.end() || derivative_row == derivatives.end())
      throw MooseException("Missing traction or derivative for output '", traction_output, "'.");
    const auto derivative = derivative_row->second.find(jump_input);
    if (derivative == derivative_row->second.end())
      throw MooseException(
          "Missing derivative of '", traction_output, "' with respect to '", jump_input, "'.");

    const auto as_cpu_batch = [&](const at::Tensor & tensor, bool jacobian)
    {
      if (!tensor.defined() || tensor.dim() < (jacobian ? 2 : 1) || tensor.size(-1) != 3 ||
          (jacobian && tensor.size(-2) != 3))
        throw MooseException("Unexpected NEML2 trial traction or jump derivative shape.");
      const auto width = jacobian ? 9 : 3;
      if (tensor.numel() != width && tensor.numel() != rows * width)
        throw MooseException("Unexpected NEML2 trial traction or jump derivative batch size.");
      const auto batch = tensor.numel() / width;
      const auto cpu = tensor.to(cpu_double);
      return jacobian ? cpu.reshape({batch, 3, 3}).expand({rows, 3, 3}).contiguous()
                      : cpu.reshape({batch, 3}).expand({rows, 3}).contiguous();
    };
    auto traction = as_cpu_batch(output->second, false);
    auto tangent = as_cpu_batch(derivative->second, true);
#ifndef NDEBUG
    const auto published = _retrieved_outputs.find(traction_output);
    const auto published_row = _retrieved_derivatives.find(traction_output);
    if (_output_ready && published != _retrieved_outputs.end() && published->second.defined() &&
        published_row != _retrieved_derivatives.end() &&
        at::equal(local_jump.to(cpu_double),
                  gatheredTrialInput(jump_input).to(cpu_double).reshape({rows, 3})))
    {
      const auto published_tangent = published_row->second.find(jump_input);
      mooseAssert(at::allclose(traction, as_cpu_batch(published->second, false)),
                  "NEML2 baseline trial traction differs from the published traction.");
      if (published_tangent != published_row->second.end() && published_tangent->second.defined())
        mooseAssert(at::allclose(tangent, as_cpu_batch(published_tangent->second, true)),
                    "NEML2 baseline trial tangent differs from the published tangent.");
    }
#endif
    return {std::move(traction), std::move(tangent)};
  }
  catch (const std::exception & e)
  {
    throw MooseException("NEML2 trial evaluation in executor '", name(), "' failed: ", e.what());
  }
}

void
NEML2ModelExecutor::publishTrial(const std::string & jump_input,
                                 const at::Tensor & local_jump,
                                 const at::Tensor & replace_rows)
{
  checkTrialJump(local_jump);
  const auto rows = static_cast<int64_t>(_batch_index_generator.getBatchIndex());
  if (!replace_rows.defined() || replace_rows.sizes() != at::IntArrayRef({rows}) ||
      replace_rows.scalar_type() != at::kBool)
    throw MooseException("NEML2 trial rows for executor '", name(), "' must be Bool [batch].");
  if (rows == 0)
    return;

  gatheredTrialInput(jump_input);
  auto & gathered = _in[jump_input];
  const auto sizes = gathered.sizes().vec();
  const auto options = gathered.options();
  // Rows outside the trial keep the gathered jump
  gathered = at::where(replace_rows.to(options.device()).unsqueeze(-1),
                       local_jump.to(options),
                       gathered.reshape({rows, 3}))
                 .reshape(sizes)
                 .contiguous();

  const NEML2Utils::ScopedNumThreads scoped_threads(neml2NumThreads());
  const NEML2Utils::ScopedDefaultDtype scoped_dtype;
  const bool compute_derivative = !_retrieved_derivatives.empty();
  if (!solve(compute_derivative))
  {
    // finalize() has already run for this update and will not see the failure, so the caller
    // handles it; the flag is cleared to leave the executor as finalize() left it
    _error = false;
    throw MooseException(
        "NEML2 trial publication in executor '", name(), "' failed: ", _error_message);
  }
  extractOutputs(compute_derivative);
}

void
NEML2ModelExecutor::addGatheredVariable(const UserObjectName & gatherer_name,
                                        const std::string & var)
{
  if (_gathered_variable_names.count(var))
    paramError("gatherers",
               "The NEML2 input variable `",
               var,
               "` gathered by UO '",
               gatherer_name,
               "' is already gathered by another gatherer.");
  _gathered_variable_names.insert(var);
}

void
NEML2ModelExecutor::addGatheredParameter(const UserObjectName & gatherer_name,
                                         const std::string & param)
{
  if (_gathered_parameter_names.count(param))
    paramError("param_gatherers",
               "The NEML2 model parameter `",
               param,
               "` gathered by UO '",
               gatherer_name,
               "' is already gathered by another gatherer.");
  _gathered_parameter_names.insert(param);
}

void
NEML2ModelExecutor::initialize()
{
  _output_ready = false;
  _error = false;
  _error_message.clear();
}

void
NEML2ModelExecutor::meshChanged()
{
  _output_ready = false;
  // The element-to-batch-index map is regenerated on a mesh change, resizing the batch. The
  // retained input derivative is now stale (sized to the old batch); invalidate it so execute()
  // recomputes it before any retriever reads it.
  _derivative_valid = false;
  if (_manage_state_advance)
    _state_remap_pending = true;
}

void
NEML2ModelExecutor::execute()
{
  // Ranks with no local batch have no inputs, outputs, or state to advance.
  if (_batch_index_generator.isEmpty())
    return;

  // A larger timestep number proves that the previous trial was accepted. A cutback retries the
  // same timestep number, so it replaces the pending trial without modifying committed old state.
  if (_manage_state_advance && !_pending_state_vars.empty() && _t_step > _pending_state_t_step)
    commitState();

  if (_state_remap_pending && !_batch_index_generator.isOutdated())
    remapState();

  // Nothing to recompute at timestep end: values and derivatives are retained from solve(). Stage
  // the converged trial here; it is committed only when MOOSE advances to the next timestep.
  if (_current_execute_flag == EXEC_TIMESTEP_END)
  {
    if (_manage_state_advance && !_state_remap_pending && !_batch_index_generator.isEmpty() &&
        _fe_problem.solverSystemConverged(/*sys_num=*/0))
      advanceState();
    return;
  }

  // Pin libtorch's intra-op thread count to this model's setting for the duration of the
  // evaluation, then restore it. MOOSE runs its element loops with libMesh threads and sets
  // libtorch to the same count (usually 1) globally; the NEML2 batched solve is a different
  // workload and may want a different count, controlled independently via the 'num_threads'
  // parameter.
  const NEML2Utils::ScopedNumThreads scoped_threads(neml2NumThreads());

  // MOOSE drives NEML2 exclusively in Float64; force the libtorch default dtype to Float64 around
  // the evaluation so any default-dtype-dependent tensor created while the model runs is Float64.
  const NEML2Utils::ScopedDefaultDtype scoped_dtype;

  fillInputs();

  {
    // Compute input derivatives whenever a consumer retrieves one. Kokkos residual-and-Jacobian
    // assembly can execute this user object only on EXEC_LINEAR, before the Jacobian pass, so a
    // derivative retriever must receive a current tangent from that evaluation. Models without a
    // derivative consumer remain on the value-only path.
    //
    // Also recompute when the retained input derivative is no longer valid for the current batch
    // (e.g. after a mesh change resized the batch); otherwise a residual sweep would reuse a stale,
    // wrongly-sized derivative tensor and a retriever would index out of range.
    // Skip it when no object retrieves an input derivative, so that a cpp-aoti artifact compiled
    // without derivative graphs can be evaluated.
    const bool compute_derivative = !_retrieved_derivatives.empty();
    auto success = solve(compute_derivative);
    if (success)
    {
      extractOutputs(compute_derivative);
      if (compute_derivative)
        _derivative_valid = true;
    }
  }
}

void
NEML2ModelExecutor::deviceSynchronize()
{
  if (device().is_cuda())
    torch::cuda::synchronize(device().index());
  else if (device().is_xpu())
    torch::xpu::synchronize(device().index());
}

void
NEML2ModelExecutor::fillInputs()
{
  TIME_SECTION("NEML2::fillInputs", 1, "Gathering NEML2 inputs and copying them to the device");
  try
  {
    // Retain the last gather for trial evaluations until the next ordinary model update.
    if (!_manage_state_advance)
      _in.clear();
    for (const auto & uo : _gatherers)
      uo->insertInto(_in);
    if (_manage_state_advance && !_state_committed)
      for (const auto & uo : _state_initializers)
      {
        uo->insertInto(_state_vars);
        // A sub-batched initial value arrives flattened, (batch, L): restore its entry shape
        const auto & in_names = model().input_names();
        const auto i = std::distance(
            in_names.begin(), std::find(in_names.begin(), in_names.end(), uo->NEML2Name()));
        if (i == static_cast<std::ptrdiff_t>(in_names.size()) ||
            model().input_sub_batch_shapes()[i].empty())
          continue;
        auto & val = libmesh_map_find(_state_vars, uo->NEML2Name());
        auto full = inputEntryShape(i);
        full.insert(full.begin(), val.size(0));
        val = val.reshape(full);
      }
    for (const auto & uo : _param_gatherers)
      uo->insertInto(_model_params);
    reshapeSubBatchedInputs();

    // Output material initial conditions are needed only at t == 0, when a retriever seeds its
    // output material property (moose_material_property_init) before the first solve has produced
    // an output. Gather them here so they are ready for the retrievers in the same evaluation pass
    // (fillInputs runs before the material compute that calls getOutputInitializer). Keyed by the
    // un-lagged output name and placed on the output device, matching how retrievers read outputs.
    // This is independent of manage_state_advance and of the device old-state seeding above, so one
    // shared gatherer can serve both without either role disturbing the other.
    if (_t_step == 0)
    {
      _output_init_tensors.clear();
      for (const auto & uo : _output_initializers)
      {
        const auto base_name = parseLag(uo->NEML2Name()).first;
        _output_init_tensors[base_name] = uo->gatheredData().to(output_device()).contiguous();
      }
    }

    // Cold-start in-place-updated unknowns at zero (see initialSetup): a base-shaped zero broadcast
    // over the batch, re-injected on every evaluation so the return-map initial guess is 0 each
    // nonlinear iteration rather than the stale previous output value.
    for (const auto & [name, val] : _zero_seed_vars)
      _in[name] = val;

    if (_manage_state_advance)
      for (const auto & [name, val] : _state_vars)
        if (val.defined())
          _in[name] = val;

    // Check if the trailing dimensions of a tensor match the expected base shape
    // (verifying that all dimensions after the batch dimensions match).
    auto trailing_shape_matches =
        [](const at::Tensor & tensor, const std::vector<int64_t> & base_shape)
    {
      const auto base_dim = static_cast<int64_t>(base_shape.size());
      if (tensor.dim() < base_dim)
        return false;
      for (const auto d : make_range(base_dim))
        if (tensor.size(tensor.dim() - base_dim + d) != base_shape[d])
          return false;
      return true;
    };

    // Infer the active 2D batch shape [nelem, nqp] from input tensors (_in).
    // Kokkos GPU execution uses a 2D batch layout [nelem, nqp]. We inspect the inputs to find
    // one whose leading dimensions (excluding its base shape) form this 2D batch.
    std::optional<std::pair<int64_t, int64_t>> active_batch_shape;
    const auto & in_names = model().input_names();
    // Per-entry shapes (*sub_batch, *base), so that sub-batch axes are not taken for batch axes
    std::vector<std::vector<int64_t>> in_shapes;
    for (const auto i : index_range(in_names))
      in_shapes.push_back(inputEntryShape(i));
    for (const auto i : index_range(in_names))
    {
      const auto it = _in.find(in_names[i]);
      if (it == _in.end() || !it->second.defined())
        continue;

      const auto & tensor = it->second;
      const auto & base_shape = in_shapes[i];
      if (!trailing_shape_matches(tensor, base_shape))
        continue;

      const auto base_dim = static_cast<int64_t>(base_shape.size());
      if (tensor.dim() - base_dim == 2)
      {
        active_batch_shape = {tensor.size(0), tensor.size(1)};
        break;
      }
    }

    // Match a flat gathered batch to the active element-QP layout only when its complete shape
    // agrees with the model's expected base shape.
    auto reshape_flat_batch =
        [&](const at::Tensor & tensor, const std::vector<int64_t> & base_shape)
    {
      if (active_batch_shape)
      {
        const auto base_dim = static_cast<int64_t>(base_shape.size());
        const auto [nelem, nqp] = *active_batch_shape;
        if (tensor.dim() == base_dim + 1 && tensor.size(0) == nelem * nqp &&
            trailing_shape_matches(tensor, base_shape))
        {
          std::vector<int64_t> reshaped_shape = {nelem, nqp};
          reshaped_shape.insert(reshaped_shape.end(), base_shape.begin(), base_shape.end());
          return tensor.reshape(reshaped_shape);
        }
      }
      return tensor;
    };

    // Send input variables to the compute device, reshaping flat gathered inputs to match any
    // element-QP batch inferred from an FE-interpolated input.
    for (const auto i : index_range(in_names))
    {
      const auto it = _in.find(in_names[i]);
      if (it != _in.end() && it->second.defined())
        it->second = reshape_flat_batch(it->second, in_shapes[i]);
    }
    for (auto & [var, val] : _in)
      val = val.to(device());

    // Push model parameters to the compute device with the same batch-layout normalization.
    const auto & param_shapes = model().parameter_base_shapes();
    for (auto & [pname, pval] : _model_params)
    {
      const auto param_it = param_shapes.find(pname);
      if (param_it != param_shapes.end())
        pval = reshape_flat_batch(pval, param_it->second);
      model().set_parameter(pname, pval.to(device()));
    }
    _model_params.clear();

    // The H2D copies above are asynchronous on CUDA; block so this phase's time reflects the
    // transfer rather than leaking into the next synchronization point.
    deviceSynchronize();
  }
  catch (std::exception & e)
  {
    mooseError("An error occurred while filling inputs for the NEML2 model. Error message:\n",
               e.what(),
               NEML2Utils::NEML2_help_message);
  }
}

void
NEML2ModelExecutor::advanceState()
{
  if (!_manage_state_advance || _t_step == 0)
    return;

  _pending_state_vars.clear();
  for (const auto & [name, val] : _state_vars)
  {
    const auto [base_name, lag] = parseLag(name);
    mooseAssert(lag > 0, "Invalid lag for a stateful variable");
    // The value that feeds "base~lag" next step is the current "base~(lag-1)" (which is "base"
    // itself for lag == 1). Prefer an output because a model may update an input in place.
    // Save a separate copy because gathered input tensors are rewritten during later evaluations.
    // Without clone(), the old state would share storage with the current value and be overwritten.
    const auto curr_name = lagName(base_name, lag - 1);
    if (_out.count(curr_name))
      _pending_state_vars[name] = _out.at(curr_name).clone();
    else if (_in.count(curr_name))
      _pending_state_vars[name] = _in.at(curr_name).clone();
    else
      mooseError("Failed to find cached value for old variable: ", name);
  }

  _pending_state_batch_indices = _batch_index_generator.getStateBatchIndexMap();
  _pending_state_t_step = _t_step;
}

void
NEML2ModelExecutor::commitState()
{
  _state_vars = std::move(_pending_state_vars);
  _state_batch_indices = std::move(_pending_state_batch_indices);
  _pending_state_vars.clear();
  _pending_state_batch_indices.clear();
  _state_committed = true;
}

void
NEML2ModelExecutor::remapState()
{
  const auto new_indices = _batch_index_generator.getStateBatchIndexMap();

  // Before the first state advance, state variables are base-shaped zeros that NEML2 broadcasts.
  // There is no committed batch to remap yet.
  if (!_state_committed || _state_vars.empty())
  {
    _state_remap_pending = false;
    return;
  }

  using StateKey = NEML2BatchIndexGenerator::ElemSide;
  std::map<std::size_t, StateKey> old_offsets;
  std::map<std::size_t, StateKey> new_offsets;
  for (const auto & [key, offset] : _state_batch_indices)
    old_offsets[offset] = key;
  for (const auto & [key, offset] : new_indices)
    new_offsets[offset] = key;

  const auto batchSize =
      [](const auto & offsets, const std::size_t offset, const std::size_t total_batch_size)
  {
    const auto next = offsets.upper_bound(offset);
    return next == offsets.end() ? total_batch_size - offset : next->first - offset;
  };

  const auto & input_names = model().input_names();
  const auto & input_shapes = model().input_base_shapes();
  const auto new_batch_size = _batch_index_generator.getBatchIndex();
  for (auto & [name, state] : _state_vars)
  {
    const auto name_it = std::find(input_names.begin(), input_names.end(), name);
    mooseAssert(name_it != input_names.end(), "State variable is not a model input");
    const auto base_ndim =
        static_cast<int64_t>(input_shapes[std::distance(input_names.begin(), name_it)].size());
    if (state.dim() == base_ndim)
      continue;
    mooseAssert(state.dim() == base_ndim + 1, "State variable has an unexpected batch shape");

    const auto old_batch_size = state.size(0);
    auto sizes = state.sizes().vec();
    sizes[0] = new_batch_size;
    auto remapped = state.new_zeros(sizes);

    for (auto new_it = new_indices.begin(); new_it != new_indices.end(); ++new_it)
    {
      const auto old_it = _state_batch_indices.find(new_it->first);
      if (old_it == _state_batch_indices.end())
        continue;

      const auto old_qp = batchSize(old_offsets, old_it->second, old_batch_size);
      const auto new_qp = batchSize(new_offsets, new_it->second, new_batch_size);
      if (old_qp != new_qp)
        mooseError("Cannot remap NEML2 state for element side (",
                   new_it->first.first,
                   ", ",
                   new_it->first.second,
                   ") after its number of quadrature points changed from ",
                   old_qp,
                   " to ",
                   new_qp,
                   ".");

      remapped.narrow(0, new_it->second, new_qp).copy_(state.narrow(0, old_it->second, old_qp));
    }

    state = std::move(remapped);
  }

  _state_batch_indices = new_indices;
  _state_remap_pending = false;
}

bool
NEML2ModelExecutor::solve(bool compute_derivative)
{
  try
  {
    // Evaluate the NEML2 material model. The value is always computed; the (comparatively
    // expensive) derivatives are computed selectively:
    //   - input Jacobian d(output)/d(input): only when MOOSE is assembling the Jacobian (compute_-
    //     derivative). A pure residual evaluation skips it.
    //   - parameter Jacobian d(output)/d(parameter): whenever any object requested it, on EVERY
    //   pass,
    //     because parameter derivatives are consumed as outputs (e.g. inverse-optimization
    //     sensitivities) and must be current whenever they are read.
    // Each of jacobian()/param_jacobian() also returns the value, so we only fall back to the
    // value-only forward() when neither derivative is needed.
    TIME_SECTION("NEML2::solve", 1, "Evaluating the NEML2 model");

    const bool compute_parameter_derivative = !_retrieved_parameter_derivatives.empty();

    if (compute_derivative)
    {
      auto [out, dout_din] = model().jacobian(_in, _derivative_specs);
      _out = std::move(out);
      _dout_din = std::move(dout_din);
    }
    if (compute_parameter_derivative)
    {
      // .first repeats the (identical) outputs; keep only the parameter-derivative blocks.
      auto [out, dout_dparam] = model().param_jacobian(_in);
      _out = std::move(out);
      _dout_dparam = std::move(dout_dparam);
    }
    if (!compute_derivative && !compute_parameter_derivative)
      _out = model().value(_in);

    // NEML2 launches its kernels asynchronously on CUDA; block here so the compute time is
    // attributed to this section instead of leaking into the output D2H copy in extractOutputs().
    deviceSynchronize();
  }
  catch (const neml2::aoti::Exception & e)
  {
    // NEML2 v3 distinguishes recoverable numerical failures (e.g. ConvergenceError: a Newton
    // divergence / max-iters) from non-recoverable ones (FatalError: shape / device / config). A
    // retry can only clear the former -- by cutting the time step -- so a non-recoverable error
    // must hard-fail instead of triggering a futile sequence of time-step cuts.
    if (!e.recoverable())
      mooseError("NEML2 model evaluation failed with a non-recoverable error:\n",
                 e.what(),
                 NEML2Utils::NEML2_help_message);

    _error_message = e.what();
    _error = true;
  }
  catch (const std::exception & e)
  {
    // Not a NEML2 exception -- unexpected; do not silently retry it as a recoverable failure.
    mooseError("NEML2 model evaluation raised an unexpected error:\n",
               e.what(),
               NEML2Utils::NEML2_help_message);
  }

  // NOTE: a failed constitutive update is dumped in finalize(), not here. solve() is skipped on
  // ranks whose local batch is empty (see execute()'s isEmpty() early-return), so any collective
  // placed here would deadlock -- the empty-batch ranks would never reach it. finalize() runs
  // collectively on every rank, so the cross-rank failure counter lives there instead.
  return !_error;
}

std::string
NEML2ModelExecutor::failedInputDumpName(unsigned int count, const std::string & rank_token) const
{
  // Model name for the file; fall back to the object name when the AOTI folder input carries no
  // explicit model name. Sanitize to a safe filename fragment.
  std::string model_name = getParam<std::string>("model");
  if (model_name.empty())
    model_name = name();
  for (auto & c : model_name)
    if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-')
      c = '_';
  return model_name + "_count" + std::to_string(count) + "_rank" + rank_token + ".pt";
}

void
NEML2ModelExecutor::extractOutputs(bool compute_derivative)
{
  TIME_SECTION(
      "NEML2::extractOutputs", 1, "Copying NEML2 outputs and derivatives to the output device");
  try
  {
    // Retrieve outputs on the device requested by their consumers. Transfers use blocking
    // at::Tensor::to calls, so this phase's time reflects the transfer alone.
    // .contiguous() so the consuming NEML2ToMOOSEMaterialProperty can read the batch with a plain
    // per-element memcpy off data_ptr() instead of per-qp at::Tensor ops.
    for (auto & [y, target] : _retrieved_outputs)
      target = _out[y].to(output_device()).contiguous();
    if (!_output_shapes_checked)
    {
      checkOutputShapes();
      _output_shapes_checked = true;
    }

    // clear output unless we need it for on-device state advance
    if (!_manage_state_advance)
      _out.clear();

    // Input derivatives are produced only on Jacobian evaluations (see solve()); a pure residual
    // evaluation leaves the previously retrieved input derivatives untouched -- they are not read
    // until the next Jacobian assembly, and consumers reading them for output at EXEC_TIMESTEP_END
    // see the last Jacobian's value.
    if (compute_derivative)
    {
      // retrieve derivatives J[y][x]
      for (auto & [y, dy] : _retrieved_derivatives)
        for (auto & [x, target] : dy)
        {
          const auto & source = _dout_din[y][x];
          if (source.defined())
            target = source.to(output_device()).contiguous();
        }
      _dout_din.clear();
      checkDerivativeShapes();
    }

    // Parameter derivatives are computed on every pass they are requested (see solve()), so
    // retrieve them whenever any were requested -- they stay current for output/coupling consumers.
    if (!_retrieved_parameter_derivatives.empty())
    {
      // retrieve parameter derivatives P[y][p]
      for (auto & [y, dy] : _retrieved_parameter_derivatives)
        for (auto & [p, target] : dy)
        {
          const auto & source = _dout_dparam[y][p];
          if (source.defined())
            target = source.to(output_device()).contiguous();
        }
      _dout_dparam.clear();
    }
  }
  catch (std::exception & e)
  {
    mooseError("An error occurred while retrieving outputs from the NEML2 model. Error message:\n",
               e.what(),
               NEML2Utils::NEML2_help_message);
  }

  // Mark outputs ready as soon as the tensors are populated so downstream material retrieval
  // during the same execute phase can see the fresh values.
  _output_ready = true;
}

void
NEML2ModelExecutor::finalize()
{
  // Remember this rank's own outcome before the collective below overwrites _error with the global
  // value -- only ranks that actually failed should write a dump file.
  const bool local_error = _error;

  // See if any rank failed
  processor_id_type pid;
  _communicator.maxloc(_error, pid);

  // Optionally capture the exact inputs of a failed constitutive update to per-rank TorchScript
  // files for offline re-evaluation. This lives in finalize() -- not solve() -- because solve() is
  // skipped on ranks whose local batch is empty (see execute()), so a collective there would
  // deadlock, whereas finalize() runs collectively on every rank. The counter is advanced on all
  // ranks in lockstep so it stays identical everywhere; since the console streams rank 0 only, the
  // reported message can then point at a single '<model>_count<c>_rank_*.pt' glob (one file per
  // failing rank).
  if (_dump_inputs_on_failure && _error)
  {
    const unsigned int count = _num_failed_dumps++; // advanced on all ranks -> stays consistent
    if (local_error)
      NEML2Utils::dumpInputsToTorchScript(
          _in, failedInputDumpName(count, std::to_string(processor_id())));
    const std::string exec = _fe_problem.getCurrentExecuteOnFlag().name();
    const unsigned int nl_it =
        _fe_problem.getNonlinearSystemBase(/*sys_num=*/0).getCurrentNonlinearIterationNumber();
    _error_message += "\nNEML2 constitutive update failed (step " + std::to_string(_t_step) +
                      ", execute_on=" + exec + ", nonlinear iteration " + std::to_string(nl_it) +
                      "). Input tensors dumped to " + failedInputDumpName(count, "*") +
                      " (one file per failing rank).";
  }

  if (_error)
  {
    // PETSc can reject an invalid trial residual and retry at a shorter step during backtracking.
    // Forcing the nonlinear convergence check to fail would prevent further trial evaluations.
    // Keep that behavior for failures outside the SNES function callback.
    const bool domain_error =
        _fe_problem.computingNonlinearResid() && !_fe_problem.computingScalingResidual();

    _communicator.broadcast(_error_message, pid);
    if (_communicator.rank() == 0)
    {
      std::string msg = "NEML2 model execution failed on at least one processor with ID " +
                        std::to_string(pid) + ". Error message:\n";
      msg += _error_message;
      if (domain_error)
        msg += "\nReporting the failed residual evaluation as a PETSc function domain error.";
      if (_fe_problem.isTransient())
        msg += "\nIf the nonlinear solve fails, it will be re-attempted with a reduced time step.";
      _console << COLOR_YELLOW << msg << COLOR_DEFAULT << std::endl;
    }

    if (domain_error)
      LibmeshPetscCall(SNESSetFunctionDomainError(_fe_problem.currentNonlinearSystem().getSNES()));
    else
      _fe_problem.setFailNextNonlinearConvergenceCheck();
  }
  else if (_t_step > 0)
    _output_ready = true;
}

void
NEML2ModelExecutor::checkExecutionStage() const
{
  if (_fe_problem.startedInitialSetup())
    mooseError("NEML2 output variables and derivatives must be retrieved during object "
               "construction. This is a code problem.");
}

const at::Tensor &
NEML2ModelExecutor::getOutput(const std::string & output_name) const
{
  checkExecutionStage();

  if (!contains(model().output_names(), output_name))
    mooseError("Trying to retrieve a non-existent NEML2 output variable '", output_name, "'.");

  return _retrieved_outputs[output_name];
}

bool
NEML2ModelExecutor::hasOutputInitializer(const std::string & output_name) const
{
  return _output_init_tensors.count(output_name) > 0;
}

const at::Tensor &
NEML2ModelExecutor::getOutputInitializer(const std::string & output_name) const
{
  const auto it = _output_init_tensors.find(output_name);
  if (it == _output_init_tensors.end())
    mooseError("No initial value was gathered for NEML2 output variable '",
               output_name,
               "'. This should be guarded by hasOutputInitializer().");
  return it->second;
}

const at::Tensor &
NEML2ModelExecutor::getOutputDerivative(const std::string & output_name,
                                        const std::string & input_name) const
{
  checkExecutionStage();

  if (!contains(model().output_names(), output_name))
    mooseError("Trying to retrieve the derivative of NEML2 output variable '",
               output_name,
               "' with respect to NEML2 input variable '",
               input_name,
               "', but the NEML2 output variable does not exist.");

  if (!contains(model().input_names(), input_name))
    mooseError("Trying to retrieve the derivative of NEML2 output variable '",
               output_name,
               "' with respect to NEML2 input variable '",
               input_name,
               "', but the NEML2 input variable does not exist.");

  return _retrieved_derivatives[output_name][input_name];
}

const at::Tensor &
NEML2ModelExecutor::getOutputParameterDerivative(const std::string & output_name,
                                                 const std::string & parameter_name) const
{
  checkExecutionStage();

  if (!contains(model().output_names(), output_name))
    mooseError("Trying to retrieve the derivative of NEML2 output variable '",
               output_name,
               "' with respect to NEML2 model parameter '",
               parameter_name,
               "', but the NEML2 output variable does not exist.");

  if (!model().parameter_base_shapes().count(parameter_name))
    mooseError("Trying to retrieve the derivative of NEML2 output variable '",
               output_name,
               "' with respect to NEML2 model parameter '",
               parameter_name,
               "', but the NEML2 model parameter does not exist.");

  return _retrieved_parameter_derivatives[output_name][parameter_name];
}

#endif
