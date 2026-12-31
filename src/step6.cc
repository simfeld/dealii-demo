// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2000 - 2024 by the deal.II authors
// Modified in 2026 for deal.II in the browser
//
// Adaptive mesh refinement, adapted from examples/step-6/step-6.cc of deal.II.

#include "common.h"
#include "poisson.h"

#include <deal.II/fe/fe_q.h>
#include <deal.II/fe/mapping_q1.h>
#include <deal.II/grid/grid_generator.h>
#include <deal.II/grid/grid_refinement.h>
#include <deal.II/numerics/error_estimator.h>

namespace
{
  class Step6 : public Problem
  {
  public:
    Step6(const int n_cycles, const int degree, const double inner, const bool adaptive)
      : n_cycles(n_cycles)
      , inner(inner)
      , adaptive(adaptive)
      , fe(degree)
      , dof_handler(triangulation)
    {
      AssertThrow(n_cycles <= 8 && degree <= 3 && inner > 0,
                  ExcMessage("Step-6 settings are out of range."));
    }

    bool next(Frame &frame) override
    {
      if (cycle == n_cycles)
        return false;
      if (cycle == 0)
        {
          GridGenerator::hyper_ball(triangulation);
          triangulation.refine_global(1);
        }
      else if (adaptive)
        {
          GridRefinement::refine_and_coarsen_fixed_number(triangulation,
                                                          error_per_cell,
                                                          0.3,
                                                          0.03);
          triangulation.execute_coarsening_and_refinement();
        }
      else
        triangulation.refine_global(1);
      ++cycle;

      dof_handler.distribute_dofs(fe);
      if (dof_handler.n_dofs() > 60000)
        return false;

      Vector<double> solution;
      frame.stats.iterations = solve_poisson(
        dof_handler,
        [this](const Point<2> &p) {
          return p.square() < 0.5 * 0.5 ? inner : 1.;
        },
        1.,
        0.,
        true,
        solution);
      extract(MappingQ1<2>(), dof_handler, solution, true, frame);

      error_per_cell.reinit(triangulation.n_active_cells());
      KellyErrorEstimator<2>::estimate(
        dof_handler, QGauss<1>(fe.degree + 1), {}, solution, error_per_cell);
      frame.stats.extra = error_per_cell.l2_norm();
      return true;
    }

  private:
    const int        n_cycles;
    const double     inner;
    const bool       adaptive;
    int              cycle = 0;
    Triangulation<2> triangulation;
    const FE_Q<2>    fe;
    DoFHandler<2>    dof_handler;
    Vector<float>    error_per_cell;
  };
} // namespace

std::unique_ptr<Problem> make_step6(const double *args)
{
  return std::make_unique<Step6>(args[0], args[1], args[2], args[3] != 0);
}
