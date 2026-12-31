// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2012 - 2024 by the deal.II authors
// Original author: Sven Wetterauer
// Modified in 2026 for deal.II in the browser
//
// The minimal surface equation and Newton's method, adapted from
// examples/step-15/step-15.cc of deal.II.

#include "common.h"

#include <deal.II/base/function.h>
#include <deal.II/base/quadrature_lib.h>
#include <deal.II/dofs/dof_tools.h>
#include <deal.II/fe/fe_q.h>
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
#include <deal.II/numerics/solution_transfer.h>
#include <deal.II/numerics/vector_tools.h>

#include <stdexcept>

namespace
{
  class BoundaryValues : public Function<2>
  {
  public:
    BoundaryValues(const double waves)
      : waves(waves)
    {}
    double value(const Point<2> &p, const unsigned int = 0) const override
    {
      return std::sin(2 * numbers::PI * waves * (p[0] + p[1]));
    }

  private:
    const double waves;
  };

  class Step15 : public Problem
  {
  public:
    Step15(const double alpha, const int n_meshes, const double waves)
      : alpha(alpha)
      , n_meshes(n_meshes)
      , boundary_values(waves)
      , fe(2)
      , dof_handler(triangulation)
    {
      AssertThrow(alpha > 0 && alpha <= 1 && n_meshes <= 6,
                  ExcMessage("Step-15 settings are out of range."));
    }

    // The first frame is the initial guess. Then come five Newton steps on
    // each mesh.
    bool next(Frame &frame) override
    {
      bool new_mesh = false;
      if (n_steps == 0 && !started)
        {
          started = new_mesh = true;
          GridGenerator::hyper_ball(triangulation);
          triangulation.refine_global(2);
          setup_system();
          nonzero_constraints.distribute(solution);
          assemble_system();
        }
      else
        {
          if (n_steps == 5 * n_meshes)
            return false;
          if (n_steps > 0 && n_steps % 5 == 0)
            {
              refine_mesh();
              assemble_system();
              new_mesh = true;
            }
          frame.stats.iterations = newton_step();
          assemble_system();
          ++n_steps;
        }
      extract(MappingQ1<2>(), dof_handler, solution, new_mesh, frame);
      frame.stats.extra = system_rhs.l2_norm(); // the residual
      frame.stats.time  = n_steps;
      return true;
    }

  private:
    void setup_system()
    {
      dof_handler.distribute_dofs(fe);
      solution.reinit(dof_handler.n_dofs());

      zero_constraints.clear();
      DoFTools::make_hanging_node_constraints(dof_handler, zero_constraints);
      VectorTools::interpolate_boundary_values(
        dof_handler, 0, Functions::ZeroFunction<2>(), zero_constraints);
      zero_constraints.close();
      nonzero_constraints.clear();
      DoFTools::make_hanging_node_constraints(dof_handler, nonzero_constraints);
      VectorTools::interpolate_boundary_values(
        dof_handler, 0, boundary_values, nonzero_constraints);
      nonzero_constraints.close();

      DynamicSparsityPattern dsp(dof_handler.n_dofs());
      DoFTools::make_sparsity_pattern(dof_handler, dsp, zero_constraints);
      system_matrix.clear();
      sparsity_pattern.copy_from(dsp);
      system_matrix.reinit(sparsity_pattern);
      system_rhs.reinit(dof_handler.n_dofs());
      update.reinit(dof_handler.n_dofs());
    }

    // The right hand side is the residual of the current solution.
    void assemble_system()
    {
      system_matrix = 0;
      system_rhs    = 0;
      const QGauss<2>    quadrature(fe.degree + 1);
      FEValues<2>        fe_values(fe,
                            quadrature,
                            update_gradients | update_JxW_values);
      const unsigned int dofs_per_cell = fe.n_dofs_per_cell();
      FullMatrix<double> cell_matrix(dofs_per_cell, dofs_per_cell);
      Vector<double>     cell_rhs(dofs_per_cell);
      std::vector<Tensor<1, 2>>            gradients(quadrature.size());
      std::vector<types::global_dof_index> dof_indices(dofs_per_cell);

      for (const auto &cell : dof_handler.active_cell_iterators())
        {
          cell_matrix = 0;
          cell_rhs    = 0;
          fe_values.reinit(cell);
          fe_values.get_function_gradients(solution, gradients);
          for (const unsigned int q : fe_values.quadrature_point_indices())
            {
              const Tensor<1, 2> &grad_u = gradients[q];
              const double        a      = 1. / std::sqrt(1 + grad_u * grad_u);
              for (const unsigned int i : fe_values.dof_indices())
                {
                  const Tensor<1, 2> grad_i = fe_values.shape_grad(i, q);
                  for (const unsigned int j : fe_values.dof_indices())
                    {
                      const Tensor<1, 2> grad_j = fe_values.shape_grad(j, q);
                      cell_matrix(i, j) +=
                        (a * (grad_i * grad_j) -
                         a * a * a * (grad_j * grad_u) * (grad_i * grad_u)) *
                        fe_values.JxW(q);
                    }
                  cell_rhs(i) -= a * (grad_i * grad_u) * fe_values.JxW(q);
                }
            }
          cell->get_dof_indices(dof_indices);
          zero_constraints.distribute_local_to_global(
            cell_matrix, cell_rhs, dof_indices, system_matrix, system_rhs);
        }
    }

    unsigned int newton_step()
    {
      SolverControl            solver_control(dof_handler.n_dofs(),
                                   1e-6 * system_rhs.l2_norm());
      SolverCG<Vector<double>> cg(solver_control);
      PreconditionSSOR<SparseMatrix<double>> preconditioner;
      preconditioner.initialize(system_matrix, 1.2);
      const char *const diverged =
        "Newton's method did not converge. Try a smaller step length.";
      try
        {
          cg.solve(system_matrix, update, system_rhs, preconditioner);
        }
      catch (const SolverControl::NoConvergence &)
        {
          throw std::runtime_error(diverged);
        }
      zero_constraints.distribute(update);
      solution.add(alpha, update);
      // The boundary values lie between -1 and 1, and so does the solution.
      if (!(solution.linfty_norm() < 10))
        throw std::runtime_error(diverged);
      return solver_control.last_step();
    }

    void refine_mesh()
    {
      Vector<float> error_per_cell(triangulation.n_active_cells());
      KellyErrorEstimator<2>::estimate(
        dof_handler, QGauss<1>(fe.degree + 1), {}, solution, error_per_cell);
      GridRefinement::refine_and_coarsen_fixed_number(triangulation,
                                                      error_per_cell,
                                                      0.3,
                                                      0.03);
      triangulation.prepare_coarsening_and_refinement();
      SolutionTransfer<2>  solution_transfer(dof_handler);
      const Vector<double> coarse_solution = solution;
      solution_transfer.prepare_for_coarsening_and_refinement(coarse_solution);
      triangulation.execute_coarsening_and_refinement();
      setup_system();
      solution_transfer.interpolate(solution);
      nonzero_constraints.distribute(solution);
    }

    const double              alpha;
    const int                 n_meshes;
    const BoundaryValues      boundary_values;
    bool                      started = false;
    int                       n_steps = 0;
    Triangulation<2>          triangulation;
    const FE_Q<2>             fe;
    DoFHandler<2>             dof_handler;
    AffineConstraints<double> zero_constraints, nonzero_constraints;
    SparsityPattern           sparsity_pattern;
    SparseMatrix<double>      system_matrix;
    Vector<double>            solution, system_rhs;
    Vector<double>            update; // also the first guess for the next one
  };
} // namespace

std::unique_ptr<Problem> make_step15(const double *args)
{
  return std::make_unique<Step15>(args[0], args[1], args[2]);
}
