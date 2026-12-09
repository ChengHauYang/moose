//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCZMPhysicalIntegrationMeshGenerator.h"

#include "MooseMeshUtils.h"

#include "libmesh/boundary_info.h"
#include "libmesh/elem.h"
#include "libmesh/fe_base.h"
#include "libmesh/fe_map.h"
#include "libmesh/enum_elem_type.h"
#include "libmesh/point_locator_base.h"
#include "libmesh/utility.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <tuple>
#include <map>

registerMooseObject("ShiftedBoundaryMethodApp", SCZMPhysicalIntegrationMeshGenerator);

InputParameters
SCZMPhysicalIntegrationMeshGenerator::validParams()
{
  auto params = MeshGenerator::validParams();
  params.addRequiredParam<MeshGeneratorName>("input",
                                             "Straight-sided physical TRI6 integration mesh.");
  params.addRequiredParam<MeshGeneratorName>(
      "background",
      "Axis-aligned Cartesian QUAD4 mesh. Its subdomain IDs designate nominal root grains.");
  params.addClassDescription("Constrain quadratic physical integration nodes to independent "
                             "grainwise Cartesian Q1 control nodes.");
  return params;
}

SCZMPhysicalIntegrationMeshGenerator::SCZMPhysicalIntegrationMeshGenerator(
    const InputParameters & params)
  : MeshGenerator(params), _integration(getMesh("input")), _background(getMesh("background"))
{
}

namespace
{
using Control = std::pair<subdomain_id_type, dof_id_type>;
using Row = std::map<Control, Real>;

// QUAD4 and the physical XY axes are aligned, but libMesh's local vertex ordering may rotate.
std::array<Real, 4>
shape(const Elem & elem, const Point & p)
{
  const auto bounds = elem.loose_bounding_box();
  const Point span = bounds.max() - bounds.min();
  const Real x = (p(0) - bounds.min()(0)) / span(0);
  const Real y = (p(1) - bounds.min()(1)) / span(1);
  std::array<Real, 4> values;
  for (const auto i : make_range(4u))
  {
    const Point & v = elem.point(i);
    values[i] = (v(0) == bounds.min()(0) ? 1 - x : x) * (v(1) == bounds.min()(1) ? 1 - y : y);
  }
  return values;
}

bool
validBox(const Elem & elem)
{
  if (elem.type() != libMesh::QUAD4)
    return false;
  const auto box = elem.loose_bounding_box();
  if (box.min()(0) >= box.max()(0) || box.min()(1) >= box.max()(1) || box.min()(2) != box.max()(2))
    return false;
  for (const auto i : make_range(4u))
  {
    const Point & p = elem.point(i);
    const Point & next = elem.point((i + 1) % 4);
    if ((p(0) != box.min()(0) && p(0) != box.max()(0)) ||
        (p(1) != box.min()(1) && p(1) != box.max()(1)) || ((p(0) == next(0)) == (p(1) == next(1))))
      return false;
  }
  return true;
}
}

std::unique_ptr<MeshBase>
SCZMPhysicalIntegrationMeshGenerator::generate()
{
  auto mesh = std::move(_integration);
  auto background = std::move(_background);
  if (!mesh->is_serial() || !background->is_serial())
    paramError("input",
               "Preprocess replicated physical and background meshes before partitioning.");
  if (mesh->mesh_dimension() != 2 || background->mesh_dimension() != 2)
    paramError("input", "Expected two meshes of dimension two.");
  if (!static_cast<const MeshBase &>(*mesh).get_constraint_rows().empty())
    paramError("input", "The supplied physical mesh already has nodal constraints.");
  const auto locator = background->sub_point_locator();
  locator->enable_out_of_mesh_mode();
  std::map<subdomain_id_type, std::vector<const Elem *>> roots;
  std::map<Control, Point> coordinates;
  for (const auto & elem : background->active_element_ptr_range())
  {
    if (!validBox(*elem))
      paramError("background", "Expected an axis-aligned XY QUAD4 at element ", elem->id(), ".");
    roots[elem->subdomain_id()].push_back(elem);
    for (const auto i : elem->node_index_range())
      coordinates.emplace(Control(elem->subdomain_id(), elem->node_id(i)), elem->point(i));
  }

  // One extension row per grain and background vertex, shared by every incident active cell.
  std::map<Control, Row> extension;
  auto vertexRow = [&](const subdomain_id_type grain, const Node & node) -> const Row &
  {
    const Control key(grain, node.id());
    auto [it, inserted] = extension.try_emplace(key);
    if (!inserted)
      return it->second;
    auto & row = it->second;
    if (coordinates.count(key))
      row.emplace(key, 1);
    else
    {
      const auto & candidates = libmesh_map_find(roots, grain);
      // Squared center distance and then center coordinates give a partition-independent tie break.
      auto rank = [&node](const Elem * elem)
      {
        const auto c = elem->vertex_average();
        return std::make_tuple((c - node).norm_sq(), c(0), c(1), elem->id());
      };
      const auto * root = *std::min_element(
          candidates.begin(), candidates.end(), [&](auto a, auto b) { return rank(a) < rank(b); });
      const auto weights = shape(*root, node);
      for (const auto i : root->node_index_range())
        if (weights[i] != 0)
          row.emplace(Control(grain, root->node_id(i)), weights[i]);
    }
    return row;
  };

  std::map<const Node *, Row> physical_rows;
  std::map<const Node *, subdomain_id_type> owners;
  std::map<std::pair<subdomain_id_type, dof_id_type>, std::pair<Point, Real>> moments;
  const auto piece_id = mesh->add_elem_integer("sczm_background_cell");
  for (auto & tri : mesh->active_element_ptr_range())
  {
    if (tri->type() != libMesh::TRI6 || !tri->has_affine_map())
      paramError("input", "Element ", tri->id(), " must be a straight affine TRI6.");
    const auto grain = tri->subdomain_id();
    if (!roots.count(grain))
      paramError("background", "Missing root cells for physical grain ", grain, ".");
    const auto * parent = (*locator)(tri->vertex_average());
    if (!parent)
      paramError("input", "Physical triangle ", tri->id(), " lies outside the background.");
    tri->set_extra_integer(piece_id, parent->id());
    auto & [first_moment, area] = moments[{grain, parent->id()}];
    const Real volume = tri->volume();
    area += volume;
    first_moment += volume * tri->vertex_average();
    for (const auto i : tri->node_index_range())
    {
      const auto * p = tri->node_ptr(i);
      if (!parent->contains_point(*p))
        paramError(
            "input", "Physical triangle ", tri->id(), " crosses a background element boundary.");
      auto [owner, first] = owners.emplace(p, grain);
      if (!first && owner->second != grain)
        paramError("input",
                   "Split the physical mesh at grain boundaries before applying the constraints.");
      if (!first)
        continue;
      const auto weights = shape(*parent, *p);
      auto & row = physical_rows[p];
      for (const auto v : parent->node_index_range())
        if (weights[v] != 0)
          for (const auto & [id, coefficient] : vertexRow(grain, parent->node_ref(v)))
            row[id] += weights[v] * coefficient;
    }
  }

  // On affine TRI6 integration cells the physical gradient of every shape is affine.
  // Its extension to the grain-cell centroid is therefore its exact grain-cell mean.
  // After applying the constraints each triangle extends the same Cartesian polynomial.
  const auto mean_index = mesh->add_elem_datum<std::array<Real, 12>>("sczm_mean_grad");
  auto fe = libMesh::FEBase::build(2, libMesh::FEType(libMesh::SECOND, libMesh::LAGRANGE));
  const auto & derivatives = fe->get_dphi();
  for (auto & tri : mesh->active_element_ptr_range())
  {
    const auto & [moment, volume] = libmesh_map_find(
        moments, std::make_pair(tri->subdomain_id(), tri->get_extra_integer(piece_id)));
    const std::vector<Point> point = {
        libMesh::FEMap::inverse_map(2, tri, moment / volume, TOLERANCE, true, false)};
    fe->reinit(tri, &point);
    std::array<Real, 12> gradients;
    for (const auto i : tri->node_index_range())
      for (const auto d : make_range(2u))
        gradients[2 * i + d] = derivatives[i][0](d);
    tri->set_extra_datum(mean_index, gradients);
  }

  // The zero-dimensional elements store Cartesian coefficients only. Bulk materials and
  // quadrature live on the positive-area physical elements. libMesh supplies the constraint
  // graph to both CPU assembly and Kokkos' constrained gather/scatter.
  const auto control_block = MooseMeshUtils::getNextFreeSubdomainID(*mesh);
  mesh->subdomain_name(control_block) = "sczm_controls";
  std::map<Control, const Elem *> masters;
  for (const auto & [key, p] : coordinates)
  {
    auto elem = Elem::build(libMesh::NODEELEM);
    elem->subdomain_id() = control_block;
    elem->set_node(0, mesh->add_point(p));
    masters.emplace(key, mesh->add_elem(std::move(elem)));
  }
  auto & rows = mesh->set_constraint_rows();
  for (const auto & [node, coefficients] : physical_rows)
    for (const auto & [key, coefficient] : coefficients)
      if (coefficient != 0)
        rows[node].push_back({{libmesh_map_find(masters, key), 0}, coefficient});

  // Essential conditions on the Cartesian independent nodes are imposed on these nodesets.
  const auto & src = background->get_boundary_info();
  auto & dst = mesh->get_boundary_info();
  std::map<boundary_id_type, boundary_id_type> node_sets;
  for (const auto & [elem_id, side, bid] : src.build_side_list())
  {
    const auto & elem = background->elem_ref(elem_id);
    auto [it, added] = node_sets.emplace(bid, 0);
    if (added)
    {
      it->second = MooseMeshUtils::getNextFreeBoundaryID(*mesh);
      const auto & name = src.get_sideset_name(bid);
      dst.nodeset_name(it->second) = "sczm_controls_" + (name.empty() ? std::to_string(bid) : name);
    }
    for (const auto v : elem.nodes_on_side(side))
      dst.add_node(
          libmesh_map_find(masters, Control(elem.subdomain_id(), elem.node_id(v)))->node_ptr(0),
          it->second);
  }
  std::map<subdomain_id_type, boundary_id_type> grain_nodesets;
  for (const auto & [key, master] : masters)
  {
    auto [pos, inserted] = grain_nodesets.emplace(key.first, 0);
    if (inserted)
    {
      pos->second = MooseMeshUtils::getNextFreeBoundaryID(*mesh);
      dst.nodeset_name(pos->second) = "sczm_grain_" + std::to_string(key.first);
    }
    dst.add_node(master->node_ptr(0), pos->second);
  }
  return mesh;
}
