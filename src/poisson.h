// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 1999 - 2024 by the deal.II authors
// Modified in 2026 for deal.II in the browser
//
// Used by step-3 and step-6.
#pragma once

#include <deal.II/base/function.h>
#include <deal.II/base/quadrature_lib.h>
#include <deal.II/dofs/dof_handler.h>
#include <deal.II/dofs/dof_tools.h>
#include <deal.II/fe/fe_values.h>
#include <deal.II/lac/affine_constraints.h>
#include <deal.II/lac/dynamic_sparsity_pattern.h>
#include <deal.II/lac/full_matrix.h>
#include <deal.II/lac/precondition.h>
#include <deal.II/lac/solver_cg.h>
#include <deal.II/lac/sparse_matrix.h>
#include <deal.II/lac/vector.h>
#include <deal.II/numerics/vector_tools.h>

#include <functional>
#include <vector>

using namespace dealii;

// Assemble and solve -div(a grad u) = f with u = g on the boundary.
inline unsigned int
solve_poisson(const DoFHandler<2>                         &dof_handler,
                           const std::function<double(const Point<2> &)> &a,
                           const double                                 f,
                           const double                                 g,
                           const bool                                   use_ssor,
                           Vector<double>                              &solution)
{
  const FiniteElement<2>   &fe = dof_handler.get_fe();
  AffineConstraints<double> constraints;
  DoFTools::make_hanging_node_constraints(dof_handler, constraints);
  VectorTools::interpolate_boundary_values(
    dof_handler,
    types::boundary_id(0),
    Functions::ConstantFunction<2>(g),
    constraints);
  constraints.close();

  DynamicSparsityPattern dsp(dof_handler.n_dofs());
  DoFTools::make_sparsity_pattern(dof_handler, dsp, constraints, false);
  SparsityPattern sparsity_pattern;
  sparsity_pattern.copy_from(dsp);
  SparseMatrix<double> system_matrix(sparsity_pattern);
  Vector<double>       system_rhs(dof_handler.n_dofs());
  solution.reinit(dof_handler.n_dofs());

  const QGauss<2>    quadrature(fe.degree + 1);
  FEValues<2>        fe_values(fe,
                        quadrature,
                        update_values | update_gradients |
                          update_quadrature_points | update_JxW_values);
  const unsigned int dofs_per_cell = fe.n_dofs_per_cell();
  FullMatrix<double> cell_matrix(dofs_per_cell, dofs_per_cell);
  Vector<double>     cell_rhs(dofs_per_cell);
  std::vector<types::global_dof_index> dof_indices(dofs_per_cell);

  for (const auto &cell : dof_handler.active_cell_iterators())
    {
      fe_values.reinit(cell);
      cell_matrix = 0;
      cell_rhs    = 0;
      for (const unsigned int q : fe_values.quadrature_point_indices())
        {
          const double a_JxW =
            a(fe_values.quadrature_point(q)) * fe_values.JxW(q);
          for (const unsigned int i : fe_values.dof_indices())
            {
              for (const unsigned int j : fe_values.dof_indices())
                cell_matrix(i, j) += a_JxW * (fe_values.shape_grad(i, q) *
                                              fe_values.shape_grad(j, q));
              cell_rhs(i) += f * fe_values.shape_value(i, q) * fe_values.JxW(q);
            }
        }
      cell->get_dof_indices(dof_indices);
      constraints.distribute_local_to_global(
        cell_matrix, cell_rhs, dof_indices, system_matrix, system_rhs);
    }

  SolverControl solver_control(5000, 1e-6 * system_rhs.l2_norm());
  SolverCG<Vector<double>> solver(solver_control);
  if (use_ssor)
    {
      PreconditionSSOR<SparseMatrix<double>> preconditioner;
      preconditioner.initialize(system_matrix, 1.2);
      solver.solve(system_matrix, solution, system_rhs, preconditioner);
    }
  else
    solver.solve(system_matrix, solution, system_rhs, PreconditionIdentity());
  constraints.distribute(solution);
  return solver_control.last_step();
}
