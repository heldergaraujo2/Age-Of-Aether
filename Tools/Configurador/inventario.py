"""Inventário técnico reproduzível. Não lê Saved, Content, scripts, chaves ou logs."""
from collections import Counter
from pathlib import Path
import csv
import re
import gerenciar as cfg


def rows(db):
    items = {i['id'] for i in db['items']['items']}
    shops = {s['id'] for s in db['shops']['shops']}
    mobs = {m['id'] for m in db['monsters']['monsters']}
    gates = {g['id'] for g in db['gates']['gates']}
    for shop in db['shops']['shops']:
        count = Counter(e['itemId'] for e in shop['items'])
        for i, n in sorted(count.items()):
            if n > 1:
                yield 'loja com ID repetido', shop['id'], i, n
            if i not in items:
                yield 'item ausente na loja', shop['id'], i, n
    for npc in db['shop_npcs']['npcs']:
        if npc['shopId'] not in shops:
            yield 'loja ausente', npc['monsterClass'], npc['shopId'], 1
        if npc['monsterClass'] not in mobs:
            yield 'NPC fora de monsters', npc['shopId'], npc['monsterClass'], 1
    for bag in db['event_bags']['bags']:
        count = Counter(e['itemId'] for section in bag['sections'] for e in section['items'])
        for i, n in sorted(count.items()):
            if i not in items:
                yield 'item ausente na recompensa', bag['id'], i, n
    for g in db['gates']['gates']:
        if g['targetGate'] > 0 and g['targetGate'] not in gates:
            yield 'destino ausente', g['id'], g['targetGate'], 1
    count = Counter((s['mapNumber'], s['monsterIndex']) for s in db['spawns']['normal'])
    for (m, i), n in sorted(count.items()):
        if i not in mobs:
            yield 'spawn fora de monsters', m, i, n
    for i in db['items']['items']:
        if any(i.get(k, 0) > 65535 for k in ('reqStrength', 'reqDexterity', 'reqEnergy', 'reqVitality', 'reqLeadership')):
            yield 'requisito acima de 65535', i['section'], i['id'], 1
    for key, group in [('items', 'items'), ('monsters', 'monsters'), ('skills', 'skills'), ('gates', 'gates'), ('shops', 'shops')]:
        for i, n in Counter(e['id'] for e in db[key][group]).items():
            if n > 1:
                yield 'ID duplicado na tabela', key, i, n


def source():
    for folder in ('Source', 'Plugins'):
        for path in sorted((cfg.ROOT / folder).rglob('*')):
            if path.suffix not in ('.cpp', '.h', '.cs', '.uplugin') or any(k in path.parts for k in ('Intermediate', 'Binaries', 'Content')):
                continue
            s = path.read_text(encoding='utf-8-sig')
            tests = len(re.findall(r'^\s*IMPLEMENT_\w*AUTOMATION_TEST\s*\(', s, re.M))
            flags = len(re.findall(r'\b(TODO|FIXME|HACK)\b', s, re.I))
            yield path.relative_to(cfg.ROOT).as_posix(), len(s.splitlines()), tests, flags


def save(name, header, body):
    path = cfg.ROOT / 'Docs' / name
    path.parent.mkdir(exist_ok=True)
    with path.open('w', encoding='utf-8', newline='') as f:
        out = csv.writer(f, lineterminator='\n')
        out.writerow(header)
        out.writerows(body)


if __name__ == '__main__':
    db = cfg.baseline()
    refs = list(rows(db))
    src = list(source())
    save('ANOMALIAS_DADOS.csv', ['Revisar', 'Origem', 'ID', 'Ocorrências'], refs)
    save('INVENTARIO_TECNICO.csv', ['Arquivo', 'Linhas', 'Testes declarados', 'Marcadores de revisão'], src)
    print(len(src), sum(r[1] for r in src), sum(r[2] for r in src), len(db), len(set(s['mapNumber'] for s in db['spawns']['normal'])))
    print(Counter(r[0] for r in refs))
