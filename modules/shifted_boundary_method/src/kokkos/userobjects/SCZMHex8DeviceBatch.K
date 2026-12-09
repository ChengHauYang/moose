//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCZMHex8Batch.h"
#include "KokkosNEML2Device.h"
#include "KokkosCohesiveZoneModelTools.h"

namespace SCZM
{
namespace
{
template <typename T>
Kokkos::View<T *>
upload(const char * name, const std::vector<T> & data)
{
  Kokkos::View<T *> view(std::string(name), data.size());
  auto h = Kokkos::create_mirror_view(view);
  std::copy(data.begin(), data.end(), h.data());
  Kokkos::deep_copy(view, h);
  return view;
}

class DeviceBatch final : public HexDeviceBatch
{
public:
  DeviceBatch(const HexBatch & b, std::size_t ndof)
    : points(upload("physical_hex8_points", b.points)),
      basis(upload("physical_hex8_basis", b.basis)),
      master(upload("physical_hex8_master", b.master)),
      values("physical_hex8_u", ndof),
      residual("physical_hex8_r", b.rows),
      matrix("physical_hex8_k", b.entries)
  {
  }
  std::string memoryDevice() const override;
  bool project(const std::vector<Real> &, Real *&, std::size_t) override;
  bool evaluate(const std::vector<Real> &,
                HexMaterial,
                HexConstitutiveResponse,
                bool,
                bool,
                std::vector<Real> &,
                std::vector<Real> &) override;

private:
  Kokkos::View<HexWorkPoint *> points;
  Kokkos::View<HexBasis *> basis;
  Kokkos::View<unsigned *> master;
  Kokkos::View<Real *> values, residual, matrix, phi;
  void load(const std::vector<Real> & u);
};

std::string
DeviceBatch::memoryDevice() const
{
#ifdef NEML2_ENABLED
  return kokkosTorchDevice().str();
#else
  mooseError("Physical crystal integration requires NEML2.");
#endif
}
void
DeviceBatch::load(const std::vector<Real> & u)
{
  auto host = Kokkos::create_mirror_view(values);
  std::copy(u.begin(), u.end(), host.data());
  Kokkos::deep_copy(values, host);
}

bool
DeviceBatch::project(const std::vector<Real> & u, Real *& input, std::size_t count)
{
  load(u);
  if (phi.extent(0) != 9 * count)
    Kokkos::resize(phi, 9 * count);
  input = phi.data();
  auto pts = points;
  auto shapes = basis;
  auto ids = master;
  auto U = values;
  auto F = phi;
  unsigned invalid = 0;
  Kokkos::parallel_reduce(
      "physical_hex8_constitutive_input",
      points.extent(0),
      KOKKOS_LAMBDA(const unsigned q, unsigned & bad) {
        const auto & p = pts(q);
        if (p.cohesive)
          return;
        HexPointState state{};
        state.finite = true;
        state.gather(U.data(), ids.data() + p.first_master, shapes.data() + p.first_shape, p.width);
        if (!state.initialize())
        {
          ++bad;
          return;
        }
        for (unsigned i = 0; i < 3; ++i)
          for (unsigned d = 0; d < 3; ++d)
            F(9 * p.material_point + 3 * i + d) = state.alpha * state.f[i][d];
      },
      invalid);
  return invalid == 0;
}

bool
DeviceBatch::evaluate(const std::vector<Real> & u,
                      HexMaterial law,
                      HexConstitutiveResponse cp,
                      bool r,
                      bool k,
                      std::vector<Real> & out_r,
                      std::vector<Real> & out_k)
{
  if (!cp.p)
    load(u);
  if (r)
    Kokkos::deep_copy(residual, 0.);
  if (k)
    Kokkos::deep_copy(matrix, 0.);
  auto pts = points;
  auto shapes = basis;
  auto ids = master;
  auto U = values;
  auto R = residual;
  auto K = matrix;

  unsigned invalid = 0;
  Kokkos::parallel_reduce(
      "physical_hex8_virtual_work",
      points.extent(0),
      KOKKOS_LAMBDA(const unsigned q, unsigned & bad) {
        const auto & pt = pts(q);
        HexPointState s{};
        s.mu = law.mu;
        s.lambda = law.lambda;
        s.normal_stiffness = law.kn;
        s.tangent_stiffness = law.kt;
        s.finite = law.finite;
        s.cohesive = pt.cohesive;
        for (unsigned i = 0; i < 3; ++i)
          s.n[i] = pt.normal[i];
        const auto * b = &shapes(pt.first_shape);
        s.gather(U.data(), ids.data() + pt.first_master, b, pt.width);
        if (!s.initialize())
        {
          ++bad;
          return;
        }
        if (cp.p && !s.cohesive)
          s.setResponse(cp, pt.material_point);
        if (s.cohesive && s.finite && law.kn != law.kt)
        {
          Moose::Kokkos::Real33 F, rot, stretch, inverse;
          for (unsigned i = 0; i < 3; ++i)
            for (unsigned j = 0; j < 3; ++j)
              F(i, j) = s.f[i][j];
          Moose::Kokkos::CohesiveZoneModelTools::polarDecomposition3x3(F, rot, stretch, inverse);
          Real dr[3][3][3][3];
          if (k)
            Moose::Kokkos::CohesiveZoneModelTools::computedRdF(rot, stretch, dr);
          for (unsigned i = 0; i < 3; ++i)
          {
            s.axis[i] = 0;
            for (unsigned j = 0; j < 3; ++j)
            {
              s.axis[i] += rot(i, j) * s.n[j];
              if (k)
                for (unsigned a = 0; a < 3; ++a)
                  for (unsigned d = 0; d < 3; ++d)
                    s.daxis[i][a][d] += dr[i][j][a][d] * s.n[j];
            }
          }
        }
        const unsigned nd = 3 * pt.width;
        for (unsigned i = 0; i < nd; ++i)
        {
          if (r)
            Kokkos::atomic_add(&R(pt.first_row + i), pt.weight * s.residual(i % 3, b[i / 3]));
          if (k)
            for (unsigned j = 0; j < nd; ++j)
              Kokkos::atomic_add(&K(pt.first_matrix + i * nd + j),
                                 pt.weight * s.tangent(i % 3, b[i / 3], j % 3, b[j / 3]));
        }
      },
      invalid);
  if (invalid)
    return false;
  if (r && !out_r.empty())
  {
    auto h = Kokkos::create_mirror_view_and_copy(Kokkos::HostSpace(), residual);
    std::copy_n(h.data(), out_r.size(), out_r.begin());
  }
  if (k && !out_k.empty())
  {
    auto h = Kokkos::create_mirror_view_and_copy(Kokkos::HostSpace(), matrix);
    std::copy_n(h.data(), out_k.size(), out_k.begin());
  }
  return true;
}
}
std::unique_ptr<HexDeviceBatch>
makeHexDeviceBatch(const HexBatch & b, std::size_t ndof)
{
  return std::make_unique<DeviceBatch>(b, ndof);
}
}
