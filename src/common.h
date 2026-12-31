// SPDX-License-Identifier: LGPL-2.1-or-later
//
// Shared by all tutorials: the interface between a solver and JavaScript, and
// the conversion of a finite element solution into arrays for vtk.js.
#pragma once

#include <deal.II/base/quadrature.h>
#include <deal.II/dofs/dof_handler.h>
#include <deal.II/fe/fe.h>
#include <deal.II/fe/fe_values.h>
#include <deal.II/fe/mapping.h>
#include <deal.II/grid/tria.h>
#include <deal.II/lac/vector.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

using namespace dealii;

// One picture: a cycle, a Newton step or a time step.
struct Frame
{
  std::vector<float>    values;  // solution at every sample point
  std::vector<float>    vectors; // displacement (x, y, z), or empty
  std::vector<float>    points;  // x, y, z; empty if the mesh has not changed
  std::vector<uint32_t> quads;   // 4, a, b, c, d for every quad
  std::vector<uint32_t> lines;   // n, p_1, ..., p_n: outline of every cell

  // The order of these numbers is known to pages.mjs and main.js.
  struct Stats
  {
    double cells, dofs, iterations, min, max;
    double extra; // error estimate, residual, energy, ...
    double time;  // time, or number of the Newton step
  } stats{};
};

class Problem
{
public:
  virtual ~Problem() = default;
  // Compute the next frame. Returns false when there are no more.
  virtual bool next(Frame &frame) = 0;
};

// One factory per tutorial; the arguments come from the sliders on its page.
std::unique_ptr<Problem> make_step3(const double *args);
std::unique_ptr<Problem> make_step6(const double *args);
std::unique_ptr<Problem> make_step8(const double *args);
std::unique_ptr<Problem> make_step15(const double *args);
std::unique_ptr<Problem> make_step23(const double *args);
std::unique_ptr<Problem> make_step26(const double *args);
std::unique_ptr<Problem> make_step38(const double *args);

// Sample the solution at (degree+1)^2 points of each cell. If the solution is a
// displacement, its length becomes the value that is shown.
template <int spacedim>
void extract(const Mapping<2, spacedim>    &mapping,
             const DoFHandler<2, spacedim> &dof_handler,
             const Vector<double>          &solution,
             const bool                     with_mesh,
             Frame                         &frame)
{
  const FiniteElement<2, spacedim> &fe        = dof_handler.get_fe();
  const bool                        is_vector = fe.n_components() > 1;
  const unsigned int                d = fe.degree, n = d + 1;

  std::vector<Point<2>> sample_points;
  for (unsigned int j = 0; j < n; ++j)
    for (unsigned int i = 0; i < n; ++i)
      sample_points.emplace_back(double(i) / d, double(j) / d);
  FEValues<2, spacedim> sampler(mapping,
                                fe,
                                Quadrature<2>(sample_points),
                                update_values | update_quadrature_points);
  std::vector<double>         values(sample_points.size());
  std::vector<Vector<double>> vectors(sample_points.size(),
                                      Vector<double>(fe.n_components()));

  for (const auto &cell : dof_handler.active_cell_iterators())
    {
      const uint32_t first = frame.values.size();
      sampler.reinit(cell);
      if (is_vector)
        {
          sampler.get_function_values(solution, vectors);
          for (const auto &u : vectors)
            {
              frame.values.push_back(u.l2_norm());
              frame.vectors.insert(frame.vectors.end(),
                                   {float(u[0]), float(u[1]), 0.f});
            }
        }
      else
        {
          sampler.get_function_values(solution, values);
          frame.values.insert(frame.values.end(), values.begin(), values.end());
        }
      if (!with_mesh)
        continue;

      for (const unsigned int q : sampler.quadrature_point_indices())
        for (unsigned int c = 0; c < 3; ++c)
          frame.points.push_back(
            c < spacedim ? sampler.quadrature_point(q)[c] : 0.);
      for (unsigned int j = 0; j < d; ++j)
        for (unsigned int i = 0; i < d; ++i)
          {
            const uint32_t a = first + j * n + i;
            frame.quads.insert(frame.quads.end(),
                               {4u, a, a + 1, a + n + 1, a + n});
          }
      frame.lines.push_back(4 * d + 1);
      for (unsigned int i = 0; i < d; ++i)
        frame.lines.push_back(first + i);
      for (unsigned int j = 0; j < d; ++j)
        frame.lines.push_back(first + j * n + d);
      for (unsigned int i = d; i > 0; --i)
        frame.lines.push_back(first + d * n + i);
      for (unsigned int j = d; j > 0; --j)
        frame.lines.push_back(first + j * n);
      frame.lines.push_back(first);
    }

  const auto [min, max] =
    std::minmax_element(frame.values.begin(), frame.values.end());
  frame.stats.cells = dof_handler.get_triangulation().n_active_cells();
  frame.stats.dofs  = dof_handler.n_dofs();
  frame.stats.min   = *min;
  frame.stats.max   = *max;
}
