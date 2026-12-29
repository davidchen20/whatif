import unittest
import sys
from pathlib import Path

import pandas as pd
from streamlit.testing.v1 import AppTest

ANALYSIS = Path(__file__).resolve().parents[1] / "analysis"
sys.path.insert(0, str(ANALYSIS))
from scenarios import interval, simulate, DEFAULTS


class DashboardTests(unittest.TestCase):
    def test_matched_runs(self):
        base, person = simulate(25, 6, 42, 2, DEFAULTS)
        ubi, tracked = simulate(25, 6, 42, 2, (20, 1000, 1000, 1, 25))
        self.assertEqual(len(person), 6)
        self.assertTrue((base.ubi_expenditure == 0).all())
        self.assertTrue((ubi.ubi_expenditure > 0).all())
        self.assertTrue(person.age.equals(tracked.age))
        self.assertTrue(base.equals(simulate(25, 6, 42, 2, DEFAULTS)[0]))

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
        app.button[0].click().run()
        self.assertFalse(app.exception)
        self.assertEqual(len(app.get("plotly_chart")), 4)
        self.assertEqual(app.session_state["run"][3], 3)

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
        self.assertTrue(table.loc["Households below essentials", "Change"].endswith(" pp"))
        self.assertEqual(table.loc["Households", "Change"], "0")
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
