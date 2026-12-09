//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once
#include "GeneralUserObject.h"
#include "TaggingInterface.h"
#include "SCZMHex8Quadrature.h"
#include "SCZMHex8Batch.h"
#include "SCZMHex8CrystalPlasticity.h"

/// Physical bulk and cohesive integration on independent grainwise Cartesian HEX8 master DOFs.
class SCZMHex8Assembly : public GeneralUserObject, protected TaggingInterface
{
public:
  static InputParameters validParams();
  SCZMHex8Assembly(const InputParameters &);
  void initialSetup() override;
  void timestepSetup() override;
  void initialize() override {}
  void execute() override;
  void finalize() override {}
  void residualSetup() override { _jacobian = false; }
  void jacobianSetup() override { _jacobian = true; }

private:
  void locateMasters();
  bool evaluateCrystal(const std::vector<Real> &,
                       Real time,
                       bool jacobian,
                       std::vector<Real> * accepted);
  void rejectTrial(const std::string & reason);
  Real * constitutiveInput(const std::vector<Real> & u);
  void augment(libMesh::SparsityPattern::Graph &,
               std::vector<dof_id_type> &,
               std::vector<dof_id_type> &);
  bool evaluateHost(
      const std::vector<Real> &, bool, bool, std::vector<Real> &, std::vector<Real> &) const;
  NonlinearSystemBase & _system;
  SCZM::Hex8Quadrature _geometry;
  SCZM::HexMaterial _law;
  std::vector<std::array<dof_id_type, 3>> _master_dofs;
  std::vector<processor_id_type> _owner;
  std::vector<dof_id_type> _indices;
  std::vector<std::vector<dof_id_type>> _patch_dofs;
  std::array<unsigned, 3> _variable;
  SCZM::HexBatch _batch;
  std::unique_ptr<SCZM::HexDeviceBatch> _device;
  std::unique_ptr<SCZM::HexCrystalPlasticity> _crystal;
  SCZM::HexConstitutiveResponse _response;
  std::vector<Real> _phi;
  std::string _memory_device = "cpu";
  std::vector<Real> & _history;
  std::vector<Real> & _older_history;
  Real & _history_time;
  Real & _older_time;
  bool _jacobian = false;
};
