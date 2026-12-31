// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 - 2024 by the deal.II authors
// Original author: Wolfgang Bangerth
// Modified in 2026 for deal.II in the browser
//
// The heat equation on a mesh that changes over time, adapted from
// examples/step-26/step-26.cc of deal.II.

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
#include <deal.II/lac/precondition.h>
#include <deal.II/lac/solver_cg.h>
#include <deal.II/lac/sparse_matrix.h>
#include <deal.II/numerics/error_estimator.h>
#include <deal.II/numerics/matrix_creator.h>
#include <deal.II/numerics/matrix_tools.h>
#include <deal.II/numerics/solution_transfer.h>
#include <deal.II/numerics/vector_tools.h>

#include <map>

namespace
{
  // Two heat sources that take turns: one in the lower right part of the
  // domain, one in the upper part.
  class HeatSource : public Function<2>
  {
  public:
    HeatSource(const double period)
      : period(period)
    {}
    double value(const Point<2> &p, const unsigned int = 0) const override
    {
      const double t     = this->get_time() / period;
      const double phase = t - std::floor(t);
      if (phase <= 0.2)
        return p[0] > 0.5 && p[1] > -0.5 ? 1 : 0;
      if (phase >= 0.5 && phase <= 0.7)
        return p[0] > -0.5 && p[1] > 0.5 ? 1 : 0;
      return 0;
    }

  private:
    const double period;
  };

  class Step26 : public Problem
  {
  public:
    Step26(const double period, const int n_adaptive_levels)
      : n_adaptive_levels(n_adaptive_levels)
      , source(period)
      , fe(1)
      , dof_handler(triangulation)
    {
      AssertThrow(period > 0 && n_adaptive_levels >= 0 && n_adaptive_levels <= 5,
                  ExcMessage("Step-26 settings are out of range."));
      GridGenerator::hyper_L(triangulation);
      triangulation.refine_global(min_level);
      setup_system();
      // Take the first step a few times over, to find a good initial mesh.
      for (int i = 0; i < n_adaptive_levels; ++i)
        {
          old_solution = 0;
          solution     = 0;
          time_step();
          refine_mesh();
        }
      old_solution = 0;
      solution     = 0;
      time         = 0;
    }

    bool next(Frame &frame) override
    {
      if (timestep_number > 0 || !new_mesh)
        {
          if (time > 0.5)
            return false;
          if (timestep_number > 0 && timestep_number % 5 == 0)
            refine_mesh();
          old_solution           = solution;
          frame.stats.iterations = time_step();
          ++timestep_number;
        }
      extract(MappingQ1<2>(), dof_handler, solution, new_mesh, frame);
      frame.stats.time = time;
      new_mesh         = false;
      return true;
    }

  private:
    void setup_system()
    {
      dof_handler.distribute_dofs(fe);
      constraints.clear();
      DoFTools::make_hanging_node_constraints(dof_handler, constraints);
      constraints.close();
      DynamicSparsityPattern dsp(dof_handler.n_dofs());
      DoFTools::make_sparsity_pattern(dof_handler, dsp, constraints, true);
      for (auto *matrix : {&mass, &laplace, &system_matrix})
        matrix->clear();
      sparsity_pattern.copy_from(dsp);
      for (auto *matrix : {&mass, &laplace, &system_matrix})
        matrix->reinit(sparsity_pattern);
      MatrixCreator::create_mass_matrix(dof_handler, QGauss<2>(2), mass);
      MatrixCreator::create_laplace_matrix(dof_handler, QGauss<2>(2), laplace);
      for (auto *vector : {&solution, &old_solution, &rhs, &tmp})
        vector->reinit(dof_handler.n_dofs());
      new_mesh = true;
    }

    unsigned int time_step()
    {
      time += k;
      mass.vmult(rhs, old_solution);
      laplace.vmult(tmp, old_solution);
      rhs.add(-(1 - theta) * k, tmp);
      source.set_time(time);
      VectorTools::create_right_hand_side(dof_handler, QGauss<2>(2), source, tmp);
      rhs.add(theta * k, tmp);
      source.set_time(time - k);
      VectorTools::create_right_hand_side(dof_handler, QGauss<2>(2), source, tmp);
      rhs.add((1 - theta) * k, tmp);

      system_matrix.copy_from(mass);
      system_matrix.add(theta * k, laplace);
      constraints.condense(system_matrix, rhs);
      std::map<types::global_dof_index, double> boundary_values;
      VectorTools::interpolate_boundary_values(dof_handler,
                                               types::boundary_id(0),
                                               Functions::ZeroFunction<2>(),
                                               boundary_values);
      MatrixTools::apply_boundary_values(boundary_values,
                                         system_matrix,
                                         solution,
                                         rhs);

      SolverControl            solver_control(1000, 1e-8 * rhs.l2_norm());
      SolverCG<Vector<double>> cg(solver_control);
      PreconditionSSOR<SparseMatrix<double>> preconditioner;
      preconditioner.initialize(system_matrix, 1.0);
      cg.solve(system_matrix, solution, rhs, preconditioner);
      constraints.distribute(solution);
      return solver_control.last_step();
    }

    void refine_mesh()
    {
      Vector<float> error_per_cell(triangulation.n_active_cells());
      KellyErrorEstimator<2>::estimate(
        dof_handler, QGauss<1>(fe.degree + 1), {}, solution, error_per_cell);
      GridRefinement::refine_and_coarsen_fixed_fraction(triangulation,
                                                        error_per_cell,
                                                        0.6,
                                                        0.4);
      const unsigned int max_level = min_level + n_adaptive_levels;
      if (triangulation.n_levels() > max_level)
        for (const auto &cell :
             triangulation.active_cell_iterators_on_level(max_level))
          cell->clear_refine_flag();
      for (const auto &cell :
           triangulation.active_cell_iterators_on_level(min_level))
        cell->clear_coarsen_flag();

      SolutionTransfer<2>  solution_transfer(dof_handler);
      const Vector<double> previous_solution = solution;
      triangulation.prepare_coarsening_and_refinement();
      solution_transfer.prepare_for_coarsening_and_refinement(previous_solution);
      triangulation.execute_coarsening_and_refinement();
      setup_system();
      solution_transfer.interpolate(solution);
      constraints.distribute(solution);
    }

    static constexpr double       k = 1. / 500, theta = 0.5;
    static constexpr unsigned int min_level = 2;

    const int                 n_adaptive_levels;
    HeatSource                source;
    double                    time            = 0;
    unsigned int              timestep_number = 0;
    bool                      new_mesh        = true;
    Triangulation<2>          triangulation;
    const FE_Q<2>             fe;
    DoFHandler<2>             dof_handler;
    AffineConstraints<double> constraints;
    SparsityPattern           sparsity_pattern;
    SparseMatrix<double>      mass, laplace, system_matrix;
    Vector<double>            solution, old_solution, rhs, tmp;
  };
} // namespace

std::unique_ptr<Problem> make_step26(const double *args)
{
  return std::make_unique<Step26>(args[0], args[1]);
}
