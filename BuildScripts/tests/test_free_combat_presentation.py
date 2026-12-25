import importlib.util
from pathlib import Path
import unittest


spec = importlib.util.spec_from_file_location(
    "wire_presentation", Path(__file__).resolve().parents[1] / "WireFreeCombatPresentation.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class MigrationPolicyTest(unittest.TestCase):
    def test_missing_default_is_populated(self):
        self.assertTrue(module.may_replace("", ("old",), False))

    def test_stock_default_is_migrated_once(self):
        self.assertTrue(module.may_replace("old", ("old",), False))
        self.assertFalse(module.may_replace("old", ("old",), True))

    def test_custom_asset_is_preserved(self):
        self.assertFalse(module.may_replace("custom", ("old",), False))

    def test_later_clear_is_preserved(self):
        self.assertFalse(module.may_replace("", ("old",), True))


if __name__ == "__main__":
    unittest.main()
