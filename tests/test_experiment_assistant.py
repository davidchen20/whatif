import json
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import Mock

import pandas as pd

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "analysis"))
from experiment_assistant import ExperimentData, answer_question


class ExperimentAssistantTests(unittest.TestCase):
    def setUp(self):
        self.data = ExperimentData(
            {"Baseline": pd.DataFrame({"month": [1, 1, 1], "seed": [1, 2, 3], "value": [2, 8, 100]}),
             "Alternative": pd.DataFrame({"month": [1, 1], "seed": [2, 1], "value": [12, 4]})},
            {"Baseline": "baseline.csv", "Alternative": "alternative.csv"}, {}, True,
            {"value": {"label": "Test value", "unit": "count"}},
        )
        self.args = dict(reference="Baseline", alternative="Alternative", metric="value",
                         start_month=1, end_month=1)

    def test_paired_comparison_uses_matching_seeds(self):
        row, = self.data.query("compare", self.args)["rows"]
        self.assertEqual((row["reference_mean"], row["alternative_mean"], row["change"],
                          row["seed_pairs"]), (5, 8, 3, 2))
        self.assertAlmostEqual(row["ci_low"], 3 - 12.7062047364)
        self.assertAlmostEqual(row["ci_high"], 3 + 12.7062047364)

    def test_saved_comparison_is_descriptive(self):
        self.data.paired = False
        result = self.data.query("compare", self.args)
        self.assertFalse(result["paired"])
        row, = result["rows"]
        self.assertAlmostEqual(row["change"], 8 - 110 / 3)
        self.assertNotIn("ci_low", row)

    def test_tool_results_are_used_as_evidence(self):
        call = SimpleNamespace(type="function_call", name="compare", call_id="test",
                               arguments=json.dumps(self.args))
        client = Mock()
        client.responses.create.side_effect = [
            SimpleNamespace(status="completed", output=[call]),
            SimpleNamespace(status="completed", output=[], output_text="The mean change was 3 [1]."),
        ]
        answer, evidence = answer_question(client, "model", "What changed?", self.data)
        self.assertEqual(answer, "The mean change was 3 [1].")
        self.assertEqual(evidence[0][1]["rows"][0]["change"], 3)
        submitted = client.responses.create.call_args.kwargs["input"][-1]
        self.assertEqual(submitted["call_id"], "test")
        self.assertEqual(json.loads(submitted["output"])["evidence_id"], 1)

    def test_gemini_replays_tool_call_metadata_and_returns_evidence(self):
        function = {"name": "compare", "arguments": json.dumps(self.args)}
        assistant_message = {"role": "assistant", "tool_calls": [{
            "id": "gemini-call", "type": "function", "function": function,
            "extra_content": {"google": {"thought_signature": "example-signature"}},
        }]}
        message = Mock(content=None, tool_calls=[SimpleNamespace(
            id="gemini-call", function=SimpleNamespace(**function)
        )])
        message.model_dump.return_value = assistant_message
        client = Mock()
        client.chat.completions.create.side_effect = [
            SimpleNamespace(choices=[SimpleNamespace(finish_reason="tool_calls", message=message)]),
            SimpleNamespace(choices=[SimpleNamespace(
                finish_reason="stop", message=SimpleNamespace(content="The change was 3 [1].", tool_calls=None)
            )]),
        ]
        answer, evidence = answer_question(client, "gemini-test", "What changed?", self.data, gemini=True)
        self.assertEqual(answer, "The change was 3 [1].")
        self.assertEqual(evidence[0][1]["rows"][0]["change"], 3)
        messages = client.chat.completions.create.call_args.kwargs["messages"]
        self.assertEqual(messages[-2], assistant_message)
        self.assertEqual(messages[-1]["tool_call_id"], "gemini-call")
        self.assertEqual(json.loads(messages[-1]["content"])["evidence_id"], 1)
        client.responses.create.assert_not_called()

    def test_employment_group_tool_uses_matched_resident_adults(self):
        baseline = pd.DataFrame({
            "seed": [1, 1, 1, 1], "id": [1, 2, 3, 4], "opening_age": [30, 40, 70, 16],
            "opening_status": [0, 1, 3, 1], "resident": [True] * 4, "net_worth": [0] * 4,
        })
        alternative = baseline.assign(net_worth=[20, 500, 800, 900],
                                      resident=[True, True, False, True])
        self.assertFalse(self.data.query("catalog", {})["employment_groups_available"])
        self.data.snapshots = {"Baseline": baseline, "Alternative": alternative}
        self.assertTrue(self.data.query("catalog", {})["employment_groups_available"])
        rows = {row["group"]: row for row in self.data.query("employment_groups", {})["rows"]}
        self.assertEqual(rows["Employed"]["change"], 20)
        self.assertEqual(rows["Unemployed"]["change"], 500)
        self.assertEqual(rows["Unemployed"]["better"], 1)
        self.assertEqual(rows["Retired"]["excluded"], 1)
        self.assertIsNone(rows["Retired"]["change"])

    def test_unavailable_metric_and_months(self):
        with self.assertRaisesRegex(ValueError, "Metric unavailable"):
            self.data.query("compare", self.args | {"metric": "missing"})
        with self.assertRaisesRegex(ValueError, "No comparable observations"):
            self.data.query("compare", self.args | {"start_month": 2, "end_month": 2})
