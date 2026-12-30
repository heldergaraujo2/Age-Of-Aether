"""Edicao local das tabelas de Age of Aether. Python 3.9+, sem dependencias."""
from pathlib import Path
from tempfile import NamedTemporaryFile, mkdtemp
from datetime import datetime
import hashlib
import json
import math
import os
import re
import sys
import copy

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / 'Config/AoaGameData'
WORK = ROOT / 'Saved/Configurador'
EDIT = WORK / 'Edicao'
GROUPS = 'Espadas Machados Macas Lancas Arcos Cajados Escudos Elmos Armaduras Calcas Luvas Botas Asas Acessorios Consumiveis Livros'.split()
CLASSES = 'DW DK FE MG DL SU RF'.split()


def check(ok, msg):
    if not ok:
        raise ValueError(msg)


def unique(pairs):
    obj = {}
    for key, value in pairs:
        check(key not in obj, f'Chave repetida {key}')
        obj[key] = value
    return obj


def parse(path):
    try:
        result = json.loads(path.read_text(encoding='utf-8-sig'), object_pairs_hook=unique)
        json.dumps(result, allow_nan=False)
        return result
    except ValueError as err:
        raise ValueError(f'{path} • {err}') from err


def encode(v):
    return (json.dumps(v, ensure_ascii=False, indent=2, allow_nan=False) + '\n').encode()


def write(path, raw):
    path.parent.mkdir(parents=True, exist_ok=True)
    with NamedTemporaryFile(dir=path.parent, delete=False) as f:
        tmp = Path(f.name)
        f.write(raw)
        f.flush()
        os.fsync(f.fileno())
    try:
        os.replace(tmp, path)
    finally:
        tmp.unlink(missing_ok=True)


def stamp():
    return datetime.now().strftime('%Y%m%d-%H%M%S-%f')


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def snapshot():
    return {p.stem: digest(p.read_bytes()) for p in sorted(DATA.glob('*.json'))}


def baseline():
    result = {p.stem: parse(p) for p in sorted(DATA.glob('*.json'))}
    check('items' in result and 'runtime' in result, f'Confira o projeto em {ROOT}')
    return result


def txt(group, n):
    return f'Itens/{n:02}_{GROUPS[n]}.txt' if group == 'Itens' else f'{group}/{n:03}.txt'


def export():
    old = snapshot()
    base = baseline()
    WORK.mkdir(parents=True, exist_ok=True)
    folder = Path(mkdtemp(dir=WORK))
    def emit(path, data):
        write(folder / path, encode(data))
    for i in range(16):
        emit(txt('Itens', i), [v for v in base['items']['items'] if v['section'] == i])
    for shop in base['shops']['shops']:
        emit(txt('Lojas', shop['id']), shop)
    for rec in base['chaos_mix']['recipes']:
        check(re.fullmatch(r'[A-Za-z0-9_-]+', rec['id']), 'ID de receita invalido')
        emit('Chaos/receita_' + rec['id'] + '.txt', rec)
    for key, value in base['runtime'].items():
        if not key.startswith('_'):
            check(re.fullmatch(r'[A-Za-z0-9_-]+', key), 'Chave runtime invalida')
            emit(f'Regras/{key}.txt', value)
    for key, value in base.items():
        if key not in ('items', 'shops', 'chaos_mix', 'runtime'):
            emit(f'Dados/{key}.txt', value)
    check(old == snapshot(), 'A configuracao mudou durante a leitura.')
    emit('_origem.json', old)
    if EDIT.exists():
        EDIT.rename(WORK / ('Edicao-' + stamp()))
    folder.rename(EDIT)
    print(f'{len(list(EDIT.rglob("*.txt")))} arquivos de edicao em {EDIT}')


def integer(value, low, high, where):
    check(type(value) is int and low <= value <= high, f'{where} requer inteiro de {low} a {high}')


def percentage(value, where, high=100):
    check(type(value) in (float, int) and math.isfinite(value) and 0 <= value <= high, f'{where} fora de 0 a {high}')


def asset(value, where):
    check(isinstance(value, str) and re.fullmatch(r'/Game/[\w/]+\.\w+', value), f'{where} requer /Game/Pasta/Nome.Nome')


def validate(db, base):
    warnings = []
    ids = set()
    for row in db['items']['items']:
        i = row['id']
        integer(i, 0, 8191, 'id')
        integer(row['index'], 0, 511, f'index de {i}')
        check(i == row['section'] * 512 + row['index'] and i not in ids, f'ID {i} repetido ou incompatível com a seção')
        check(isinstance(row['name'], str) and row['name'].strip(), f'Nome ausente em {i}')
        ids.add(i)
        for k, lim in [('width', 8), ('height', 8), ('maxStack', 255)]:
            integer(row.get(k, 1), 1, lim, f'{k} de {i}')
        for k in ('attack', 'defenseBonus', 'hpBonus', 'manaBonus', 'reqLevel', 'reqStrength', 'reqDexterity', 'reqEnergy', 'reqVitality', 'reqLeadership'):
            integer(row.get(k, 0), 0, 2000000 if k.startswith('req') else 1000000, f'{k} de {i}')
        for k in ('mesh', 'icon', 'appearanceMesh'):
            if row.get(k):
                asset(row[k], f'{k} de {i}')
    check({i['id'] for i in base['items']['items']} <= ids, 'Exclusão de item bloqueada para preservar saves')
    for k, v in db.get('item_visuals', {}).items():
        check(str(int(k)) == k and int(k) in ids, f'ID de visual desconhecido {k}')
        asset(v, k)
    shops = set()
    legacy = {s['id']: s['items'] for s in base['shops']['shops']}
    for shop in db['shops']['shops']:
        n = shop['id']
        integer(n, 0, 255, 'loja')
        check(n not in shops and len(shop['items']) <= 64, f'Loja {n} repetida ou acima de 64 entradas')
        check(type(shop.get('includeDragon', True)) is bool, f'includeDragon inválido na loja {n}')
        shops.add(n)
        seen = set()
        for e in shop['items']:
            i = e['itemId']
            integer(i, 0, 8191, 'itemId')
            if i not in ids:
                check(e in legacy.get(n, []), f'Item {i} inexistente na loja {n}')
                warnings.append(f'Loja {n} referencia ID ausente {i}')
            if i in seen:
                warnings.append(f'Loja {n} tem variantes de {i} com um só ID local')
            seen.add(i)
            for k, hi in dict(level=15, option=7, luck=1, skill=1, excellent=63, price=2000000000, sellPrice=2000000000, stock=1000000).items():
                integer(e.get(k, 0), 0, hi, f'{k} do item {i} na loja {n}')
    for npc in db['shop_npcs']['npcs']:
        check(npc['shopId'] in shops, f'Loja desconhecida para NPC {npc}')
        integer(npc['monsterClass'], 0, 65535, 'monsterClass')
    recipes = set()
    keys = set()
    for r in db['chaos_mix']['recipes']:
        key = r['id']
        check(re.fullmatch(r'[A-Za-z0-9_-]+', key) and key.lower() not in {s.lower() for s in recipes}, f'Receita inválida ou repetida {key}')
        recipes.add(key)
        if r.get('rateKey'):
            keys.add(r['rateKey'])
        integer(r['zen'], 0, 2000000000, f'Zen de {key}')
        percentage(r['fallbackRate'], key)
        for group in ('ingredients', 'rewards'):
            check(1 <= len(r[group]) <= 256, f'{key} requer de 1 a 256 entradas em {group}')
            seen = set()
            for e in r[group]:
                i = e['itemId']
                integer(i, 0, 8191, 'itemId')
                check(i in ids, f'{key} referencia ID inexistente {i}')
                integer(e.get('quantity', 1), 1, 255, f'quantity em {key}')
                if group == 'ingredients':
                    check(i not in seen, f'Ingrediente {i} repetido em {key}. Use quantity.')
                    seen.add(i)
                else:
                    integer(e.get('weight', 1), 1, 1000000, f'weight em {key}')
                    integer(e.get('level', 0), 0, 15, f'level em {key}')
    for name, rates in [('chaos_mix', 'rates'), ('item_enhance', 'overrides')]:
        obj = db['runtime'][name]
        check(obj.get('vip_tier') in ('FREE', 'VIP1', 'VIP2', 'VIP3'), 'Faixa VIP inválida')
        percentage(obj['rate_multiplier'], name, 10)
        for key, value in obj[rates].items():
            if name == 'chaos_mix':
                check(key in recipes | keys, f'Taxa sem receita {key}')
            percentage(value, key)
        for k, v in obj.items():
            if k.startswith('failure_'):
                check(type(v) is bool, f'{k} requer true ou false')
    rules = db['item_enhance']['rules']
    integer(rules['max_upgrade_level'], 1, 15, 'max_upgrade_level')
    for key, val in rules.items():
        if key.endswith('_item_id'):
            check(val in ids, f'{key} referencia item ausente')
        if '_zen' in key:
            integer(val, 0, 2000000000, key)
    for code in CLASSES:
        common = db['server']['game_server']['common']['sections']['GameServerInfo']
        gain = common.get(code + 'LevelUpPoint', '5')
        check(str(gain).isdigit() and 0 <= int(gain) <= 100, f'LevelUpPoint de {code} fora de 0 a 100')
        for suffix in ('PvP', 'PvM'):
            key = code + 'DamageRate' + suffix
            value = db['server']['game_server']['character']['sections']['GameServerInfo'].get(key, '100')
            check(str(value).isdigit() and 0 <= int(value) <= 1000, f'{key} fora de 0 a 1000')
    def missing(x):
        return {i['itemId'] for b in x['event_bags']['bags'] for s in b['sections'] for i in s['items']} - ids
    unknown = missing(db)
    check(not unknown - missing(base), f'Novos IDs ausentes em event_bags {unknown - missing(base)}')
    if unknown:
        warnings.append(f'IDs ausentes em event_bags {sorted(unknown)}')
    print(f'{len(ids)} itens, {len(shops)} lojas, {len(recipes)} receitas')
    for w in warnings:
        print('Aviso •', w)


def prepare():
    old = parse(EDIT / '_origem.json')
    check(snapshot() == old, 'Config mudou após a exportação. Exporte novamente antes de editar.')
    base = baseline()
    db = copy.deepcopy(base)
    def read(path):
        return parse(EDIT / path)
    parts = []
    for sec in range(16):
        for item in read(txt('Itens', sec)):
            check(item.setdefault('section', sec) == sec, f'Item na seção incorreta {sec}')
            item.setdefault('id', sec * 512 + item['index'])
            item.setdefault('width', 1)
            item.setdefault('height', 1)
            parts.append(item)
    if parts != sorted(base['items']['items'], key=lambda v:v['section']):
        db['items'].update(items=parts, count=len(parts))
    def read_group(folder, original):
        rows = [parse(p) for p in sorted((EDIT / folder).glob('*.txt'))]
        lookup = {row['id']: row for row in rows}
        check(len(rows) == len(lookup), f'IDs duplicados em {folder}')
        check(all(r['id'] in lookup for r in original), f'Arquivo ou ID original ausente em {folder}')
        return [lookup.pop(r['id']) for r in original] + list(lookup.values())
    shops = read_group('Lojas', base['shops']['shops'])
    for shop in shops:
        for e in shop['items']:
            e['section'], e['type'] = divmod(e['itemId'], 512)
        shop['count'] = len(shop['items'])
    db['shops'].update(shops=shops, count=len(shops), total_items=sum(s['count'] for s in shops))
    db['chaos_mix']['recipes'] = read_group('Chaos', base['chaos_mix']['recipes'])
    for k in db['runtime']:
        if not k.startswith('_'):
            db['runtime'][k] = read(f'Regras/{k}.txt')
    for k in db.keys() - {'items', 'shops', 'chaos_mix', 'runtime'}:
        val = read(f'Dados/{k}.txt')
        check(type(val) is type(base[k]), f'Estrutura inválida em {k}')
        db[k] = val
    db['shop_npcs']['count'] = len(db['shop_npcs']['npcs'])
    validate(db, base)
    changed = {k:encode(db[k]) for k in db if encode(base[k]) != encode(db[k])}
    print('Tabelas alteradas •', ', '.join(changed) or 'nenhuma')
    return old, changed


def commit(old, changed):
    if not changed:
        return
    check(old == snapshot(), 'Config foi alterada. Operação cancelada.')
    folder = WORK / ('Backup-' + stamp())
    files = {k: DATA / (k + '.json') for k in changed}
    before = {k:p.read_bytes() for k, p in files.items()}
    for k, p in files.items():
        write(folder / p.name, before[k])
    after = {**old, **{k:digest(v) for k, v in changed.items()}}
    write(folder / '_apos.json', encode(after))
    done = []
    try:
        check(old == snapshot(), 'Arquivos em uso. Feche o editor.')
        for k, p in files.items():
            write(p, changed[k])
            done.append(k)
        check(snapshot() == after, 'Falha na verificação pós-escrita')
    except BaseException:
        for k in done:
            write(files[k], before[k])
        raise
    print('Backup em', folder)


def undo():
    old = snapshot()
    for folder in sorted(WORK.glob('Backup-*'), reverse=True):
        if (folder / '_apos.json').is_file() and parse(folder / '_apos.json') == old:
            changes = {k:(folder / (k+'.json')).read_bytes() for k in old if (folder / (k+'.json')).is_file()}
            commit(old, changes)
            return
    raise ValueError('Nenhum backup compatível com a versão atual')


def run(action):
    if action == 'exportar':
        export()
    elif action == 'auditar':
        src = baseline()
        validate(src, src)
    elif action == 'restaurar':
        undo()
    elif action in ('validar', 'aplicar'):
        old, changes = prepare()
        if action == 'aplicar':
            commit(old, changes)
    else:
        raise ValueError('Use exportar, validar, aplicar, restaurar ou auditar')


if __name__ == '__main__':
    try:
        actions = ['exportar', 'validar', 'aplicar', 'restaurar', 'auditar']
        if len(sys.argv) == 1:
            print('Age of Aether • Feche o jogo e o Unreal antes de aplicar ou restaurar.')
            for i, name in enumerate(actions, 1):
                print(i, name)
            choice = input('Escolha o número da ação > ')
            check(choice in '12345' and len(choice) == 1, 'Escolha inválida')
            run(actions[int(choice) - 1])
        else:
            run(sys.argv[1])
    except (OSError, ValueError, TypeError, KeyError, IndexError, AttributeError) as err:
        sys.exit('Operação interrompida • ' + str(err))
