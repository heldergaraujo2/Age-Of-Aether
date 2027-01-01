"""Testes offline ANIM-01. Somente biblioteca padrão. Nada é executado em Content real."""
import ast
import csv
import json
import re
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

import ajustar_playerhero as ue_tool
import playerhero_rates as rates

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
CPP = ROOT / "Source/AgeOfAether/Private"


class Clip:
    def __init__(self, row):
        self.name = row["name"]
        self.frames = row["frames"]
        self.rate = row["old"]
        self.fps = 30
        self.skeleton = rates.SKELETON

    def get_path_name(self):
        return rates.ROOT + self.name + "." + self.name

    def get_skeleton(self):
        return SimpleNamespace(get_path_name=lambda: self.skeleton + ".PlayerHero_Skeleton")

    def get_play_length(self):
        return self.frames / 30.0

    def get_editor_property(self, key):
        if key == "rate_scale":
            return self.rate
        if key == "data_model_interface":
            return SimpleNamespace(get_number_of_frames=lambda: self.frames,
                                   get_frame_rate=lambda: SimpleNamespace(numerator=self.fps, denominator=1))
        raise KeyError(key)

    def set_editor_property(self, key, value):
        if key != "rate_scale":
            raise KeyError(key)
        self.rate = value


class Verify(unittest.TestCase):
    def setUp(self):
        self.rows = rates.read_table()
        self.clips = {k: Clip(row) for k, row in self.rows.items()}
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.project = Path(tmp.name) / "Game"
        self.dest = Path(tmp.name) / "Before"
        self.saved = []
        self.ue = SimpleNamespace(
            AnimSequence=Clip, load_asset=lambda path: self.clips[path.rsplit("/", 1)[1]],
            EditorLevelLibrary=SimpleNamespace(get_pie_worlds=lambda _: []),
            EditorLoadingAndSavingUtils=SimpleNamespace(get_dirty_content_packages=lambda: []),
            EditorAssetLibrary=SimpleNamespace(save_asset=self.save))

    def save(self, path, only_if_is_dirty):
        self.assertFalse(only_if_is_dirty)
        self.saved.append(path.rsplit("/", 1)[1])
        return True

    def make_backup(self):
        folder = self.project / rates.RELATIVE
        folder.mkdir(parents=True)
        (self.project / "AgeOfAether.uproject").touch()
        for name in self.rows:
            (folder / (name + ".uasset")).write_bytes(name.encode())
        rates.backup(self.project, self.dest)

    def execute(self, mode="plan"):
        return ue_tool.execute(self.ue, mode, self.dest, self.project)

    def test_compare_all_with_original_audit(self):
        with (ROOT / "Docs/auditoria_animacoes_sequencias.csv").open(encoding="utf-8-sig") as f:
            selected = [r for r in csv.DictReader(f) if r['nome'] in self.rows]
        self.assertEqual({r['nome'] for r in selected}, set(self.rows))
        self.assertEqual(len(selected), 284)
        for s in selected:
            row = self.rows[s['nome']]
            self.assertEqual(s['pacote'], rates.ROOT + row['name'])
            self.assertEqual(s['skeleton'], rates.SKELETON)
            self.assertEqual(s['fps'], "30/1")
            self.assertEqual(int(s['frames']), row['frames'])
            self.assertAlmostEqual(row["target"], float(s["rate_scale_referencia"]), delta=1e-6)
            self.assertEqual(row["status"], s["status"])

    def test_aliases_and_cpp_samples(self):
        code = ast.parse((HERE / 'build_player_assets.py').read_text(encoding="utf-8-sig"))
        clips = next(ast.literal_eval(n.value) for n in code.body if isinstance(n, ast.Assign)
                     and getattr(n.targets[0], 'id', '') == 'CLIPS')
        cpp = (CPP / 'Character/AoaVisualCatalog.cpp').read_text(encoding="utf-8-sig")
        aliases = re.search(r"RawByAlias\[\]\s*=\s*\{([^}]+)\}", cpp).group(1)
        self.assertEqual([int(v) for v in aliases.split(',')], [c[2] for c in clips])
        for alias, _, action, _ in clips:
            self.assertEqual(self.rows[f"PlayerHero_Act{alias:02d}"]['action'], action)
            self.assertNotIn(f"PlayerHero_Act{action:03d}", self.rows)
        tests = (CPP / 'Tests/U13Tests.cpp').read_text(encoding="utf-8-sig")
        section = tests.split('const FSample Samples[] = {')[1].split('};')[0]
        samples = re.findall(r'\{(\d+),\s*([.0-9]+)f\}', section)
        self.assertGreaterEqual(len(samples), 22)
        for index, speed in samples:
            self.assertAlmostEqual(float(speed)*25/30, self.rows[f"PlayerHero_Act{int(index):03d}"]["target"])

    def test_plan_apply_verify_and_repeat(self):
        self.make_backup()
        self.assertEqual(self.execute()["before"], {"pending": 222, "control": 62})
        self.assertEqual(self.saved, [])
        self.execute("apply")
        expected = {k for k, r in self.rows.items() if r["status"] == rates.CHANGE}
        self.assertEqual(set(self.saved), expected)
        self.assertEqual(len(self.saved), 222)
        self.assertEqual(self.execute("verify")["before"], {"correct": 222, "control": 62})
        self.assertEqual(self.execute("apply")["writes"], [])

    def test_mixed_state_resumes(self):
        self.make_backup()
        self.clips["PlayerHero_Act015"].rate = self.rows["PlayerHero_Act015"]["target"]
        self.assertEqual(len(self.execute("apply")["writes"]), 221)
        self.assertNotIn("PlayerHero_Act015", self.saved)

    def test_preflight_rejects_drift(self):
        self.make_backup()
        for key, value in (("rate", .92), ("fps", 60), ("frames", 999), ("skeleton", "/Game/Dragon")):
            clip = self.clips["PlayerHero_Act283"]
            old = getattr(clip, key)
            setattr(clip, key, value)
            with self.assertRaises(RuntimeError):
                self.execute("apply")
            self.assertEqual(self.saved, [])
            setattr(clip, key, old)

    def test_changed_file_blocks_all_saves(self):
        self.make_backup()
        (self.project / rates.RELATIVE / "PlayerHero_Act015.uasset").write_bytes(b"local")
        with self.assertRaises(ValueError):
            self.execute("apply")
        self.assertEqual(self.saved, [])

    def test_save_failure_records_current_and_stops(self):
        self.make_backup()
        self.ue.EditorAssetLibrary.save_asset = lambda *a, **kw: False
        with self.assertRaises(RuntimeError):
            self.execute("apply")
        file = next((self.project / "Saved/AuditoriaAnim01").glob("apply*.json"))
        report = json.loads(file.read_text(encoding="utf8"))
        self.assertEqual(report['status'], 'failed')
        self.assertEqual(report['in_progress'], "PlayerHero_Act001")
        self.assertEqual(report['writes'], [])

    def test_importer_rejects_wrong_action_and_short_alias(self):
        self.assertAlmostEqual(rates.rate_for_import(self.rows, 15, "PlayerHero_Act015"), 25*.38/30)
        for i, name in [(60, "PlayerHero_Act03"), (15, "PlayerHero_Act016"), (61, "PlayerHero_Act061")]:
            with self.assertRaises(ValueError):
                rates.rate_for_import(self.rows, i, name)

    def test_table_integrity(self):
        f = Path(self.dest.parent) / "alterada.csv"
        f.write_bytes(rates.TABLE.read_bytes() + b"\n")
        with self.assertRaises(ValueError):
            rates.read_table(f)


if __name__ == "__main__":
    unittest.main()
