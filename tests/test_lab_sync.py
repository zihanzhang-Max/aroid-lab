import unittest
from scripts.plan_lab_sync import plan

class SyncPlanTests(unittest.TestCase):
    def setUp(self):
        self.mapping = {"repository": "owner/repo", "phase": "MVP-02", "issues": {"2": "TC-02"}}
        self.issues = {"2": {"number": 2, "html_url": "https://github.com/owner/repo/issues/2",
                             "title": "[TC-02] Post cooling", "state": "closed",
                             "updated_at": "2026-12-08T00:00:00Z"}}

    def test_closed_is_not_acceptance(self):
        result = plan(self.mapping, self.issues)
        row = result["records"][0]
        self.assertEqual(row["github_state"], "closed")
        self.assertNotIn("done", row)
        self.assertNotIn("acceptance", row)
        self.assertEqual(result["mode"], "dry-run")

    def test_deterministic(self):
        self.assertEqual(plan(self.mapping, self.issues), plan(self.mapping, self.issues))

    def test_wrong_identity_rejected(self):
        self.issues["2"]["title"] = "[TC-01] Wrong"
        with self.assertRaises(ValueError):
            plan(self.mapping, self.issues)

    def test_missing_issue_rejected(self):
        with self.assertRaises(KeyError):
            plan(self.mapping, {})

    def test_duplicate_mapping_rejected(self):
        self.mapping["issues"]["3"] = "TC-02"
        with self.assertRaises(ValueError):
            plan(self.mapping, self.issues)

    def test_pull_request_rejected(self):
        self.issues["2"]["pull_request"] = {}
        with self.assertRaises(ValueError):
            plan(self.mapping, self.issues)

if __name__ == "__main__":
    unittest.main()
