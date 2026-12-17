import argparse
import json
import re
import subprocess
from pathlib import Path

import optuna

MANIFEST_PATH = Path("instances/instances_manifest_10k.json")
BIN_PATH = Path("bin/algoritmoMemeticoOptuna.exe")
DB_URL = "sqlite:///optuna_jsp.db"
STUDY_NAME = "memetico_jsp_10k_100ind"

# Número de execuções (seeds) por instância durante o tuning
TRAIN_SEEDS = [1, 2, 3]
VAL_SEEDS = [1, 2, 3, 4, 5]

# Ordem crescente de custo para o MedianPruner cortar trials ruins cedo
DIFFICULTY_ORDER = {
    "trivial": 0,
    "easy": 1,
    "medium": 2,
    "hard": 3,
    "closed": 4,
    "open": 5,
}

# Número alto de gerações: o critério de parada real será tempo_limite ou LB
MAX_GENERATIONS = 10000
MAX_INDIVIDUOS = 100


def load_manifest(split: str):
    data = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
    time_limits = data["time_limits"]
    instances = [inst for inst in data["instances"] if inst["split"] == split]
    instances.sort(key=lambda x: DIFFICULTY_ORDER.get(x["difficulty"], 99))
    return time_limits, instances


def run_instance(inst: dict, time_limit: float, seed: int, params: dict, in_trial: bool = True) -> float:
    cmd = [
        str(BIN_PATH),
        inst["path"],
        "-",  # não grava arquivo de saída em disco
        str(MAX_GENERATIONS),
        str(MAX_INDIVIDUOS),
        f"{params['percCand']:.2f}",
        f"{params['percCandN']:.2f}",
        f"{params['stepN']:.2f}",
        str(params["movWN"]),
        f"{params['percCandWN']:.2f}",
        f"{params['percRandInd']:.2f}",
        f"{params['chanceMut']:.2f}",
        str(params["intensidadeMut"]),
        f"{params['percMutGlobal']:.2f}",
        str(params["iterMutGlobal"]),
        f"{params['percClones']:.2f}",
        str(params["iterResetClones"]),
        f"{params['percClonesReset']:.2f}",
        f"{params['percTorneioSub']:.2f}",
        str(inst.get("lb", 0)),
        str(time_limit),
        str(seed),
    ]

    # Timeout de segurança no subprocesso (+30s de margem sobre o limite do C)
    proc = subprocess.run(
        cmd,
        capture_output=True,
        text=True,
        timeout=time_limit + 30,
    )

    if proc.returncode == 2:
        if in_trial:
            raise optuna.TrialPruned()
        raise RuntimeError(
            f"Retorno 2 na instância {inst['name']} (seed={seed}):\n"
            f"STDERR: {proc.stderr}\nSTDOUT: {proc.stdout[-500:]}"
        )
    if proc.returncode != 0:
        raise RuntimeError(f"Erro na execução ({proc.returncode}): {proc.stderr}")

    match = re.search(r"OPTUNA_MAKESPAN=(\d+)", proc.stdout)
    if not match:
        raise ValueError(f"OPTUNA_MAKESPAN não encontrado na saída:\n{proc.stdout}")

    makespan = int(match.group(1))
    bks = inst["bks"]
    rpd = ((makespan - bks) / bks) * 100.0
    return rpd


def suggest_params(trial: optuna.Trial) -> dict:
    # Parâmetros em escala 0-100 (o C divide por 100.0f)
    perc_clones = trial.suggest_float("percClones", 1.0, 30.0)
    use_reset = trial.suggest_categorical("use_reset_clones", [True, False])

    iter_mut_global = trial.suggest_int("iterMutGlobal", 10, 200, step=10)
    if use_reset:
        iter_reset_clones = iter_mut_global + trial.suggest_int(
            "delta_iterResetClones", 10, 300, step=10
        )
        perc_clones_reset = trial.suggest_float(
            "percClonesReset", 0.5, perc_clones, log=True
        )
    else:
        iter_reset_clones = 0
        perc_clones_reset = 0.0

    return {
        "ind": MAX_INDIVIDUOS,
        "percCand": trial.suggest_float("percCand", 10.0, 90.0),
        "percCandN": trial.suggest_float("percCandN", 10.0, 80.0),
        "stepN": trial.suggest_float("stepN", 0.5, 20.0, log=True),
        "movWN": trial.suggest_int("movWN", 1, 10),
        "percCandWN": trial.suggest_float("percCandWN", 1.0, 90.0),
        "percRandInd": trial.suggest_float("percRandInd", 10.0, 90.0, log=True),
        "chanceMut": trial.suggest_float("chanceMut", 0.5, 50.0, log=True),
        "intensidadeMut": trial.suggest_int("intensidadeMut", 1, 10),
        "percMutGlobal": trial.suggest_float("percMutGlobal", 1.0, 90.0),
        "iterMutGlobal": iter_mut_global,
        "percClones": perc_clones,
        "iterResetClones": iter_reset_clones,
        "percClonesReset": perc_clones_reset,
        "percTorneioSub": trial.suggest_float("percTorneioSub", 5.0, 70.0),
    }


def make_objective(time_limits: dict, train_instances: list):
    def objective(trial: optuna.Trial) -> float:
        params = suggest_params(trial)
        rpds = []

        for step, inst in enumerate(train_instances):
            limit = time_limits[inst["difficulty"]]
            inst_rpds = [run_instance(inst, limit, s, params) for s in TRAIN_SEEDS]
            rpds.append(sum(inst_rpds) / len(inst_rpds))

            mean_rpd = sum(rpds) / len(rpds)
            trial.report(mean_rpd, step=step)
            if trial.should_prune():
                raise optuna.TrialPruned()

        return sum(rpds) / len(rpds)

    return objective


def reconstruct_best_params(best_trial_params: dict) -> dict:
    p = dict(best_trial_params)
    if p.pop("use_reset_clones", False):
        p["iterResetClones"] = p["iterMutGlobal"] + p.pop("delta_iterResetClones")
    else:
        p.pop("delta_iterResetClones", None)
        p["iterResetClones"] = 0
        p["percClonesReset"] = 0.0
    return p


def run_validation():
    study = optuna.load_study(study_name=STUDY_NAME, storage=DB_URL)
    best_params = reconstruct_best_params(study.best_trial.params)
    print("Melhores parâmetros:", best_params)

    time_limits, val_instances = load_manifest("validation")
    rpds = []
    for inst in val_instances:
        limit = time_limits[inst["difficulty"]]
        inst_rpds = [run_instance(inst, limit, s, best_params, in_trial=False) for s in VAL_SEEDS]
        inst_mean = sum(inst_rpds) / len(inst_rpds)
        rpds.append(inst_mean)
        print(f"[{inst['difficulty']:7s}] {inst['name']:8s} -> RPD médio: {inst_mean:.3f}%")

    print(f"\nRPD médio geral na validação ({len(val_instances)} instâncias): {sum(rpds)/len(rpds):.3f}%")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--trials", type=int, default=30)
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--validate", action="store_true")
    args = parser.parse_args()

    if args.validate:
        run_validation()
    else:
        time_limits, train_instances = load_manifest("train")
        study = optuna.create_study(
            study_name=STUDY_NAME,
            direction="minimize",
            storage=DB_URL,
            load_if_exists=True,
            pruner=optuna.pruners.MedianPruner(n_startup_trials=5, n_warmup_steps=3),
        )
        if len(study.trials) == 0:
            study.enqueue_trial({
            "ind": 60,
            "percClones": 22.66,
            "use_reset_clones": False,
            "iterMutGlobal": 10,
            "percCand": 33.70,
            "percCandN": 20.75,
            "stepN": 1.30,
            "movWN": 1,
            "percCandWN": 5.97,
            "percRandInd": 11.15,
            "chanceMut": 27.61,
            "intensidadeMut": 3,
            "percMutGlobal": 23.49,
            "percTorneioSub": 43.91,
        })
        study.optimize(
            make_objective(time_limits, train_instances),
            n_trials=args.trials,
            n_jobs=args.jobs,
        )
        print("Melhor RPD médio (treino):", study.best_value)
        print("Melhores parâmetros:", reconstruct_best_params(study.best_trial.params))