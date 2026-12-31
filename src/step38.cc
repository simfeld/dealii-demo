// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010 - 2025 by the deal.II authors
// Original authors: Andrea Bonito, Sebastian Pauletti
// Modified in 2026 for deal.II in the browser
//
// The Laplace-Beltrami equation on a half sphere, adapted from
// examples/step-38/step-38.cc of deal.II.

#include "common.h"

#include <deal.II/base/function.h>
#include <deal.II/base/quadrature_lib.h>
#include <deal.II/dofs/dof_tools.h>
#include <deal.II/fe/fe_q.h>
#include <deal.II/fe/mapping_q.h>
#include <deal.II/grid/grid_generator.h>
#include <deal.II/grid/manifold_lib.h>
#include <deal.II/lac/dynamic_sparsity_pattern.h>
#include <deal.II/lac/full_matrix.h>
#include <deal.II/lac/precondition.h>
#include <deal.II/lac/solver_cg.h>
#include <deal.II/lac/sparse_matrix.h>
#include <deal.II/numerics/matrix_tools.h>
#include <deal.II/numerics/vector_tools.h>

#include <map>

namespace
{
  using numbers::PI;

  // The exact solution, which the right hand side below is made from.
  class Solution : public Function<3>
  {
  public:
    double value(const Point<3> &p, const unsigned int = 0) const override
    {
      return std::sin(PI * p[0]) * std::cos(PI * p[1]) * std::exp(p[2]);
    }
    Tensor<1, 3> gradient(const Point<3> &p, const unsigned int = 0) const override
    {
      const double sx = std::sin(PI * p[0]), cx = std::cos(PI * p[0]);
      const double sy = std::sin(PI * p[1]), cy = std::cos(PI * p[1]);
      return Tensor<1, 3>({PI * cx * cy, -PI * sx * sy, sx * cy}) *
             std::exp(p[2]);
    }
  };

  double right_hand_side(const Point<3> &p)
  {
    const double sx = std::sin(PI * p[0]), cx = std::cos(PI * p[0]);
    const double sy = std::sin(PI * p[1]), cy = std::cos(PI * p[1]);
    Tensor<2, 3> hessian;
    hessian[0][0] = hessian[1][1] = -PI * PI * sx * cy;
    hessian[2][2]                 = sx * cy;
    hessian[0][1] = hessian[1][0] = -PI * PI * cx * sy;
    hessian[0][2] = hessian[2][0] = PI * cx * cy;
    hessian[1][2] = hessian[2][1] = -PI * sx * sy;
    hessian *= std::exp(p[2]);
    const Tensor<1, 3> gradient = Solution().gradient(p);
    const Tensor<1, 3> normal   = p / p.norm();
    return -trace(hessian) + 2 * (gradient * normal) +
           (hessian * normal) * normal;
  }

  class Step38 : public Problem
  {
  public:
    Step38(const int refinements, const int degree)
      : refinements(refinements)
      , fe(degree)
      , mapping(degree)
    {
      AssertThrow(refinements >= 0 && refinements <= 5 && degree <= 3,
                  ExcMessage("Step-38 settings are out of range."));
    }

    bool next(Frame &frame) override
    {
      if (done)
        return false;
      done = true;

      Triangulation<2, 3> triangulation;
      {
        Triangulation<3> volume_mesh;
        GridGenerator::half_hyper_ball(volume_mesh);
        GridGenerator::extract_boundary_mesh(volume_mesh,
                                             triangulation,
                                             std::set<types::boundary_id>{0});
      }
      triangulation.set_all_manifold_ids(0);
      triangulation.set_manifold(0, SphericalManifold<2, 3>());
      triangulation.refine_global(refinements);

      DoFHandler<2, 3> dof_handler(triangulation);
      dof_handler.distribute_dofs(fe);
      DynamicSparsityPattern dsp(dof_handler.n_dofs());
      DoFTools::make_sparsity_pattern(dof_handler, dsp);
      SparsityPattern sparsity_pattern;
      sparsity_pattern.copy_from(dsp);
      SparseMatrix<double> system_matrix(sparsity_pattern);
      Vector<double>       solution(dof_handler.n_dofs());
      Vector<double>       system_rhs(dof_handler.n_dofs());

      const QGauss<2>    quadrature(2 * fe.degree);
      FEValues<2, 3>     fe_values(mapping,
                               fe,
                               quadrature,
                               update_values | update_gradients |
                                 update_quadrature_points | update_JxW_values);
      const unsigned int dofs_per_cell = fe.n_dofs_per_cell();
      FullMatrix<double> cell_matrix(dofs_per_cell, dofs_per_cell);
      Vector<double>     cell_rhs(dofs_per_cell);
      std::vector<types::global_dof_index> dof_indices(dofs_per_cell);
      for (const auto &cell : dof_handler.active_cell_iterators())
        {
          cell_matrix = 0;
          cell_rhs    = 0;
          fe_values.reinit(cell);
          for (const unsigned int q : fe_values.quadrature_point_indices())
            {
              const double f = right_hand_side(fe_values.quadrature_point(q));
              for (const unsigned int i : fe_values.dof_indices())
                {
                  for (const unsigned int j : fe_values.dof_indices())
                    cell_matrix(i, j) += fe_values.shape_grad(i, q) *
                                         fe_values.shape_grad(j, q) *
                                         fe_values.JxW(q);
                  cell_rhs(i) +=
                    fe_values.shape_value(i, q) * f * fe_values.JxW(q);
                }
            }
          cell->get_dof_indices(dof_indices);
          system_matrix.add(dof_indices, cell_matrix);
          system_rhs.add(dof_indices, cell_rhs);
        }
      std::map<types::global_dof_index, double> boundary_values;
      VectorTools::interpolate_boundary_values(
        mapping, dof_handler, types::boundary_id(0), Solution(), boundary_values);
      MatrixTools::apply_boundary_values(
        boundary_values, system_matrix, solution, system_rhs, false);

      SolverControl solver_control(5000, 1e-7 * system_rhs.l2_norm());
      SolverCG<Vector<double>> cg(solver_control);
      PreconditionSSOR<SparseMatrix<double>> preconditioner;
      preconditioner.initialize(system_matrix, 1.2);
      cg.solve(system_matrix, solution, system_rhs, preconditioner);
      frame.stats.iterations = solver_control.last_step();

      extract(mapping, dof_handler, solution, true, frame);

      Vector<float> difference(triangulation.n_active_cells());
      VectorTools::integrate_difference(mapping,
                                        dof_handler,
                                        solution,
                                        Solution(),
                                        difference,
                                        QGauss<2>(2 * fe.degree + 1),
                                        VectorTools::H1_norm);
      frame.stats.extra = VectorTools::compute_global_error(triangulation,
                                                            difference,
                                                            VectorTools::H1_norm);
      return true;
    }

  private:
    const int            refinements;
    const FE_Q<2, 3>     fe;
    const MappingQ<2, 3> mapping;
    bool                 done = false;
  };
} // namespace

std::unique_ptr<Problem> make_step38(const double *args)
{
  return std::make_unique<Step38>(args[0], args[1]);
}
