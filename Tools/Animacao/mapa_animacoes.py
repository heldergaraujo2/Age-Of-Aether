"""Inventário local de assets em disco. Use PIE para verificar esqueleto e movimento."""
import argparse
import csv
import json
from pathlib import Path
import re

# Os clipes abreviados já remapeados não têm a numeração das ações de três dígitos.
LEGACY = ("espada parada", "andar com espada", "ataque", "habilidade", "impacto", "morte",
          "correr com espada", "ataque 2", "ataque 3", "ataque 4", "habilidade 2",
          "duas mãos parado", "duas mãos andar", "duas mãos correr", "duas mãos atacar",
          "duas mãos habilidade", "duas mãos ataque 2", "duas mãos ataque 3")
RAW = {0:"pose Set", 1:"repouso masculino", 2:"repouso FE/SU", 4:"espada parada", 11:"planar parado",
       15:"andar neutro", 16:"andar FE/SU", 17:"andar com espada", 25:"correr neutro",
       26:"correr com espada", 34:"voar em movimento", 39:"ataque de espada", 60:"espada 1",
       61:"espada 2", 62:"espada 3", 63:"espada 4", 141:"impacto", 146:"magia sem arma",
       148:"magia com arma", 150:"suporte", 151:"teleporte", 152:"clarão", 153:"inferno",
       154:"fogo", 160:"raio em cadeia",168:"drenagem",172:"invocação",183:"tempestade",
       184:"golpe de fogo",185:"raio",231:"morte"}
MON = {0:"repouso",2:"andar",3:"atacar",4:"ataque alternativo",5:"impacto",6:"morrer"}
def main(root):
    content = root / "Content"
    if not content.is_dir():
        raise SystemExit("Use --projeto apontando para a pasta do .uproject completo, com Content.")
    cfg = root/"Config/AoaGameData/visual_profiles.json"
    profiles = json.loads(cfg.read_text(encoding="utf-8-sig")) if cfg.exists() else {}
    rows = []
    def add(group, key, note, path):
        rel = path.split(".")[0][6:] if isinstance(path,str) and path.startswith("/Game/") else ""
        ok = bool(rel) and ".." not in rel and (content/(rel+".uasset")).is_file()
        rows.append((group,key,note,path,"presente" if ok else "pendente"))
    for size, values in [(2,enumerate(LEGACY)), (3,((i, RAW.get(i,"por identificar")) for i in range(284)))]:
        for idx, note in values:
            name = f"PlayerHero_Act{idx:0{size}d}"
            path = f"/Game/AgeOfAether/Characters/PlayerHero/{name}.{name}"
            key = f"action.{idx}" if size == 3 else name
            add("herói" if size == 3 else "remapeado",key,note,profiles.get(key,path) if size == 3 else path)
    for key, path in sorted(profiles.items()):
        if not key.startswith("action."):
            add("perfil",key,"vínculo local",path)
    for p in sorted(content.rglob("*.uasset")):
        name = p.stem
        if re.fullmatch(r"PlayerHero_Act\d{2,3}",name) and p.parent==content/"AgeOfAether/Characters/PlayerHero":
            continue
        m = re.search(r"_Act(\d+)$",name,re.I)
        if not m and not name.lower().startswith(("an_","anim_","as_")):
            continue
        path = "/Game/"+p.relative_to(content).with_suffix("").as_posix()+"."+name
        note = MON.get(int(m[1]),"por identificar") if m and "monster06" in path.lower() else "por identificar"
        add("outro clipe",name,note,path)
    dst = root/"Saved/Visual03/MapaAnimacoes.csv"
    dst.parent.mkdir(parents=True,exist_ok=True)
    with dst.open("w",encoding="utf-8-sig",newline="") as f:
        w=csv.writer(f,delimiter=";")
        w.writerow(("grupo","chave","uso proposto","asset","arquivo"))
        w.writerows(rows)
    missing = [k for g,k,n,p,v in rows if v=="pendente" and k in {f"action.{i}" for i in (0,1,11,15,16,25,34)}]
    print(f"{len(rows)} registros em {dst}")
    print("Locomoção pendente em disco", ", ".join(missing) or "nenhuma")
    print("A presença de um arquivo não comprova o tipo, a pose ou a compatibilidade do esqueleto.")
if __name__=="__main__":
    ap=argparse.ArgumentParser()
    ap.add_argument("--projeto",type=Path,default=Path(__file__).resolve().parents[2])
    main(ap.parse_args().projeto.resolve())
