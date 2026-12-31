// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 1999 - 2024 by the deal.II authors
// Modified in 2026 for deal.II in the browser
//
// Poisson's equation, adapted from examples/step-3/step-3.cc of deal.II.

#include "common.h"
#include "poisson.h"

#include <deal.II/fe/fe_q.h>
#include <deal.II/fe/mapping_q1.h>
#include <deal.II/grid/grid_generator.h>

namespace
{
  class Step3 : public Problem
  {
  public:
    Step3(const int refinements, const int degree, const double f, const double g)
      : refinements(refinements)
      , fe(degree)
      , f(f)
      , g(g)
    {
      AssertThrow(refinements >= 0 && refinements <= 6 && degree <= 3,
                  ExcMessage("Step-3 settings are out of range."));
    }

    bool next(Frame &frame) override
    {
      if (done)
        return false;
      done = true;

      Triangulation<2> triangulation;
      GridGenerator::hyper_cube(triangulation, -1, 1);
      triangulation.refine_global(refinements);
      DoFHandler<2> dof_handler(triangulation);
      dof_handler.distribute_dofs(fe);

      Vector<double> solution;
      frame.stats.iterations = solve_poisson(
        dof_handler, [](const Point<2> &) { return 1.; }, f, g, false, solution);
      extract(MappingQ1<2>(), dof_handler, solution, true, frame);
      return true;
    }

  private:
    const int     refinements;
    const FE_Q<2> fe;
    const double  f, g;
    bool          done = false;
  };
} // namespace

std::unique_ptr<Problem> make_step3(const double *args)
{
  return std::make_unique<Step3>(args[0], args[1], args[2], args[3]);
}
