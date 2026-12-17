//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "NEML2ModelInterface.h"
#include "GeneralUserObject.h"
#include "NEML2BatchIndexGenerator.h"

class MOOSEToNEML2;
class NEML2OutputInterface;

/**
 * NEML2ModelExecutor executes a NEML2 model. The NEML2 input variables and model parameters are
 * gathered by UserObjects derived from MOOSEToNEML2. This class is derived from GeneralUserObject
 * and is not threaded. It relies on a NEML2BatchIndexGenerator to generate batch indices.
 */
class NEML2ModelExecutor : public NEML2ModelInterface<GeneralUserObject>
{
public:
  /// Parameters that can be specified under the NEML2Action common area
  static InputParameters actionParams();

  static InputParameters validParams();

  NEML2ModelExecutor(const InputParameters & params);

#ifndef NEML2_ENABLED
  void initialize() override {}
  void execute() override {}
  void finalize() override {}
#else
  void initialize() override;
  void meshChanged() override;
  void execute() override;
  void finalize() override;

  void initialSetup() override;

  /// Whether a batch span exists for the given element ID
  bool hasBatchSpan(dof_id_type elem_id) const;

  /// Whether a batch span exists for the given element side
  bool hasSideBatchSpan(const NEML2BatchIndexGenerator::ElemSide & elem_side) const;

  /// Get the batch span for the given element ID
  NEML2BatchIndexGenerator::BatchSpan getBatchSpan(dof_id_type elem_id) const;

  /// Get the batch span for the given element side
  NEML2BatchIndexGenerator::BatchSpan
  getSideBatchSpan(const NEML2BatchIndexGenerator::ElemSide & elem_side) const;

  /// Evaluate traction and its jump derivative with only the current jump input replaced.
  /// Returns CPU Float64 tensors of shape (batch, 3) and (batch, 3, 3), respectively.
  std::pair<at::Tensor, at::Tensor> evaluateTrial(const std::string & jump_input,
                                                  const std::string & traction_output,
                                                  const at::Tensor & local_jump) const;

  /// Whether the model reads the old value of any variable, i.e. carries history between steps
  bool hasHistory() const;

  /// Re-evaluate the model with the current jump input replaced by \p local_jump on the rows
  /// flagged in \p replace_rows, and publish the result as the executor's current evaluation: the
  /// replaced input, the retrieved outputs and derivatives, and the outputs that advanceState()
  /// saves as the next old state. Throws a MooseException when the evaluation fails.
  void publishTrial(const std::string & jump_input,
                    const at::Tensor & local_jump,
                    const at::Tensor & replace_rows);

  /// Return the current NEML2 input gathered from a MOOSE material property, or an empty string.
  std::string inputForMaterialProperty(const std::string & prop_name) const;

  /// Get a reference(!) to the requested output view
  const at::Tensor & getOutput(const std::string & output_name) const;

  /// Get a reference(!) to the requested output derivative view
  const at::Tensor & getOutputDerivative(const std::string & output_name,
                                         const std::string & input_name) const;

  /// Get a reference(!) to the requested output-parameter-derivative view
  const at::Tensor & getOutputParameterDerivative(const std::string & output_name,
                                                  const std::string & parameter_name) const;

  /// check if the output is fully computed and ready to be fetched
  bool outputReady() const { return _output_ready; }

  /// Whether an initial value was gathered for the named model output. Output initializers are the
  /// MOOSEToNEML2 gatherers listed in 'output_initializers'; each supplies the per-QP initial
  /// condition for one output material property at t == 0 (the retriever's
  /// 'moose_material_property_init'). They are gathered independently of state advance, so this is
  /// available whether or not manage_state_advance is set.
  bool hasOutputInitializer(const std::string & output_name) const;

  /// Get a reference(!) to the gathered initial value for the named model output, shaped
  /// (batch, *base_shape) on the output device, ready to stage into the output material property.
  /// Only valid when hasOutputInitializer(output_name) is true.
  const at::Tensor & getOutputInitializer(const std::string & output_name) const;

  /// Layout of the derivative of output \p y with respect to input \p x when it involves a
  /// sub-batched variable (see NEML2DerivativeLayout)
  NEML2DerivativeLayout derivativeLayout(const std::string & y, const std::string & x) const;

  /// Number of values per batch entry of output \p y, prod(sub_batch_shape) * prod(base_shape)
  int64_t outputEntrySize(const std::string & y) const;

protected:
  /// Register a NEML2 input variable gathered by a gatherer
  virtual void addGatheredVariable(const UserObjectName &, const std::string &);

  /// Register a NEML2 model parameter gathered by a gatherer
  virtual void addGatheredParameter(const UserObjectName &, const std::string &);

  /// Prevent output and derivative retrieval after construction
  virtual void checkExecutionStage() const final;

  /// Fill input variables using the gatherers
  virtual void fillInputs();

  /// Perform the material update. Evaluates the value only, or the value and its derivatives when
  /// \p compute_derivative is true.
  virtual bool solve(bool compute_derivative);

  /// Extract outputs, and their derivatives with respect to the input variables when
  /// \p compute_derivative is true.
  virtual void extractOutputs(bool compute_derivative);

  /// Build the dump-file name for a failed constitutive update: '<model>_count<count>_rank<rank>.pt'.
  /// The count is advanced collectively so it is identical on every rank for a given failed update;
  /// passing rank_token = "*" therefore yields the glob the console message points users to (one file
  /// per failing rank). Step / execute-on / nonlinear-iteration context is reported in the message
  /// instead -- with a persistent counter they are redundant for uniquely identifying the file.
  std::string failedInputDumpName(unsigned int count, const std::string & rank_token) const;

  /// Block until all asynchronous device (CUDA) work has completed. On CUDA, NEML2 kernels are
  /// launched asynchronously, so a TIME_SECTION would otherwise attribute their time to whatever
  /// later forces an implicit sync (e.g. the output D2H copy) rather than to the phase that
  /// launched them. Calling this at phase boundaries makes the per-phase timings fair. No-op on CPU.
  void deviceSynchronize();

  /// Save the current trial state until the timestep is known to be accepted
  void advanceState();

  /// Commit the state saved by advanceState()
  void commitState();

  /// Remap committed state after the batch index generator rebuilds its map
  virtual void remapState();

  /// The full per-batch-entry shape (*sub_batch_shape, *base_shape) of model input \p i
  std::vector<int64_t> inputEntryShape(std::size_t i) const;

  /// Reshape each gathered sub-batched input from (batch, L) to (batch, *sub_batch, *base)
  void reshapeSubBatchedInputs();

  /// The number of batch axes of the current inputs: one, or two for an (element, QP) batch
  std::size_t batchNdim() const;

  /// Stop if an output whose value or derivative is retrieved carries more axes than
  /// (*batch, *sub_batch, *base), i.e. a sub-batch axis NEML2 did not report (cpp-eager without a
  /// [Settings] declaration)
  void checkOutputShapes() const;

  /// Stop if a retrieved derivative involving a sub-batched variable does not have the shape its
  /// block form implies
  void checkDerivativeShapes() const;

  /// The retrieved derivative pairs as "output:input" specs, passed to the model's jacobian()
  std::vector<std::string> _derivative_specs;

  /// The layouts of the retrieved derivatives that involve a sub-batched variable, keyed by
  /// (output, input), for checkDerivativeShapes()
  std::map<std::pair<std::string, std::string>, NEML2DerivativeLayout> _sub_batched_layouts;

  /// The NEML2BatchIndexGenerator used to generate the element-to-batch-index map
  const NEML2BatchIndexGenerator & _batch_index_generator;

  /// Advance state on device (rather than via MOOSE material properties)
  const bool _manage_state_advance;

  /// Dump the NEML2 input tensors to a per-rank TorchScript file on solve failure, for offline debugging
  const bool _dump_inputs_on_failure;

  /// flag that indicates if output data has been fully computed
  bool _output_ready;

  /// Whether the retrieved output shapes have been checked against the reported sub-batch shapes
  /// (done once, on the first evaluation)
  bool _output_shapes_checked = false;

  /// Whether the retained input-derivative tensor is consistent with the current batch. The input
  /// Jacobian is recomputed only on Jacobian evaluations (see execute()), so a pure residual sweep
  /// reuses the retained derivative -- which is only safe while the batch is unchanged. Anything that
  /// resizes the batch (e.g. meshChanged() regenerating the element-to-batch-index map on element
  /// activation) invalidates it; execute() then forces one derivative recompute before it is read, so
  /// a retriever never indexes a stale, wrongly-sized derivative.
  bool _derivative_valid;

  /// The input variables of the material model (name -> (batch, *sub_batch_shape, *base_shape)
  /// tensor)
  std::map<std::string, at::Tensor> _in;

  /// Model parameter values gathered from MOOSE (qualified name -> tensor), set on the model
  /// before each evaluation
  std::map<std::string, at::Tensor> _model_params;

  /// The output variables of the material model
  std::map<std::string, at::Tensor> _out;

  /// Stateful variables from the last accepted step
  std::map<std::string, at::Tensor> & _state_vars;

  /// Trial state saved at timestep end, pending acceptance on the next timestep
  std::map<std::string, at::Tensor> & _pending_state_vars;

  /// Element-side-to-batch-index map associated with the committed state tensors. Volume batches
  /// use invalid_uint as the side so both batch layouts have one restartable key type.
  NEML2BatchIndexGenerator::StateBatchIndexMap & _state_batch_indices;

  /// Element-side-to-batch-index map associated with the pending state tensors
  NEML2BatchIndexGenerator::StateBatchIndexMap & _pending_state_batch_indices;

  /// Timestep that produced the pending state
  int & _pending_state_t_step;

  /// Whether the state tensors contain a committed batch
  bool & _state_committed;

  /// Whether committed state must be remapped to a regenerated batch index map
  bool _state_remap_pending;

  /// Base-shaped zero tensors for cold-started in-place-updated unknowns (an order-0 NEML2 input
  /// that is also a model output and is not gathered; see initialSetup). Injected into _in on every
  /// evaluation and broadcast over the batch by NEML2 (never advanced), so the return-map initial
  /// guess is 0 each step rather than the stale previous output value.
  std::map<std::string, at::Tensor> _zero_seed_vars;

  /// The derivative of the output variables w.r.t. the input variables: J[output][input]
  std::map<std::string, std::map<std::string, at::Tensor>> _dout_din;

  /// The derivative of the output variables w.r.t. the model parameters: P[output][parameter]
  std::map<std::string, std::map<std::string, at::Tensor>> _dout_dparam;

  // set of gathered NEML2 input variables
  std::set<std::string> _gathered_variable_names;

  // set of gathered NEML2 model parameters
  std::set<std::string> _gathered_parameter_names;

  /// MOOSE data gathering user objects (input variables)
  std::vector<const MOOSEToNEML2 *> _gatherers;

  /// MOOSE data gathering user objects used to initialize device-managed state
  std::vector<const MOOSEToNEML2 *> _state_initializers;

  /// MOOSE data gathering user objects supplying the t == 0 initial value of output material
  /// properties (the retriever's 'moose_material_property_init'). Keyed, like _output_init_tensors,
  /// by the un-lagged output name. Gathered independently of manage_state_advance; the same gatherer
  /// may also appear in _state_initializers when manage_state_advance is true, in which case one
  /// gather serves both the device OLD state and the output material initialization.
  std::vector<const MOOSEToNEML2 *> _output_initializers;

  /// Gathered output initial values, output name -> (batch, *base_shape) tensor on the output
  /// device. Populated at EXEC_INITIAL from _output_initializers and read via getOutputInitializer.
  std::map<std::string, at::Tensor> _output_init_tensors;

  /// MOOSE data gathering user objects (model parameters)
  std::vector<const MOOSEToNEML2 *> _param_gatherers;

  /// set of output variables that were retrieved (by other objects)
  mutable std::map<std::string, at::Tensor> _retrieved_outputs;

  /// set of derivatives that were retrieved (by other objects)
  mutable std::map<std::string, std::map<std::string, at::Tensor>> _retrieved_derivatives;

  /// set of output-parameter-derivatives that were retrieved (by other objects)
  mutable std::map<std::string, std::map<std::string, at::Tensor>> _retrieved_parameter_derivatives;

private:
  friend class NEML2OutputInterface;

  /// Throw unless \p local_jump is a Float64 [batch, 3] trial jump
  void checkTrialJump(const at::Tensor & local_jump) const;

  /// The gathered \p jump_input that a trial replaces; throws unless it is a [batch, 3] vector
  const at::Tensor & gatheredTrialInput(const std::string & jump_input) const;

  /// Whether an error was encountered
  bool _error;
  /// Error message
  std::string _error_message;
  /// Running count of failed constitutive updates dumped on this rank (disambiguates repeated dumps)
  unsigned int _num_failed_dumps;
#endif
};
