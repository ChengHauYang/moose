//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCZMHex8Quadrature.h"
#include "MooseError.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace SCZM
{
namespace
{
constexpr unsigned corners[8][3] = {
    {0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}};
struct Extension
{
  std::vector<unsigned int> cols;
  std::vector<Real> weights;
};

void
readFinite(std::istream & in, Real & v)
{
  if (!(in >> v) || !std::isfinite(v))
    mooseError("Invalid real in physical HEX8 quadrature.");
}
}

Hex8Quadrature::Hex8Quadrature(std::istream & in)
{
  std::string token;
  unsigned int count;
  if (!(in >> token >> n >> count) || token != "SCZM_HEX8_V1" || !n || !count)
    mooseError("Invalid physical HEX8 quadrature header.");
  masters.resize(count);
  std::set<std::pair<subdomain_id_type, std::array<unsigned, 3>>> keys;
  for (auto & m : masters)
  {
    if (!(in >> m.grain >> m.vertex[0] >> m.vertex[1] >> m.vertex[2]) || !m.grain ||
        *std::max_element(m.vertex.begin(), m.vertex.end()) > n ||
        !keys.emplace(m.grain, m.vertex).second)
      mooseError("Invalid or duplicate Cartesian master.");
  }
  decltype(keys) bulk_cells;
  while (in >> token && token != "END")
  {
    Hex8Patch p{};
    std::size_t used;
    p.grain = std::stoul(token, &used);
    unsigned int nq;
    if (used != token.size() || !p.grain ||
        !(in >> p.neighbor >> p.cell[0] >> p.cell[1] >> p.cell[2] >> nq) || !nq ||
        *std::max_element(p.cell.begin(), p.cell.end()) >= n || p.grain == p.neighbor)
      mooseError("Invalid grain-cell or cohesive quadrature block.");
    if (!p.neighbor && !bulk_cells.emplace(p.grain, p.cell).second)
      mooseError("A physical grain-cell intersection must use a single bulk quadrature block.");
    for (auto & c : p.normal)
      readFinite(in, c);
    if (p.neighbor && std::abs(p.normal[0] * p.normal[0] + p.normal[1] * p.normal[1] +
                               p.normal[2] * p.normal[2] - 1) > TOLERANCE)
      mooseError("Expected a unit cohesive reference normal.");
    std::vector<Extension> ext(p.neighbor ? 2 : 1);
    std::set<unsigned int> ids;
    for (auto & side : ext)
    {
      unsigned int size;
      if (!(in >> size) || size == 0 || size > count)
        mooseError("Invalid HEX8 extension width.");
      side.cols.resize(size);
      for (auto & col : side.cols)
      {
        if (!(in >> col) || col >= count ||
            masters[col].grain != (&side == &ext.front() ? p.grain : p.neighbor))
          mooseError("Master is outside the grain's Cartesian extension.");
        ids.insert(col);
      }
      side.weights.resize(8 * size);
      for (auto & coeff : side.weights)
        readFinite(in, coeff);
    }
    p.masters.assign(ids.begin(), ids.end());
    const auto width = p.masters.size();
    for (auto & side : ext)
      for (auto & col : side.cols)
        col = std::lower_bound(p.masters.begin(), p.masters.end(), col) - p.masters.begin();
    p.points.resize(nq);
    p.shapes.resize(nq * width);
    p.mean_gradient.resize(width);
    for (auto q : make_range(nq))
    {
      auto & qp = p.points[q];
      Vec3 xi;
      for (auto d : make_range(3u))
      {
        readFinite(in, qp.x[d]);
        xi[d] = n * qp.x[d] - p.cell[d];
        if (xi[d] < -TOLERANCE || xi[d] > 1 + TOLERANCE)
          mooseError("Physical point outside its HEX8 parent.");
      }
      readFinite(in, qp.weight);
      if (qp.weight <= 0)
        mooseError("Expected positive physical quadrature weight.");
      p.measure += qp.weight;
      for (auto v : make_range(8u))
      {
        Vec3 t, dt;
        for (auto d : make_range(3u))
        {
          t[d] = corners[v][d] ? xi[d] : 1 - xi[d];
          dt[d] = corners[v][d] ? Real(n) : -Real(n);
        }
        for (auto s : index_range(ext))
        {
          const auto & side = ext[s];
          for (auto j : index_range(side.cols))
          {
            const auto coeff = side.weights[v * side.cols.size() + j];
            auto & h = p.shapes[q * width + side.cols[j]];
            h.value += (p.neighbor && !s ? -1 : 1) * coeff * t[0] * t[1] * t[2];
            for (auto d : make_range(3u))
              h.grad[d] += (p.neighbor ? .5 : 1) * coeff * dt[d] * t[(d + 1) % 3] * t[(d + 2) % 3];
          }
        }
      }
      if (!p.neighbor)
        for (auto j : index_range(p.masters))
          for (auto d : make_range(3u))
            p.mean_gradient[j][d] += qp.weight * p.shapes[q * width + j].grad[d];
    }
    for (auto & grad : p.mean_gradient)
      for (auto & component : grad)
        component /= p.measure;
    patches.push_back(std::move(p));
  }
  if (token != "END" || patches.empty())
    mooseError("Incomplete physical HEX8 quadrature file.");
}
}
