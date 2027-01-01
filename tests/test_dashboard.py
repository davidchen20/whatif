import json
import subprocess
import unittest
from io import BytesIO
from tempfile import TemporaryDirectory
from zipfile import ZipFile
import sys
from pathlib import Path

import pandas as pd
from streamlit.testing.v1 import AppTest

ANALYSIS = Path(__file__).resolve().parents[1] / "analysis"
sys.path.insert(0, str(ANALYSIS))
from scenarios import group_effects, paired_interval, interval, simulate, DEFAULTS, RUNNER


class DashboardTests(unittest.TestCase):
    def test_invalid_run_settings(self):
        for seed in (-1, 2**32):
            with self.assertRaisesRegex(RuntimeError, "dashboard run settings"):
                simulate(10, 1, seed, 0, DEFAULTS)
        with self.assertRaisesRegex(RuntimeError, "monthlyUBI"):
            simulate(10, 1, 42, 0, (20, -1, 1000, 1, 25))
        with self.assertRaisesRegex(RuntimeError, "healthcare settings"):
            simulate(10, 1, 42, 0, DEFAULTS, healthcare=("invalid",))
        with self.assertRaisesRegex(RuntimeError, "Independent living requires households"):
            simulate(10, 1, 42, 0, DEFAULTS, independent_living=True)
        for param, field in (("move_out_probability", "moveOutProbability"),
                             ("student_multiplier", "studentMultiplier"),
                             ("return_probability", "returnProbability")):
            with self.assertRaisesRegex(RuntimeError, field):
                simulate(10, 1, 42, 0, DEFAULTS, households=True, **{param: 1.01})
        with self.assertRaisesRegex(RuntimeError, "Childcare requires households"):
            simulate(10, 1, 42, 0, DEFAULTS, childcare=True)
        with self.assertRaisesRegex(RuntimeError, "Births require households"):
            simulate(10, 1, 42, 0, DEFAULTS, births=True)
        with self.assertRaisesRegex(RuntimeError, "annualProbability"):
            simulate(10, 1, 42, 0, DEFAULTS, households=True, births=True, annual_birth_probability=1.01)

    def test_migration_reconciliation(self):
        for households in (False, True):
            rows, tracked = simulate(40, 4, 42, 0, DEFAULTS, households=households,
                                     monthly_arrivals=12, emigration_probability=1)
            self.assertEqual(rows.opening_population.tolist(), [40, 12, 12, 12])
            self.assertTrue((rows.population == 12).all())
            self.assertTrue((rows.emigrants == rows.opening_population).all())
            self.assertTrue((rows.starting_cohort_residents == 0).all())
            self.assertTrue((rows.deaths == 0).all())
            self.assertTrue((rows.incoming_assets > 0).all())
            self.assertTrue((rows.outgoing_assets > 0).all())
            self.assertEqual(tracked.employment.tolist(), ["Emigrated"])

    def test_matched_runs(self):
        base, person = simulate(25, 6, 42, 2, DEFAULTS)
        ubi, tracked = simulate(25, 6, 42, 2, (20, 1000, 1000, 1, 25))
        self.assertEqual(len(person), 6)
        self.assertTrue((base.ubi_expenditure == 0).all())
        self.assertTrue((ubi.ubi_expenditure > 0).all())
        self.assertTrue(person.age.equals(tracked.age))
        self.assertTrue(base.equals(simulate(25, 6, 42, 2, DEFAULTS)[0]))

    def test_mortality(self):
        app = AppTest.from_file(str(ANALYSIS / "dashboard.py"), default_timeout=20).run()
        app.radio[0].set_value("New experiment").run()
        for control in app.number_input:
            if control.label in ("People", "Months", "Seed pairs"):
                control.set_value({"People": 300, "Months": 36, "Seed pairs": 1}[control.label])
        next(t for t in app.toggle if t.label == "Model mortality").set_value(True)
        app.button[0].click().run()
        app.segmented_control[0].set_value("Mortality").run()
        self.assertFalse(app.exception)
        first, second = app.session_state["run"][0][0].values()
        self.assertTrue(first.deaths.equals(second.deaths))
        self.assertTrue((first.population + first.deaths.cumsum() == 300).all())
        self.assertGreater(first.deaths.sum(), 0)
        self.assertEqual(len(app.get("plotly_chart")), 8)
        self.assertNotIn("Births", app.segmented_control[0].options)

    def test_schema_four_replay(self):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            subprocess.run([RUNNER, "--bundle"], cwd=root, check=True, text=True,
                           input="100 12 42 0 .2 0 1000 .01 25 1 0 0 0 65 0 0 1")
            manifest = root / "bundle" / "experiment.json"
            metadata = json.loads(manifest.read_text())
            metadata["schema_version"] = 4
            del metadata["scenarios"]["statistics"]["births"]
            del metadata["scenarios"]["statistics"]["childcare"]
            del metadata["scenarios"]["statistics"]["households"]["independentLiving"]
            del metadata["scenarios"]["statistics"]["households"]["monthlyMarriageProbability"]
            del metadata["scenarios"]["statistics"]["households"]["partnerships"]
            manifest.write_text(json.dumps(metadata))
            result = subprocess.run([RUNNER.with_name("whatif"), "--replay", root / "bundle",
                                     root / "replay"], check=True, capture_output=True, text=True)
            self.assertIn("2 CSVs matched", result.stdout)
            replay = json.loads((root / "replay" / "experiment.json").read_text())
            self.assertFalse(replay["scenarios"]["statistics"]["births"]["enabled"])
            self.assertFalse(replay["scenarios"]["statistics"]["childcare"])
            self.assertFalse(replay["scenarios"]["statistics"]["households"]["independentLiving"]["enabled"])

    def test_births(self):
        app = AppTest.from_file(str(ANALYSIS / "dashboard.py"), default_timeout=20).run()
        app.radio[0].set_value("New experiment").run()
        next(t for t in app.toggle if t.label == "Model births").set_value(True).run()
        for field in app.number_input:
            if field.label == "People":
                field.set_value(100)
            elif field.label == "Months":
                field.set_value(3)
            elif field.label.startswith("Annual birth probability"):
                field.set_value(100.)
        app.button[0].click().run()
        self.assertFalse(app.exception)
        self.assertNotIn("Mortality", app.segmented_control[0].options)
        app.segmented_control[0].set_value("Births").run()
        self.assertFalse(app.exception)
        self.assertIn("Children under 18", app.dataframe[0].value["Indicator"].values)
        frames, tracked, snapshots = app.session_state["run"][0]
        first, second = frames.values()
        self.assertTrue(first.births.equals(second.births))
        self.assertGreater(first.births.sum(), 0)
        self.assertEqual(first.deaths.sum(), 0)
        self.assertTrue((first.population == 100 + first.births.cumsum()).all())
        self.assertTrue(first.living_newborn_cohort.equals(first.births.cumsum()))
        self.assertEqual(len(tracked["Baseline"]), 3)
        group_table = next(item.value for item in app.dataframe
                           if "Starting group" in item.value.columns)
        self.assertEqual(group_table["Starting group"].tolist(),
                         ["Employed", "Unemployed", "Retired"])
        next(t for t in app.toggle if t.label == "Model households").set_value(False).run()
        self.assertNotIn("Model births", [t.label for t in app.toggle])
        app.button[0].click().run()
        self.assertFalse(app.exception)
        self.assertNotIn("Births", app.segmented_control[0].options)

    def test_group_effects_match_people_and_exclude_departures(self):
        base = pd.DataFrame([
            [1, 0, 30, 0, 1, 1000], [1, 1, 40, 1, 1, 300],
            [1, 2, 70, 3, 1, 500], [1, 3, 20, 0, 1, 100],
            [2, 0, 30, 0, 1, 1000], [2, 1, 40, 1, 1, 300],
        ], columns=["seed", "id", "opening_age", "opening_status", "resident", "net_worth"])
        alt = base.copy()
        alt["net_worth"] = [1200, 100, 500, 999, 900, 500]
        alt.loc[3, "resident"] = 0
        effects = group_effects(base, alt.iloc[::-1]).set_index("group")
        self.assertEqual(effects.loc["Employed", "excluded"], 1)
        self.assertEqual(effects.loc["Employed", "matched"], 2)
        self.assertEqual(effects.loc["Employed", "better"], .5)
        self.assertEqual(effects.loc["Employed", "similar"], .5)
        self.assertEqual(effects.loc["Employed", "change"], 50)
        self.assertEqual(effects.loc["Unemployed", "worse"], .5)
        self.assertEqual(effects.loc["Retired", "similar"], 1)
        identical = group_effects(base, base).set_index("group")
        self.assertEqual(identical.loc["Employed", "similar"], 1)
        self.assertEqual(identical.loc["Employed", "change"], 0)
        self.assertTrue(pd.isna(effects.loc["Retired", "change_margin"]))
        with self.assertRaises(ValueError):
            group_effects(base, alt.iloc[:-1])

    def test_paired_interval(self):
        left = pd.DataFrame({"seed": [1, 2, 3], "value": [100, 500, 800]})
        right = pd.DataFrame({"seed": [3, 1, 2], "value": [803, 101, 502]})
        mean, margin = paired_interval(left, right, "value")
        self.assertEqual(mean, 2)
        self.assertAlmostEqual(margin, 2.4841377, places=5)
        self.assertTrue(pd.isna(paired_interval(left, right.iloc[:1], "value")[1]))

    def test_interval(self):
        frame = pd.DataFrame({"month": [1, 1, 1, 2], "value": [1, 2, 3, 7]})
        mean, margin = interval(frame, "value")
        self.assertEqual(mean[1], 2)
        self.assertAlmostEqual(margin[1], 2.4841377, places=5)
        self.assertTrue(pd.isna(margin[2]))

    def test_ui(self):
        app = AppTest.from_file(str(ANALYSIS / "dashboard.py"), default_timeout=20).run()
        app.radio[0].set_value("New experiment").run()
        for control in app.number_input:
            if control.label in ("People", "Months", "Seed pairs"):
                control.set_value({"People": 100, "Months": 12, "Seed pairs": 3}[control.label])
        for control in app.toggle:
            if control.label in ("Model births", "Model mortality", "Model childcare", "Model independent living"):
                control.set_value(True)
        app.run()
        for field in app.number_input:
            if field.label == "Monthly move-out probability (%)":
                field.set_value(12.)
            elif field.label == "Enrolled student move-out multiplier":
                field.set_value(.25)
            elif field.label.startswith("Monthly return probability"):
                field.set_value(75.)
        app.button[0].click().run()
        self.assertFalse(app.exception)
        self.assertEqual(len(app.get("plotly_chart")), 4)
        self.assertEqual(app.session_state["run"][3], 3)
        app.segmented_control[0].set_value("Childcare").run()
        self.assertFalse(app.exception)
        self.assertEqual(len(app.get("plotly_chart")), 4)
        for frame in app.session_state["run"][0][0].values():
            self.assertGreater(frame.school_expenses.sum(), 0)
            self.assertTrue((frame[["departures", "returns_home"]] >= 0).all().all())
        app.segmented_control[0].set_value("Households").run()
        self.assertFalse(app.exception)
        table = app.dataframe[0].value.set_index("Indicator")
        for metric in ("Adults moving out this month", "Adults returning home this month"):
            self.assertRegex(table.loc[metric, "Baseline"], r"^\d+(?:\.\d+)?$")
        with ZipFile(BytesIO(app.session_state["bundle"])) as archive, TemporaryDirectory() as folder:
            root = Path(folder)
            archive.extractall(root / "original")
            manifests = sorted((root / "original").glob("*/experiment.json"))
            self.assertEqual(len(manifests), 6)
            for path in manifests:
                metadata = json.loads(path.read_text())
                self.assertEqual(metadata["schema_version"], 10)
                moves = metadata["scenarios"]["statistics"]["households"]["independentLiving"]
                self.assertEqual(moves, dict(enabled=True, moveOutProbability=.12,
                                             studentMultiplier=.25, returnProbability=.75))
                self.assertTrue(metadata["scenarios"]["statistics"]["childcare"])
                births = metadata["scenarios"]["statistics"]["births"]
                self.assertTrue(births["enabled"])
                self.assertAlmostEqual(births["annualProbability"], 0.053)
                self.assertEqual(metadata["months"], 12)
                self.assertEqual(metadata["population"], 100)
                self.assertEqual(metadata["seed"], int(path.parent.name.split("-")[1]))
                self.assertIn("git_commit", metadata["build"])
                self.assertEqual(len(metadata["build"]["model_version"]), 64)
                self.assertIn("tax", metadata["scenarios"]["statistics"]["policy"])
            command = [RUNNER.with_name("whatif"), "--replay", root / "original"]
            result = subprocess.run([*command, root / "replay"], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("12 CSVs matched", result.stdout)
            original = manifests[0].parent
            (original / "statistics.csv").write_text("changed")
            result = subprocess.run([*command, root / "changed"], capture_output=True, text=True)
            self.assertEqual(result.returncode, 2)
            self.assertIn("CSV differs", result.stderr)
            metadata["schema_version"] = 999
            manifests[0].write_text(json.dumps(metadata))
            result = subprocess.run([*command, root / "bad"], capture_output=True, text=True)
            self.assertEqual(result.returncode, 1)
            self.assertIn("Unsupported experiment schema", result.stderr)

    def test_wealth_indicators(self):
        app = AppTest.from_file(str(ANALYSIS / "dashboard.py"), default_timeout=20).run()
        app.radio[0].set_value("New experiment").run()
        for control in app.number_input:
            if control.label in ("People", "Months"):
                control.set_value(12)
        app.button[0].click().run()
        app.segmented_control[0].set_value("Wealth").run()
        self.assertFalse(app.exception)
        labels = set(app.dataframe[0].value["Indicator"])
        self.assertTrue({"Adult median net worth", "People with negative net worth",
                         "Adults with income below essentials"}.issubset(labels))

    def test_household_dashboard(self):
        app = AppTest.from_file(str(ANALYSIS / "dashboard.py"), default_timeout=20).run()
        app.radio[0].set_value("New experiment").run()
        for control in app.number_input:
            if control.label in ("People", "Months"):
                control.set_value(20)
        app.button[0].click().run()
        app.segmented_control[0].set_value("Households").run()
        self.assertFalse(app.exception)
        table = app.dataframe[0].value.set_index("Indicator")
        self.assertEqual(len(table), 10)
        self.assertTrue(table.loc["Households below essentials", "Mean paired change"].endswith(" pp"))
        self.assertEqual(table.loc["Households", "Mean paired change"], "0")
        self.assertIn("$", table.loc["Monthly support between people", "Baseline"])
        app.segmented_control[0].set_value("Person").run()
        self.assertIn("net_support", app.dataframe[1].value.columns)
        app.toggle[0].set_value(False)
        app.button[0].click().run()
        self.assertFalse(app.exception)
        self.assertNotIn("Households", app.segmented_control[0].options)
        self.assertNotIn("net_support", app.dataframe[1].value.columns)

    def test_saved_household_comparison(self):
        app = AppTest.from_file(str(ANALYSIS / "dashboard.py"), default_timeout=20).run()
        app.segmented_control[0].set_value("Households").run()
        self.assertFalse(app.exception)
        self.assertEqual(len(app.get("plotly_chart")), 10)
        self.assertEqual(len(app.dataframe[1].value), 120)
        app.selectbox[0].select("baseline.csv").run()
        self.assertFalse(app.exception)
        self.assertNotIn("Households", app.segmented_control[0].options)

    def test_progressive_tax_comparison(self):
        app = AppTest.from_file(str(ANALYSIS / "dashboard.py"), default_timeout=20).run()
        app.radio[0].set_value("New experiment").run()
        for control in app.number_input:
            if control.label in ("People", "Months", "Monthly UBI ($)"):
                control.set_value({"People": 100, "Months": 12, "Monthly UBI ($)": 0}[control.label])
        app.selectbox[0].select("US federal 2026 in alternative")
        app.button[0].click().run()
        self.assertFalse(app.exception)
        frames = app.session_state["run"][0][0]
        self.assertNotEqual(frames["Baseline"].tax_revenue.sum(), frames["Alternative"].tax_revenue.sum())
        app.selectbox[0].select("US federal 2026 in both")
        app.button[0].click().run()
        self.assertFalse(app.exception)
        frames = app.session_state["run"][0][0]
        self.assertTrue(frames["Baseline"].equals(frames["Alternative"]))

    def test_payroll_comparison(self):
        app = AppTest.from_file(str(ANALYSIS / "dashboard.py"), default_timeout=20).run()
        app.radio[0].set_value("New experiment").run()
        for control in app.number_input:
            if control.label in ("People", "Months", "Monthly UBI ($)"):
                control.set_value({"People": 100, "Months": 12, "Monthly UBI ($)": 0}[control.label])
        app.selectbox[1].select("Alternative only")
        app.button[0].click().run()
        app.segmented_control[0].set_value("Payroll").run()
        self.assertFalse(app.exception)
        base, alt = app.session_state["run"][0][0].values()
        self.assertEqual(base.social_security_revenue.sum(), 0)
        self.assertGreater(alt.social_security_revenue.sum(), 0)
        self.assertGreater(alt.social_security_expenditure.sum(), 0)
        self.assertEqual(len(app.get("plotly_chart")), 8)
        app.segmented_control[0].set_value("Person").run()
        self.assertIn("employee_payroll_tax", app.dataframe[1].value.columns)

    def test_healthcare_comparison(self):
        app = AppTest.from_file(str(ANALYSIS / "dashboard.py"), default_timeout=20).run()
        app.radio[0].set_value("New experiment").run()
        for field in app.number_input:
            if field.label in ("People", "Months", "Monthly UBI ($)"):
                field.set_value({"People": 100, "Months": 12, "Monthly UBI ($)": 0}[field.label])
        for field in app.selectbox:
            if field.label == "Baseline coverage":
                field.select("Medicare-style")
            if field.label == "Alternative coverage":
                field.select("Universal")
        app.run()
        next(f for f in app.number_input if f.label == "Alternative extra wage tax (%)").set_value(2.)
        app.button[0].click().run()
        app.segmented_control[0].set_value("Healthcare").run()
        self.assertFalse(app.exception)
        base, alt = app.session_state["run"][0][0].values()
        self.assertTrue((base.covered_people < 100).all())
        self.assertTrue((alt.covered_people == 100).all())
        self.assertEqual(alt.out_of_pocket_healthcare.sum(), 0)
        self.assertGreater(alt.healthcare_wage_tax.sum(), 0)
        self.assertAlmostEqual(alt.total_healthcare.iloc[0], base.total_healthcare.iloc[0])
        self.assertEqual(len(app.get("plotly_chart")), 8)

    def test_saved_healthcare_pair(self):
        app = AppTest.from_file(str(ANALYSIS / "dashboard.py"), default_timeout=20).run()
        app.selectbox[0].select("medicare.csv").run()
        app.segmented_control[0].set_value("Healthcare").run()
        self.assertFalse(app.exception)
        self.assertEqual(app.selectbox[1].value.name, "universal_healthcare.csv")
        base, universal = [table.value for table in app.dataframe[1:]]
        self.assertEqual(len(base), 12)
        self.assertTrue((universal.covered_people == 10000).all())
        self.assertEqual(universal.out_of_pocket_healthcare.sum(), 0)
        self.assertGreater(universal.healthcare_wage_tax.sum(), 0)
        self.assertEqual(base.healthcare_wage_tax.sum(), 0)
