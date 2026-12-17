import argparse
import json
import re
import subprocess
from pathlib import Path

import optuna

MANIFEST_PATH = Path("instances/instances_manifest_la.json")
BIN_PATH = Path("bin/algoritmoMemeticoOptuna_v2.exe")
DB_URL = "sqlite:///optuna_jsp.db"
STUDY_NAME = "memetico_jsp_la_v7"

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

# Limites para numGeracoes e ind (o tempo_limite da instância continua valendo como teto)
MIN_GENERATIONS = 100
MAX_GENERATIONS = 300


def load_manifest(split: str):
    data = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
    time_limits = data["time_limits"]
    instances = [inst for inst in data["instances"] if inst["split"] == split]
    instances.sort(key=lambda x: DIFFICULTY_ORDER.get(x["difficulty"], 99))
    return time_limits, instances


def run_instance(inst: dict, time_limit: float, seed: int, params: dict, in_trial: bool = True) -> tuple[float, float]:
    cmd = [
        str(BIN_PATH),
        inst["path"],
        "-",  # não grava arquivo de saída em disco
        str(params["numGeracoes"]),
        str(params["ind"]),
        f"{params['percCand']:.2f}",
        f"{params['percCandN']:.2f}",
        f"{params['stepN']:.2f}",
        str(params["movWN"]),
        f"{params['percCandWN']:.2f}",
        f"{params['percRandInd']:.2f}",
        f"{params['chanceCrossover']:.2f}",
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
    time_match = re.search(r"OPTUNA_TIME=([\d.]+)", proc.stdout)
    exec_time = float(time_match.group(1)) if time_match else time_limit
    bks = inst["bks"]
    rpd = ((makespan - bks) / bks) * 100.0
    return rpd, exec_time


def suggest_params(trial: optuna.Trial) -> dict:
    # Parâmetros em escala 0-100 (o C divide por 100.0f)
    perc_clones = trial.suggest_float("percClones", 10.0, 25.0, step=1.0)
    use_reset = trial.suggest_categorical("use_reset_clones", [True, False])

    iter_mut_global = trial.suggest_int("iterMutGlobal", 10, 200, step=10)
    if use_reset:
        iter_reset_clones = iter_mut_global + trial.suggest_int(
            "delta_iterResetClones", 200, 300, step=10
        )
        perc_clones_reset = trial.suggest_float(
            "percClonesReset", 0.5, perc_clones, step=0.5
        )
    else:
        iter_reset_clones = 0
        perc_clones_reset = 0.0

    return {
        "numGeracoes": trial.suggest_int("numGeracoes", MIN_GENERATIONS, MAX_GENERATIONS, step=100),
        "ind": trial.suggest_int("ind", 100, 500, step=10),
        "percCand": trial.suggest_float("percCand", 5.0, 30.0, step=5.0),
        "percCandN": trial.suggest_float("percCandN", 10.0, 60.0, step=5.0),
        "stepN": trial.suggest_float("stepN", 1, 10.0, step=1.0),
        "movWN": trial.suggest_int("movWN", 1, 5, step=1),
        "percCandWN": trial.suggest_float("percCandWN", 40.0, 80.0, step=5.0),
        "percRandInd": trial.suggest_float("percRandInd", 50.0, 90.0, step=5.0),
        "chanceCrossover": trial.suggest_float("chanceCrossover", 50.0, 100.0, step=5.0),
        "chanceMut": trial.suggest_float("chanceMut", 10.0, 30.0, step=5.0),
        "intensidadeMut": trial.suggest_int("intensidadeMut", 1, 5, step=1),
        "percMutGlobal": trial.suggest_float("percMutGlobal", 50.0, 95.0, step=5.0),
        "iterMutGlobal": iter_mut_global,
        "percClones": perc_clones,
        "iterResetClones": iter_reset_clones,
        "percClonesReset": perc_clones_reset,
        "percTorneioSub": trial.suggest_float("percTorneioSub", 5.0, 30.0, step=5.0),
    }


def make_objective(time_limits: dict, train_instances: list):
    def objective(trial: optuna.Trial) -> float:
        params = suggest_params(trial)
        scores = []

        for step, inst in enumerate(train_instances):
            limit = time_limits[inst["difficulty"]]
            results = [run_instance(inst, limit, s, params) for s in TRAIN_SEEDS]
            inst_rpd = sum(r for r, _ in results) / len(results)
            inst_time = sum(t for _, t in results) / len(results)
            # RPD é o objetivo principal; menor tempo desempata a favor de execuções mais rápidas
            scores.append(inst_rpd + 1e-4 * (inst_time / limit))

            mean_score = sum(scores) / len(scores)
            trial.report(mean_score, step=step)
            if trial.should_prune():
                raise optuna.TrialPruned()

        return sum(scores) / len(scores)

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
        results = [run_instance(inst, limit, s, best_params, in_trial=False) for s in VAL_SEEDS]
        inst_mean = sum(r for r, _ in results) / len(results)
        inst_time = sum(t for _, t in results) / len(results)
        rpds.append(inst_mean)
        print(f"[{inst['difficulty']:7s}] {inst['name']:8s} -> RPD médio: {inst_mean:.3f}% | Tempo médio: {inst_time:.2f}s")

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
        study.optimize(
            make_objective(time_limits, train_instances),
            n_trials=args.trials,
            n_jobs=args.jobs,
        )
        print("Melhor RPD médio (treino):", study.best_value)
        print("Melhores parâmetros:", reconstruct_best_params(study.best_trial.params))