"""ANIM-01. Taxas de referência, controle de arquivos e plano sem dependência do editor."""
import csv
import hashlib
import io
import math
import shutil
from collections import Counter
from pathlib import Path

TABLE = Path(__file__).with_name("playerhero_taxas.csv")
# Bytes UTF-8 com finais LF. A leitura normaliza CRLF do checkout no Windows.
TABLE_SHA256 = "59c720c4e738f1d083a472d6e2f29c9174a0172f88c18d1aad84df11dd75f44e"
ROOT = "/Game/AgeOfAether/Characters/PlayerHero/"
RELATIVE = Path("Content/AgeOfAether/Characters/PlayerHero")
SKELETON = ROOT + "PlayerHero_Skeleton"
CHANGE = "INCORRETO_RATESCALE"
ALIAS = "OK_ALIAS_CURADO"
CONTROL = "OK_RATESCALE_DEFAULT"
EPS = 1e-5


def close(x, y):
    return math.isfinite(x) and abs(x - y) <= EPS


def read_table(path=TABLE):
    text = Path(path).read_text(encoding="utf-8-sig")
    if hashlib.sha256(text.encode()).hexdigest() != TABLE_SHA256:
        raise ValueError("Tabela de taxas diferente da revisão ANIM-01")
    rows = {}
    for line in csv.DictReader(io.StringIO(text)):
        index, name = int(line["action"]), line["name"]
        speed, before = float(line["play_speed"]), float(line["old_rate"])
        frames, status = int(line["frames"]), line["status"]
        goal = 25.0 * speed / 30.0
        if (name in rows or not close(goal, float(line["target_rate"])) or
                frames < 1 or not 0 < goal <= 1 or
                (status != ALIAS and name != f"PlayerHero_Act{index:03d}") or
                (status == CHANGE) == close(before, goal)):
            raise ValueError(f"Linha de referência inválida em {name}")
        rows[name] = dict(name=name, action=index, frames=frames, target=goal,
                          old=before, status=status)
    if (Counter(r['status'] for r in rows.values()) != {CHANGE: 222, CONTROL: 44, ALIAS: 18}
            or {r['action'] for r in rows.values()} != set(range(284))):
        raise ValueError("Cobertura inválida de PlayerHero")
    return rows


def rate_for_import(rows, index, name):
    row = rows.get(name)
    if not row or row["status"] == ALIAS or row["action"] != index:
        raise ValueError(f"Entrada inesperada no lote bruto: {index} / {name}")
    return row["target"]


def decision(row, actual):
    if close(actual, row["target"]):
        return "correct" if row["status"] == CHANGE else "control"
    if row["status"] == CHANGE and close(actual, row["old"]):
        return "pending"
    return "conflict"


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1048576), b""):
            h.update(block)
    return h.hexdigest()


def package_files(project, name):
    prefix = Path(project) / RELATIVE / name
    main = prefix.with_suffix(".uasset")
    if not main.is_file():
        raise FileNotFoundError(main)
    files = [main]
    for ext in (".uexp", ".ubulk", ".uptnl", ".m.ubulk"):
        sidecar = prefix.with_suffix(ext)
        if sidecar.is_file():
            files.append(sidecar)
    return files


def backup(project, dest):
    """Executar com editor fechado. Exige diretório de saída novo."""
    project, dest = Path(project).resolve(), Path(dest).resolve()
    if not (project / "AgeOfAether.uproject").is_file():
        raise ValueError("Projeto AgeOfAether não encontrado")
    if (project / "Content") in (dest, *dest.parents):
        raise ValueError("O backup precisa ficar fora de Content")
    rows = read_table()
    files = [p for name in rows for p in package_files(project, name)]
    dest.mkdir(parents=True, exist_ok=False)
    manifest = []
    for src in files:
        target = dest / src.relative_to(project)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, target)
        sha = digest(src)
        if digest(target) != sha:
            raise IOError(f"Falha na cópia de {src.name}")
        manifest.append(sha + "  " + src.relative_to(project).as_posix())
    (dest / "SHA256.txt").write_text("\n".join(manifest) + "\n", encoding="utf-8")
    print("Backup verificado", len(files), "arquivos em", dest)


def check_backup(project, dest, pending):
    """Nenhum pacote pendente pode ter mudado desde a cópia."""
    dest = Path(dest).resolve()
    if (project / "Content") in (dest, *dest.parents):
        raise ValueError("Cópia inválida dentro de Content")
    saved = {}
    for line in (dest / "SHA256.txt").read_text(encoding="utf-8").splitlines():
        sha, name = line.split("  ", 1)
        saved[name] = sha
    for name in pending:
        here = package_files(project, name)
        there = package_files(dest, name)
        if [p.name for p in here] != [p.name for p in there]:
            raise ValueError(f"Arquivos auxiliares divergentes em {name}")
        for live, original in zip(here, there):
            key = live.relative_to(project).as_posix()
            if live.samefile(original) or digest(original) != saved.get(key) or digest(live) != saved[key]:
                raise ValueError(f"Backup incompatível com {key}")


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--backup", type=Path, help="diretório novo fora de Content")
    parser.add_argument("--project", type=Path, default=Path(__file__).resolve().parents[2])
    args = parser.parse_args()
    if args.backup:
        backup(args.project, args.backup)
    else:
        print(dict(Counter(r["status"] for r in read_table().values())))
