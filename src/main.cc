// SPDX-License-Identifier: LGPL-2.1-or-later
//
// The functions that JavaScript (site/worker.js) calls.

#include "common.h"

#include <deal.II/base/exceptions.h>

#include <functional>
#include <string>

namespace
{
  std::unique_ptr<Problem> problem;
  Frame                    frame;
  std::string              error_message;

  int guarded(const std::function<int()> &run)
  {
    try
      {
        return run();
      }
    catch (const std::exception &e)
      {
        error_message = e.what();
      }
    catch (...)
      {
        error_message = "Unknown error in the solver.";
      }
    problem.reset();
    return -1;
  }
} // namespace

extern "C"
{
  // Both return -1 on failure; then see error_text().
  int start(int step, double a, double b, double c, double d)
  {
    return guarded([&] {
      const double args[] = {a, b, c, d};
      problem.reset();
      switch (step)
        {
          case 3:
            problem = make_step3(args);
            break;
          case 6:
            problem = make_step6(args);
            break;
          case 8:
            problem = make_step8(args);
            break;
          case 15:
            problem = make_step15(args);
            break;
          case 23:
            problem = make_step23(args);
            break;
          case 26:
            problem = make_step26(args);
            break;
          case 38:
            problem = make_step38(args);
            break;
          default:
            AssertThrow(false, ExcMessage("There is no such example."));
        }
      return 0;
    });
  }

  // Returns 1 if there is a new frame, 0 when the problem is finished.
  int next()
  {
    return guarded([] {
      frame = Frame();
      if (problem && problem->next(frame))
        return 1;
      problem.reset();
      return 0;
    });
  }

  const char *error_text() { return error_message.c_str(); }

  const float    *points() { return frame.points.data(); }
  int             points_size() { return frame.points.size(); }
  const float    *values() { return frame.values.data(); }
  int             values_size() { return frame.values.size(); }
  const float    *vectors() { return frame.vectors.data(); }
  int             vectors_size() { return frame.vectors.size(); }
  const uint32_t *quads() { return frame.quads.data(); }
  int             quads_size() { return frame.quads.size(); }
  const uint32_t *lines() { return frame.lines.data(); }
  int             lines_size() { return frame.lines.size(); }
  const double   *stats() { return &frame.stats.cells; }
  int             stats_size() { return sizeof(Frame::Stats) / sizeof(double); }
}
