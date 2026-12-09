//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCZMPhysicalQuadrature.h"
#include "MooseError.h"
#include "libmesh/elem.h"
#include "libmesh/string_to_enum.h"
#include "libmesh/fe_base.h"
#include "libmesh/fe_map.h"
#include "libmesh/node.h"
#include <map>
#include <set>

namespace SCZM
{
namespace
{
using libMesh::Elem;
using libMesh::Node;
using libMesh::Point;

struct Parent
{
  std::vector<std::unique_ptr<Node>> nodes;
  std::unique_ptr<Elem> elem;
};

Real
readFinite(std::istream & in)
{
  Real value;
  if (!(in >> value) || !std::isfinite(value))
    mooseError("Invalid real in physical SCZM geometry.");
  return value;
}
Vec3
readVector(std::istream & in)
{
  return {readFinite(in), readFinite(in), readFinite(in)};
}

struct Extension
{
  const Elem * elem;
  std::vector<unsigned> columns;
  std::vector<Real> weights;
};
}

PhysicalQuadrature::PhysicalQuadrature(std::istream & in)
{
  std::string token;
  unsigned count, parent_count;
  if (!(in >> token >> dimension >> count >> parent_count) || token != "SCZM_PHYSICAL_V1" ||
      (dimension != 2 && dimension != 3) || !count || !parent_count)
    mooseError("Invalid physical SCZM geometry header.");

  std::set<std::pair<subdomain_id_type, Vec3>> keys;
  masters.resize(count);
  for (auto & master : masters)
  {
    if (!(in >> master.grain) || !master.grain)
      mooseError("Expected a positive grain ID.");
    master.position = readVector(in);
    if ((dimension == 2 && master.position[2] != 0) ||
        !keys.emplace(master.grain, master.position).second)
      mooseError("Invalid or duplicate physical SCZM master.");
  }
  std::vector<Parent> parents(parent_count);
  for (auto & parent : parents)
  {
    if (!(in >> token))
      mooseError("Missing physical SCZM parent element.");
    parent.elem = Elem::build(libMesh::Utility::string_to_enum<libMesh::ElemType>(token));
    if (parent.elem->dim() != dimension || parent.elem->n_nodes() != parent.elem->n_vertices())
      mooseError("Expected a first-order solid parent with the physical SCZM dimension.");
    for (const auto i : make_range(parent.elem->n_nodes()))
    {
      const auto x = readVector(in);
      if (dimension == 2 && x[2] != 0)
        mooseError("Plane-strain elements must lie in XY.");
      parent.nodes.push_back(Node::build(Point(x[0], x[1], x[2]), i));
      parent.elem->set_node(i, parent.nodes.back().get());
    }
  }

  auto fe = libMesh::FEBase::build(dimension, libMesh::FEType(libMesh::FIRST, libMesh::LAGRANGE));
  const auto & phi = fe->get_phi();
  const auto & dphi = fe->get_dphi();
  std::set<std::pair<unsigned, unsigned>> bulk_cells;
  std::map<std::pair<unsigned, Vec3>, std::map<unsigned, Real>> trace_rows;
  while (in >> token && token != "END")
  {
    PhysicalPatch patch{};
    unsigned minus_parent, plus_parent, nq;
    std::size_t used;
    patch.grain = std::stoul(token, &used);
    if (used != token.size() || !patch.grain ||
        !(in >> patch.neighbor >> minus_parent >> plus_parent >> nq) || !nq ||
        minus_parent >= parent_count || plus_parent >= parent_count ||
        patch.grain == patch.neighbor)
      mooseError("Invalid physical SCZM bulk or interface patch.");
    if (!patch.neighbor && !bulk_cells.emplace(patch.grain, minus_parent).second)
      mooseError("Use one bulk quadrature block per physical grain-cell intersection.");
    patch.normal = readVector(in);
    const Point normal(patch.normal[0], patch.normal[1], patch.normal[2]);
    if (patch.neighbor &&
        (std::abs(normal.norm_sq() - 1) > libMesh::TOLERANCE || (dimension == 2 && normal(2) != 0)))
      mooseError("Expected an in-plane (2D) or spatial (3D) unit reference normal.");

    std::vector<Extension> sides{{parents[minus_parent].elem.get(), {}, {}}};
    if (patch.neighbor)
      sides.push_back({parents[plus_parent].elem.get(), {}, {}});
    std::set<unsigned> ids;
    for (const auto s : index_range(sides))
    {
      auto & side = sides[s];
      unsigned width;
      if (!(in >> width) || !width || width > count)
        mooseError("Invalid physical SCZM extension width.");
      side.columns.resize(width);
      std::set<unsigned> unique;
      for (auto & col : side.columns)
      {
        if (!(in >> col) || col >= count ||
            masters[col].grain != (s ? patch.neighbor : patch.grain) || !unique.insert(col).second)
          mooseError("Invalid or duplicate extension master for the physical grain.");
        ids.insert(col);
      }
      side.weights.resize(side.elem->n_vertices() * width);
      for (const auto a : make_range(side.elem->n_vertices()))
      {
        const Point & vertex = side.elem->point(a);
        Real constant = 0;
        Point linear;
        std::map<unsigned, Real> row;
        for (const auto j : make_range(width))
        {
          const auto value = readFinite(in);
          side.weights[a * width + j] = value;
          if (value == 0)
            continue;
          const auto col = side.columns[j];
          const auto & x = masters[col].position;
          constant += value;
          linear += value * (Point(x[0], x[1], x[2]) - vertex);
          row.emplace(col, value);
        }
        if (std::abs(constant - 1) > libMesh::TOLERANCE ||
            linear.norm() > libMesh::TOLERANCE * side.elem->hmax())
          mooseError("Physical SCZM extension must reproduce affine displacement fields.");
        // Shared vertices within one grain must carry a single constraint to give
        // the extended field a continuous trace across background element faces.
        const std::pair<unsigned, Vec3> key{s ? patch.neighbor : patch.grain,
                                            {vertex(0), vertex(1), vertex(2)}};
        const auto [it, inserted] = trace_rows.try_emplace(key, std::move(row));
        if (!inserted && it->second != row)
          mooseError("Inconsistent physical SCZM extension at a shared grain vertex.");
      }
    }
    patch.masters.assign(ids.begin(), ids.end());
    const auto width = patch.masters.size();
    patch.shapes.resize(nq * width);
    patch.mean_gradient.resize(width);
    patch.points.resize(nq);
    std::vector<Point> points;
    for (auto & point : patch.points)
    {
      point.x = readVector(in);
      points.emplace_back(point.x[0], point.x[1], point.x[2]);
      point.weight = readFinite(in);
      if (point.weight <= 0)
        mooseError("Expected positive physical quadrature weight.");
      patch.measure += point.weight;
    }
    for (const auto s : index_range(sides))
    {
      auto & side = sides[s];
      for (auto & col : side.columns)
        col = std::lower_bound(patch.masters.begin(), patch.masters.end(), col) -
              patch.masters.begin();
      std::vector<Point> reference;
      libMesh::FEMap::inverse_map(
          dimension, side.elem, points, reference, libMesh::TOLERANCE * libMesh::TOLERANCE);
      for (const auto q : index_range(reference))
        if (!side.elem->on_reference_element(reference[q], libMesh::TOLERANCE) ||
            (libMesh::FEMap::map(dimension, side.elem, reference[q]) - points[q]).norm() >
                libMesh::TOLERANCE * side.elem->hmax())
          mooseError("Physical SCZM point outside its background parent.");
      fe->reinit(side.elem, &reference);
      if (phi.size() != side.elem->n_vertices())
        mooseError("Physical SCZM currently expects vertex-based first-order Lagrange fields.");
      for (const auto a : index_range(phi))
        for (const auto j : index_range(side.columns))
        {
          const auto coeff = side.weights[a * side.columns.size() + j];
          for (const auto q : index_range(points))
          {
            auto & shape = patch.shapes[q * width + side.columns[j]];
            shape.value += (patch.neighbor && !s ? -1 : 1) * coeff * phi[a][q];
            for (const auto d : make_range(dimension))
              shape.grad[d] += (patch.neighbor ? 0.5 : 1) * coeff * dphi[a][q](d);
          }
        }
    }
    if (!patch.neighbor)
      for (const auto q : index_range(points))
        for (const auto j : make_range(width))
          for (const auto d : make_range(dimension))
            patch.mean_gradient[j][d] +=
                (patch.points[q].weight / patch.measure) * patch.shapes[q * width + j].grad[d];
    patches.push_back(std::move(patch));
  }
  if (token != "END" || patches.empty())
    mooseError("Incomplete physical SCZM geometry file.");
}
}
