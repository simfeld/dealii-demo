// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2006 - 2024 by the deal.II authors
// Original author: Wolfgang Bangerth
// Modified in 2026 for deal.II in the browser
//
// The wave equation, adapted from examples/step-23/step-23.cc of deal.II.

#include "common.h"

#include <deal.II/base/function.h>
#include <deal.II/base/quadrature_lib.h>
#include <deal.II/dofs/dof_tools.h>
#include <deal.II/fe/fe_q.h>
#include <deal.II/fe/mapping_q1.h>
#include <deal.II/grid/grid_generator.h>
#include <deal.II/lac/dynamic_sparsity_pattern.h>
#include <deal.II/lac/precondition.h>
#include <deal.II/lac/solver_cg.h>
#include <deal.II/lac/sparse_matrix.h>
#include <deal.II/numerics/matrix_creator.h>
#include <deal.II/numerics/matrix_tools.h>
#include <deal.II/numerics/vector_tools.h>

#include <map>

namespace
{
  // Waves enter through an opening in the left side; the rest of the boundary
  // is held at zero. With derivative = true, this is the time derivative.
  class Inflow : public Function<2>
  {
  public:
    Inflow(const double frequency,
           const double half_width,
           const double duration,
           const bool   derivative)
      : omega(2 * numbers::PI * frequency)
      , half_width(half_width)
      , duration(duration)
      , derivative(derivative)
    {}
    double value(const Point<2> &p, const unsigned int = 0) const override
    {
      const double t = this->get_time();
      if (t > duration || p[0] >= 0 || std::abs(p[1]) >= half_width)
        return 0;
      return derivative ? omega * std::cos(omega * t) : std::sin(omega * t);
    }

  private:
    const double omega, half_width, duration;
    const bool   derivative;
  };

  class Step23 : public Problem
  {
  public:
    Step23(const int    refinements,
           const double frequency,
           const double half_width,
           const double duration)
      : inflow_u(frequency, half_width, duration, false)
      , inflow_v(frequency, half_width, duration, true)
      , fe(1)
      , dof_handler(triangulation)
    {
      AssertThrow(refinements >= 1 && refinements <= 7,
                  ExcMessage("Step-23 settings are out of range."));
      GridGenerator::hyper_cube(triangulation, -1, 1);
      triangulation.refine_global(refinements);
      dof_handler.distribute_dofs(fe);
      DynamicSparsityPattern dsp(dof_handler.n_dofs());
      DoFTools::make_sparsity_pattern(dof_handler, dsp);
      sparsity_pattern.copy_from(dsp);
      for (auto *matrix : {&mass, &laplace, &system_matrix})
        matrix->reinit(sparsity_pattern);
      MatrixCreator::create_mass_matrix(dof_handler, QGauss<2>(2), mass);
      MatrixCreator::create_laplace_matrix(dof_handler, QGauss<2>(2), laplace);
      for (auto *vector : {&u, &v, &old_u, &old_v, &rhs, &tmp})
        vector->reinit(dof_handler.n_dofs());
    }

    // One step of the Crank-Nicolson scheme. The tutorial's right hand side is
    // zero, so the terms that belong to it are left out.
    bool next(Frame &frame) override
    {
      if (time > 5)
        return false;

      mass.vmult(rhs, old_u);
      mass.vmult(tmp, old_v);
      rhs.add(k, tmp);
      laplace.vmult(tmp, old_u);
      rhs.add(-theta * (1 - theta) * k * k, tmp);
      system_matrix.copy_from(mass);
      system_matrix.add(theta * theta * k * k, laplace);
      frame.stats.iterations = solve(inflow_u, u);

      laplace.vmult(rhs, u);
      rhs *= -theta * k;
      mass.vmult(tmp, old_v);
      rhs += tmp;
      laplace.vmult(tmp, old_u);
      rhs.add(-k * (1 - theta), tmp);
      system_matrix.copy_from(mass);
      frame.stats.iterations += solve(inflow_v, v);

      extract(MappingQ1<2>(), dof_handler, u, first_frame, frame);
      frame.stats.extra =
        (mass.matrix_norm_square(v) + laplace.matrix_norm_square(u)) / 2;
      frame.stats.time = time;

      first_frame = false;
      old_u       = u;
      old_v       = v;
      time += k;
      return true;
    }

  private:
    unsigned int solve(Function<2> &boundary_function, Vector<double> &solution)
    {
      boundary_function.set_time(time);
      std::map<types::global_dof_index, double> boundary_values;
      VectorTools::interpolate_boundary_values(dof_handler,
                                               types::boundary_id(0),
                                               boundary_function,
                                               boundary_values);
      MatrixTools::apply_boundary_values(boundary_values,
                                         system_matrix,
                                         solution,
                                         rhs);
      SolverControl            solver_control(1000, 1e-8 * rhs.l2_norm());
      SolverCG<Vector<double>> cg(solver_control);
      cg.solve(system_matrix, solution, rhs, PreconditionIdentity());
      return solver_control.last_step();
    }

    static constexpr double k = 1. / 64, theta = 0.5;

    Inflow               inflow_u, inflow_v;
    double               time        = k;
    bool                 first_frame = true;
    Triangulation<2>     triangulation;
    const FE_Q<2>        fe;
    DoFHandler<2>        dof_handler;
    SparsityPattern      sparsity_pattern;
    SparseMatrix<double> mass, laplace, system_matrix;
    Vector<double>       u, v, old_u, old_v, rhs, tmp;
  };
} // namespace

std::unique_ptr<Problem> make_step23(const double *args)
{
  return std::make_unique<Step23>(args[0], args[1], args[2], args[3]);
}
