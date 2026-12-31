// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2000 - 2025 by the deal.II authors
// Modified in 2026 for deal.II in the browser
//
// Linear elasticity, adapted from examples/step-8/step-8.cc of deal.II.

#include "common.h"

#include <deal.II/base/function.h>
#include <deal.II/base/quadrature_lib.h>
#include <deal.II/dofs/dof_tools.h>
#include <deal.II/fe/fe_q.h>
#include <deal.II/fe/fe_system.h>
#include <deal.II/fe/mapping_q1.h>
#include <deal.II/grid/grid_generator.h>
#include <deal.II/grid/grid_refinement.h>
#include <deal.II/lac/affine_constraints.h>
#include <deal.II/lac/dynamic_sparsity_pattern.h>
#include <deal.II/lac/full_matrix.h>
#include <deal.II/lac/precondition.h>
#include <deal.II/lac/solver_cg.h>
#include <deal.II/lac/sparse_matrix.h>
#include <deal.II/numerics/error_estimator.h>
#include <deal.II/numerics/vector_tools.h>

namespace
{
  // Two forces to the right around (0.5, 0) and (-0.5, 0), one upwards at (0, 0).
  Tensor<1, 2> force(const Point<2> &p)
  {
    Tensor<1, 2> f;
    if (p.distance_square(Point<2>(0.5, 0)) < 0.2 * 0.2 ||
        p.distance_square(Point<2>(-0.5, 0)) < 0.2 * 0.2)
      f[0] = 1;
    if (p.square() < 0.2 * 0.2)
      f[1] = 1;
    return f;
  }

  class Step8 : public Problem
  {
  public:
    Step8(const int n_cycles, const double lambda, const double mu)
      : n_cycles(n_cycles)
      , lambda(lambda)
      , mu(mu)
      , fe(FE_Q<2>(1), 2)
      , dof_handler(triangulation)
    {
      AssertThrow(n_cycles <= 8 && lambda >= 0 && mu > 0,
                  ExcMessage("Step-8 settings are out of range."));
    }

    bool next(Frame &frame) override
    {
      if (cycle == n_cycles)
        return false;
      if (cycle == 0)
        {
          GridGenerator::hyper_cube(triangulation, -1, 1);
          triangulation.refine_global(4);
        }
      else
        refine();
      ++cycle;
      frame.stats.iterations = solve();
      extract(MappingQ1<2>(), dof_handler, solution, true, frame);
      return true;
    }

  private:
    unsigned int solve()
    {
      dof_handler.distribute_dofs(fe);
      AffineConstraints<double> constraints;
      DoFTools::make_hanging_node_constraints(dof_handler, constraints);
      VectorTools::interpolate_boundary_values(dof_handler,
                                               types::boundary_id(0),
                                               Functions::ZeroFunction<2>(2),
                                               constraints);
      constraints.close();

      DynamicSparsityPattern dsp(dof_handler.n_dofs());
      DoFTools::make_sparsity_pattern(dof_handler, dsp, constraints, false);
      SparsityPattern sparsity_pattern;
      sparsity_pattern.copy_from(dsp);
      SparseMatrix<double> system_matrix(sparsity_pattern);
      Vector<double>       system_rhs(dof_handler.n_dofs());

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
              const Tensor<1, 2> f   = force(fe_values.quadrature_point(q));
              const double       JxW = fe_values.JxW(q);
              for (const unsigned int i : fe_values.dof_indices())
                {
                  const unsigned int ci     = fe.system_to_component_index(i).first;
                  const Tensor<1, 2> grad_i = fe_values.shape_grad(i, q);
                  for (const unsigned int j : fe_values.dof_indices())
                    {
                      const unsigned int cj = fe.system_to_component_index(j).first;
                      const Tensor<1, 2> grad_j = fe_values.shape_grad(j, q);
                      cell_matrix(i, j) +=
                        (grad_i[ci] * grad_j[cj] * lambda +
                         grad_i[cj] * grad_j[ci] * mu +
                         (ci == cj ? grad_i * grad_j * mu : 0.)) *
                        JxW;
                    }
                  cell_rhs(i) += fe_values.shape_value(i, q) * f[ci] * JxW;
                }
            }
          cell->get_dof_indices(dof_indices);
          constraints.distribute_local_to_global(
            cell_matrix, cell_rhs, dof_indices, system_matrix, system_rhs);
        }

      solution.reinit(dof_handler.n_dofs());
      SolverControl            solver_control(5000, 1e-6 * system_rhs.l2_norm());
      SolverCG<Vector<double>> cg(solver_control);
      PreconditionSSOR<SparseMatrix<double>> preconditioner;
      preconditioner.initialize(system_matrix, 1.2);
      cg.solve(system_matrix, solution, system_rhs, preconditioner);
      constraints.distribute(solution);
      return solver_control.last_step();
    }

    void refine()
    {
      Vector<float> error_per_cell(triangulation.n_active_cells());
      KellyErrorEstimator<2>::estimate(
        dof_handler, QGauss<1>(fe.degree + 1), {}, solution, error_per_cell);
      GridRefinement::refine_and_coarsen_fixed_number(triangulation,
                                                      error_per_cell,
                                                      0.3,
                                                      0.03);
      triangulation.execute_coarsening_and_refinement();
    }

    const int         n_cycles;
    const double      lambda, mu;
    int               cycle = 0;
    Triangulation<2>  triangulation;
    const FESystem<2> fe;
    DoFHandler<2>     dof_handler;
    Vector<double>    solution;
  };
} // namespace

std::unique_ptr<Problem> make_step8(const double *args)
{
  return std::make_unique<Step8>(args[0], args[1], args[2]);
}
