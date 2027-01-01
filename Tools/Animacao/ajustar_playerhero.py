"""ANIM-01 no Unreal. Executar com runpy.run_path e chamar run. Padrão de leitura."""
import importlib.util
import json
import os
from collections import Counter
from datetime import datetime
from pathlib import Path

_spec = importlib.util.spec_from_file_location(
    "aoa_playerhero_rates", Path(__file__).with_name("playerhero_rates.py"))
rates = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(rates)


def inspect_asset(ue, row):
    name = row["name"]
    pkg = rates.ROOT + name
    anim = ue.load_asset(pkg)
    if not isinstance(anim, ue.AnimSequence) or anim.get_path_name() != pkg + "." + name:
        raise ValueError("Sequência ausente, tipo divergente ou redirecionamento")
    sk = anim.get_skeleton()
    if not sk or sk.get_path_name().split(".", 1)[0] != rates.SKELETON:
        raise ValueError("Esqueleto diferente do PlayerHero")
    model = anim.get_editor_property("data_model_interface")
    fr = model.get_frame_rate()
    count = int(model.get_number_of_frames())
    if fr.denominator <= 0 or fr.numerator != 30 * fr.denominator:
        raise ValueError(f"Taxa de amostragem inesperada {fr.numerator}/{fr.denominator}")
    if count != row["frames"] or not rates.close(float(anim.get_play_length()), count / 30.0):
        raise ValueError(f"Duração ou número de quadros divergentes ({count})")
    actual = float(anim.get_editor_property("rate_scale"))
    return anim, actual, rates.decision(row, actual)


def execute(ue, mode, backup_dir, project):
    if mode not in ("plan", "apply", "verify"):
        raise ValueError("Modo esperado: plan, apply ou verify")
    if ue.EditorLevelLibrary.get_pie_worlds(True):
        raise RuntimeError("Encerre o PIE antes de inspecionar as sequências")
    table = rates.read_table()
    out = project / "Saved" / "AuditoriaAnim01"
    out.mkdir(exist_ok=True, parents=True)
    path = out / (mode + datetime.now().strftime("_%Y%m%d_%H%M%S_%f.json"))
    audit = dict(mode=mode, status="scanning", assets=[], writes=[], errors=[])

    def checkpoint():
        temp = path.with_suffix(".tmp")
        temp.write_text(json.dumps(audit, indent=2, ensure_ascii=False), encoding="utf-8")
        os.replace(temp, path)

    try:
        pending = {}
        for name, row in table.items():
            item = dict(name=name, target=row["target"], state="invalid")
            try:
                anim, actual, state = inspect_asset(ue, row)
                item.update(before=actual, state=state)
                if state == "pending":
                    pending[name] = anim
                if state == "conflict":
                    audit["errors"].append(f"{name} tem taxa local diferente da base e do alvo")
            except Exception as e:
                audit["errors"].append(name + " | " + str(e))
            audit["assets"].append(item)
        audit["before"] = dict(Counter(x["state"] for x in audit["assets"]))
        if audit["errors"]:
            raise RuntimeError("Divergências no pré-teste. Nenhum asset foi gravado.")
        if mode == "verify" and pending:
            raise RuntimeError(f"{len(pending)} sequências ainda pendentes")
        if mode == "apply" and pending:
            if not backup_dir:
                raise ValueError("Informe o diretório do backup offline")
            rates.check_backup(project, backup_dir, pending)
            dirty = {p.get_name() for p in ue.EditorLoadingAndSavingUtils.get_dirty_content_packages()}
            for name in pending:
                if rates.ROOT + name in dirty:
                    raise RuntimeError("Há edição local não salva em " + name)
            audit["status"] = "applying"
            audit["backup"] = str(backup_dir)
            checkpoint()
            # Registre o alvo antes do save para localizar uma possível escrita parcial.
            for name, anim in pending.items():
                row = table[name]
                audit["in_progress"] = name
                checkpoint()
                before = float(anim.get_editor_property("rate_scale"))
                if rates.decision(row, before) != "pending":
                    raise RuntimeError("Taxa mudou durante a aplicação: " + name)
                anim.set_editor_property("rate_scale", row["target"])
                if not rates.close(float(anim.get_editor_property("rate_scale")), row["target"]):
                    raise RuntimeError("A propriedade não assumiu a taxa correta: " + name)
                if not ue.EditorAssetLibrary.save_asset(rates.ROOT + name, only_if_is_dirty=False):
                    raise RuntimeError("Falha ao salvar " + name)
                audit["writes"].append(name)
                audit.pop("in_progress")
                checkpoint()
            after = Counter()
            for row in table.values():
                _, _, state = inspect_asset(ue, row)
                after[state] += 1
            audit["after"] = dict(after)
            if after != {"control": 62, "correct": 222}:
                raise RuntimeError("Pós-teste em memória falhou")
        audit["status"] = "ok"
    except Exception as exc:
        audit["errors"].append(str(exc))
        audit["status"] = "failed"
        raise
    finally:
        checkpoint()
        print("ANIM-01", audit["status"], audit.get("before"), "gravações", len(audit["writes"]), path)
    return audit


def run(mode="plan", backup_dir=None):
    import unreal
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
    if not (project / "AgeOfAether.uproject").is_file():
        raise RuntimeError("Abra o projeto AgeOfAether correto")
    return execute(unreal, mode, backup_dir, project)


if __name__ == "__main__":
    run()
