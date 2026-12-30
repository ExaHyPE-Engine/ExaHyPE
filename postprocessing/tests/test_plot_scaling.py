# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import pathlib
import tempfile
import unittest

import matplotlib

from postprocessing.plot_scaling import THEMES
from postprocessing.plot_scaling import Run
from postprocessing.plot_scaling import Series
from postprocessing.plot_scaling import _create_figure
from postprocessing.plot_scaling import _grid_label
from postprocessing.plot_scaling import _parallel_efficiency
from postprocessing.plot_scaling import _read_run
from postprocessing.plot_scaling import _read_runs
from postprocessing.plot_scaling import _series_label

LOG = """
Rank:0 Info │     Dimensions              3                                    │
Rank:0 Info │     MPI                     512 Ranks on 256 Nodes                │
Rank:0 Info │     OpenMP                  45 Threads                            │
Rank:0 Info │     Communication Thread    On                                    │
Rank:0 Info │     Cells                531,441  (Refined 20,440)               │
Rank:0 Info │     Load Balance         99.85 %  (1,026 .. 1,053 Cells/Rank)     │
Rank:0 Info │     Average Time Step    0.0404 s  (49 Steps)                   │
Rank:0 Info │     Average Performance  1.3147e+07 Cell/s · 1.1501e+11 DoF/s    │
"""


def run_of(number_of_nodes, time_per_step, number_of_cells=531441, dimensions=3):
    return Run(
        number_of_nodes,
        dimensions,
        number_of_cells,
        time_per_step,
        number_of_cells * 8748 / time_per_step,
    )


RUNS = [run_of(2, 4.0), run_of(4, 2.1), run_of(8, 1.1)]


class PlotScalingTest(unittest.TestCase):
    def test_a_log_reports_nodes_grid_time_and_rate(self):
        run = _read_run(LOG)
        self.assertEqual(run.number_of_nodes, 256)
        self.assertEqual(run.dimensions, 3)
        self.assertEqual(run.number_of_cells, 531441)
        self.assertAlmostEqual(run.time_per_step, 0.0404)
        self.assertAlmostEqual(run.degrees_of_freedom_per_second, 1.1501e11)

    def test_a_run_on_one_node_counts(self):
        run = _read_run(LOG.replace("512 Ranks on 256 Nodes", "1 Rank on 1 Node"))
        self.assertEqual(run.number_of_nodes, 1)

    def test_a_run_that_ended_early_is_left_out(self):
        self.assertIsNone(_read_run("512 Ranks on 256 Nodes\nKilled by signal 9\n"))
        with tempfile.TemporaryDirectory() as directory:
            folder = pathlib.Path(directory)
            (folder / "run-1.log").write_text(LOG, encoding="utf-8")
            (folder / "run-2.log").write_text("Killed\n", encoding="utf-8")
            runs = _read_runs([str(folder / "run-*.log")])
        self.assertEqual(len(runs), 1)

    def test_the_runs_come_sorted_by_their_number_of_nodes(self):
        with tempfile.TemporaryDirectory() as directory:
            folder = pathlib.Path(directory)
            (folder / "a.log").write_text(LOG, encoding="utf-8")
            (folder / "b.log").write_text(
                LOG.replace("512 Ranks on 256 Nodes", "8 Ranks on 4 Nodes"),
                encoding="utf-8",
            )
            runs = _read_runs([str(folder / "*.log")])
        self.assertEqual([run.number_of_nodes for run in runs], [4, 256])

    def test_repetitions_give_their_median_and_the_fastest_layout_wins(self):
        def log_with(rate, threads, communication_thread):
            return (
                LOG.replace("1.1501e+11", rate)
                .replace("45 Threads", f"{threads} Threads")
                .replace("Thread    On", f"Thread    {communication_thread}")
            )

        with tempfile.TemporaryDirectory() as directory:
            folder = pathlib.Path(directory)
            for index, rate in enumerate(["1.0e+11", "3.0e+11", "2.0e+11"]):
                (folder / f"ct-{index}.log").write_text(
                    log_with(rate, 45, "On"), encoding="utf-8"
                )
            for index, rate in enumerate(["1.5e+11", "1.6e+11"]):
                (folder / f"plain-{index}.log").write_text(
                    log_with(rate, 48, "Off"), encoding="utf-8"
                )
            runs = _read_runs([str(folder / "*.log")])
        self.assertEqual(len(runs), 1)
        self.assertAlmostEqual(runs[0].degrees_of_freedom_per_second, 2.0e11)
        self.assertEqual(
            runs[0].layout, "2 ranks per node x 45 threads + communication thread"
        )

    def test_two_grids_in_one_series_stop_the_script(self):
        with tempfile.TemporaryDirectory() as directory:
            folder = pathlib.Path(directory)
            (folder / "a.log").write_text(LOG, encoding="utf-8")
            (folder / "b.log").write_text(
                LOG.replace("531,441", "14,348,907"), encoding="utf-8"
            )
            with self.assertRaises(SystemExit):
                _read_runs([str(folder / "*.log")])

    def test_a_label_shows_the_cells_per_axis_of_the_logged_dimensions(self):
        self.assertEqual(_grid_label(run_of(2, 1.0, 729, dimensions=2)), "$27^2$")
        self.assertEqual(_grid_label(run_of(2, 1.0, 729, dimensions=3)), "$9^3$")
        self.assertEqual(_grid_label(run_of(2, 1.0, 1000, dimensions=2)), "1,000 cells")

    def test_the_efficiency_follows_the_rate_against_the_fewest_nodes(self):
        efficiency = _parallel_efficiency(
            [run_of(2, 4.0), run_of(4, 2.0), run_of(8, 1.25)]
        )
        self.assertEqual(len(efficiency), 3)
        for value, expected in zip(efficiency, [1.0, 1.0, 0.8]):
            self.assertAlmostEqual(value, expected)

    def test_a_power_label_becomes_math_text(self):
        self.assertEqual(_series_label("81^3"), "$81^3$")
        self.assertEqual(_series_label("LUMI"), "LUMI")

    def test_the_figure_shows_scaling_and_efficiency_side_by_side(self):
        later = [run_of(8, 1.0, 14348907), run_of(16, 0.55, 14348907)]
        figure = _create_figure(
            [Series("81^3", RUNS), Series("243^3", later)],
            ("Number of Cores", 48.0),
            None,
        )
        throughput_axis, efficiency_axis = figure.axes[0], figure.axes[1]
        self.assertEqual(throughput_axis.get_yscale(), "log")
        self.assertEqual(efficiency_axis.get_yscale(), "linear")
        self.assertEqual(throughput_axis.child_axes[0].get_xlabel(), "Number of Cores")
        labels = [text.get_text() for text in figure.legends[0].get_texts()]
        self.assertEqual(labels, ["$81^3$", "$243^3$", "Ideal"])
        efficiency = efficiency_axis.get_lines()[1].get_ydata()
        self.assertAlmostEqual(efficiency[0], 100.0)

    def test_the_dark_theme_colours_the_background_and_the_text(self):
        figure = _create_figure([Series("81^3", RUNS)], None, "LUMI", "dark")
        self.assertEqual(
            matplotlib.colors.to_hex(figure.get_facecolor()),
            THEMES["dark"]["background"],
        )
        self.assertEqual(figure.texts[0].get_color(), THEMES["dark"]["text"])
        series = figure.axes[0].get_lines()[1]
        self.assertEqual(series.get_color(), THEMES["dark"]["series"][0])


if __name__ == "__main__":
    unittest.main()
