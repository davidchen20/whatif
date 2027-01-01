import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "analysis"))
from baseline import compare
from affordability import load, reconcile, summarize


class AffordabilityTest(unittest.TestCase):
    def test_baseline_checks(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            subprocess.run([ROOT / "build" / "whatif_affordability",
                            root / "seed-42", "42", "200", "--baseline"], check=True)
            summary, bands = compare(root)
            self.assertTrue((summary.blocked <= summary.borrowing).all())
            self.assertTrue((summary.avg_unfunded >= 0).all())
            self.assertTrue((summary.query("scenario == 'baseline'").receives_67plus == 0).all())
            self.assertTrue((summary.query("scenario == 'payroll'").receives_67plus > 0).all())
            self.assertEqual(set(bands.age), {"20-24", "25-54", "55-64", "65-74", "75+"})

    def test_lifecycle(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            subprocess.run([ROOT / "build" / "whatif_affordability",
                            root / "seed-42", "42", "300", "--lifecycle"], check=True)
            summary, bands = compare(root, lifecycle=True)
            self.assertEqual(summary[summary.month == 120].scenario.nunique(), 5)
            self.assertTrue(bands.retired_share.between(0, 1).all())
            self.assertFalse(bands.historical_gap_pp.isna().any())
            self.assertTrue((bands["mean"] + bands.retired_share <= 1).all())

    def test_matched_study(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            for seed in (42, 43):
                subprocess.run([ROOT / "build" / "whatif_affordability",
                                root / f"seed-{seed}", str(seed), "100"], check=True)
            adults, homes, runs = load(root)
            results = summarize(adults, homes, runs)
            snapshots = results["snapshots"]
            self.assertEqual(len(snapshots), 20)
            for _, group in snapshots[snapshots.month == 120].groupby("seed"):
                ref = group.loc[group.scenario == "baseline", "after"].item()
                for row in group.itertuples():
                    self.assertAlmostEqual(row.after_delta_pp, 100 * (row.after - ref))
                    self.assertAlmostEqual(row.after, row.before + row.pushed_below - row.helped)
            for row in results["duration"].query("dimension == 'all_adults'").itertuples():
                original = adults[(adults.seed == row.seed) & (adults.month == 1)]
                self.assertEqual(row.people, len(original))
                self.assertAlmostEqual(row.ever, row.temporary_only + row.persistent)
                self.assertLessEqual(row.ongoing_year, row.persistent)
            adults.loc[0, "after"] = 1 - adults.loc[0, "after"]
            with self.assertRaises(AssertionError):
                reconcile(adults, homes, runs)
