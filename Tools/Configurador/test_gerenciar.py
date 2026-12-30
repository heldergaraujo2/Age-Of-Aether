"""Testes sem Unreal e sem alterar os arquivos do jogo."""
import contextlib
import io
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch
import gerenciar as g


class ConfigTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        root = Path(temp.name)
        data = root / 'Config/AoaGameData'
        data.mkdir(parents=True)
        for f in g.DATA.glob('*.json'):
            shutil.copyfile(f, data / f.name)
        work = root / 'Saved/Configurador'
        patches = patch.multiple(g, DATA=data, WORK=work, EDIT=work / 'Edicao')
        patches.start()
        cls.addClassCleanup(patches.stop)
        with contextlib.redirect_stdout(io.StringIO()):
            g.export()
        cls.start = g.snapshot()

    def setUp(self):
        redirect = contextlib.redirect_stdout(io.StringIO())
        redirect.__enter__()
        self.addCleanup(redirect.__exit__, None, None, None)

    def change(self, rel, edit):
        path = g.EDIT / rel
        raw = path.read_bytes()
        self.addCleanup(path.write_bytes, raw)
        obj = g.parse(path)
        edit(obj)
        g.write(path, g.encode(obj))

    def test_export_without_changes(self):
        self.assertFalse(g.prepare()[1])

    def test_new_item_shop_chaos_and_restore(self):
        self.change('Itens/00_Espadas.txt', lambda a:a.append(dict(index=499, name='Aurora', attack=91)))
        self.change('Lojas/000.txt', lambda s:s['items'].append(dict(itemId=499, price=12000, stock=3)))
        self.change('Regras/chaos_mix.txt', lambda r:r['rates'].update(wings1_elf=22.5))
        self.change('Chaos/receita_wings1_elf.txt', lambda r:r['rewards'].append(dict(itemId=499, level=13, weight=2)))
        old, changes = g.prepare()
        self.assertEqual(set(changes), {'items', 'shops', 'chaos_mix', 'runtime'})
        g.commit(old, changes)
        try:
            live = g.baseline()
            self.assertTrue(any(r['id'] == 499 and r['section'] == 0 for r in live['items']['items']))
            self.assertEqual(live['shops']['shops'][0]['items'][-1]['type'], 499)
            self.assertEqual(live['runtime']['chaos_mix']['rates']['wings1_elf'], 22.5)
            with self.assertRaises(ValueError):
                g.prepare()
        finally:
            g.undo()
        self.assertEqual(g.snapshot(), self.start)

    def test_duplicate_key(self):
        f = g.WORK / 'duplicate.txt'
        f.write_text('{"id": 2, "id": 3}')
        with self.assertRaises(ValueError):
            g.parse(f)

    def test_invalid_edits(self):
        for rel, change in [
            ('Itens/00_Espadas.txt', lambda a:a.append(a[0])),
            ('Itens/00_Espadas.txt', lambda a:a.pop()),
            ('Itens/00_Espadas.txt', lambda a:a[0].update(mesh='C:/errado')),
            ('Lojas/000.txt', lambda s:s['items'].append(dict(itemId=499))),
            ('Lojas/000.txt', lambda s:s['items'][0].update(price=-10)),
            ('Lojas/000.txt', lambda s:s['items'][0].update(level=16)),
            ('Regras/chaos_mix.txt', lambda r:r['rates'].update(wings1_elf=100.1)),
            ('Regras/item_enhance.txt', lambda r:r['overrides'].update(SoulSuccessRate=-2)),
            ('Chaos/receita_wings1_elf.txt', lambda r:r['rewards'][0].update(weight=0)),
            ('Chaos/receita_wings1_elf.txt', lambda r:r['ingredients'].append(r['ingredients'][0])),
            ('Chaos/receita_wings1_elf.txt', lambda r:r.update(rewards=[])),
            ('Dados/server.txt', lambda s:s['game_server']['common']['sections']['GameServerInfo'].update(DKLevelUpPoint='-1'))
        ]:
            with self.subTest(rel=rel):
                path = g.EDIT / rel
                raw = path.read_bytes()
                try:
                    self.change(rel, change)
                    with self.assertRaises(ValueError):
                        g.run('aplicar')
                    self.assertEqual(g.snapshot(), self.start)
                finally:
                    path.write_bytes(raw)

    def test_io_rollback(self):
        old = g.snapshot()
        original = g.write
        def fail(path, raw):
            if path == g.DATA / 'runtime.json':
                raise OSError('falha simulada')
            original(path, raw)
        with patch.object(g, 'write', fail), self.assertRaises(OSError):
            g.commit(old, {'shops':b'{}', 'runtime':b'{}'})
        self.assertEqual(g.snapshot(), old)


if __name__ == '__main__':
    unittest.main()
