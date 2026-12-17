import argparse
import json
import re
import subprocess
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from datetime import datetime
from pathlib import Path


# ==============================================================================
# CONFIGURAÇÃO PRINCIPAL (EDITE AQUI FACILMENTE)
# ==============================================================================

DEFAULT_BIN_PATH = Path("bin/AM_v2.exe")
DEFAULT_INSTANCES_ROOT = Path("instances")
DEFAULT_MANIFEST_PATH = Path("instances/instances_manifest.json")
DEFAULT_OUT_ROOT = Path("out/AM")
DEFAULT_RUNS_PER_INSTANCE = 5

# Parâmetros do Algoritmo Memético (valores percentuais na escala 0-100,
# pois o algoritmoMemetico_v2.c divide esses campos por 100.0 internamente).
# Substitua pelos melhores parâmetros encontrados no Optuna quando desejar.

# memetico_jsp_ta_v2
# DEFAULT_PARAMS = {
#     "numGeracoes": 5000,
#     "ind": 80,
#     "percCand": 86.0,
#     "percCandN": 15.0,
#     "stepN": 8.5,
#     "movWN": 1,
#     "percCandWN": 14.0,
#     "percRandInd": 81.0,
#     "chanceCrossover": 70.0,
#     "chanceMut": 35.0,
#     "intensidadeMut": 2,
#     "percMutGlobal": 5.0,
#     "iterMutGlobal": 130,
#     "percClones": 29,
#     "iterResetClones": 0.0,
#     "percClonesReset": 0.0,
#     "percTorneioSub": 35.0,
#     "limiteInferior": 0,
# }

# memetico_jsp_la_v3
# DEFAULT_PARAMS = {
#     "numGeracoes": 800,
#     "ind": 70,
#     "percCand": 83.0,
#     "percCandN": 20.0,
#     "stepN": 12.5,
#     "movWN": 1,
#     "percCandWN": 70.0,
#     "percRandInd": 55.0,
#     "chanceCrossover": 90.0,
#     "chanceMut": 28.0,
#     "intensidadeMut": 4,
#     "percMutGlobal": 60.0,
#     "iterMutGlobal": 190,
#     "percClones": 20.0,
#     "iterResetClones": 280,
#     "percClonesReset": 18.5,
#     "percTorneioSub": 10.0,
#     "limiteInferior": 0,
# }

# memetico_jsp_la_v4
DEFAULT_PARAMS = {
    "numGeracoes": 800,
    "ind": 150,
    "percCand": 50.0,
    "percCandN": 30.0,
    "stepN": 2.0,
    "movWN": 2,
    "percCandWN": 50.0,
    "percRandInd": 70.0,
    "chanceCrossover": 90.0,
    "chanceMut": 20.0,
    "intensidadeMut": 5,
    "percMutGlobal": 75.0,
    "iterMutGlobal": 200,
    "percClones": 21.0,
    "iterResetClones": 0.0,
    "percClonesReset": 0.0,
    "percTorneioSub": 10.0,
    "limiteInferior": 0,
}
# ==============================================================================


def natural_sort_key(path: Path):
    """Ordena nomes como la01, la02, ..., la10 em ordem numérica natural."""
    parts = re.split(r"(\d+)", path.stem)
    return [int(p) if p.isdigit() else p.lower() for p in parts]


def format_duration(seconds: float) -> str:
    hours, rem = divmod(seconds, 3600)
    minutes, secs = divmod(rem, 60)
    return f"{int(hours):02d}h {int(minutes):02d}m {secs:06.3f}s"


def resolve_family_dir(family: str, instances_root: Path) -> Path:
    candidate = instances_root / family
    if candidate.is_dir():
        return candidate
    direct = Path(family)
    if direct.is_dir():
        return direct
    raise FileNotFoundError(
        f"Pasta da família não encontrada em '{candidate}' nem em '{direct}'."
    )


def resolve_individual_instances(names: list[str], instances_root: Path) -> list[Path]:
    """Resolve uma lista de nomes ou caminhos de instâncias individualmente."""
    all_txt = {p.stem.lower(): p for p in instances_root.rglob("*.txt") if p.is_file()}
    resolved: list[Path] = []
    seen: set[Path] = set()

    for raw in names:
        p = Path(raw)
        found: Path | None = None
        if p.is_file():
            found = p
        elif (instances_root / p).is_file():
            found = instances_root / p
        elif (instances_root / f"{raw}.txt").is_file():
            found = instances_root / f"{raw}.txt"
        else:
            key = p.stem.lower()
            found = all_txt.get(key)

        if found is None:
            raise FileNotFoundError(
                f"Instância '{raw}' não encontrada diretamente nem em '{instances_root}'."
            )
        if found not in seen:
            seen.add(found)
            resolved.append(found)

    return resolved


def load_params(params_file: Path | None, limite_inferior_override: int | None) -> dict:
    params = dict(DEFAULT_PARAMS)
    if params_file is not None:
        loaded = json.loads(params_file.read_text(encoding="utf-8"))
        params.update(loaded)
    if limite_inferior_override is not None:
        params["limiteInferior"] = limite_inferior_override
    return params


def load_manifest_index(manifest_path: Path | None) -> dict[str, dict]:
    """Carrega o manifest e indexa por caminho normalizado e por stem/name."""
    if manifest_path is None or not manifest_path.exists():
        return {}

    data = json.loads(manifest_path.read_text(encoding="utf-8"))
    index: dict[str, dict] = {}
    for entry in data.get("instances", []):
        raw_path = entry.get("path", "")
        if raw_path:
            norm_path = Path(raw_path).as_posix().lower()
            index[norm_path] = entry
            index[Path(raw_path).stem.lower()] = entry
        name = entry.get("name", "")
        if name:
            index[name.lower()] = entry
    return index


def get_instance_metadata(instance_path: Path, manifest_index: dict[str, dict]) -> tuple[int | None, int | None]:
    """Retorna (bks, lb) do manifest para a instância, ou (None, None) se não encontrada."""
    if not manifest_index:
        return None, None
    entry = (
        manifest_index.get(instance_path.as_posix().lower())
        or manifest_index.get(instance_path.stem.lower())
    )
    if not entry:
        return None, None
    return entry.get("bks"), entry.get("lb")


def build_command(
    bin_path: Path,
    instance_path: Path,
    output_file: Path,
    params: dict,
) -> list[str]:
    return [
        str(bin_path),
        str(instance_path),
        str(output_file),
        str(int(params["numGeracoes"])),
        str(int(params["ind"])),
        f"{float(params['percCand']):.4f}",
        f"{float(params['percCandN']):.4f}",
        f"{float(params['stepN']):.4f}",
        str(int(params["movWN"])),
        f"{float(params['percCandWN']):.4f}",
        f"{float(params['percRandInd']):.4f}",
        f"{float(params['chanceCrossover']):.4f}",
        f"{float(params['chanceMut']):.4f}",
        str(int(params["intensidadeMut"])),
        f"{float(params['percMutGlobal']):.4f}",
        str(int(params["iterMutGlobal"])),
        f"{float(params['percClones']):.4f}",
        str(int(params["iterResetClones"])),
        f"{float(params['percClonesReset']):.4f}",
        f"{float(params['percTorneioSub']):.4f}",
        str(int(params.get("limiteInferior", 0))),
    ]


def parse_execution_result(stdout: str, output_file: Path) -> tuple[int, float]:
    makespan_match = re.search(
        r"Makespan decodificado via Algoritmo Memetico \(Crossover\):\s*(\d+)",
        stdout,
    )
    time_match = re.search(r"Tempo de execucao:\s*([\d.]+)\s*segundos", stdout)

    if makespan_match and time_match:
        return int(makespan_match.group(1)), float(time_match.group(1))

    if output_file.exists():
        content = output_file.read_text(encoding="utf-8", errors="replace")
        if not makespan_match:
            makespan_match = re.search(r"Makespan Final:\s*(\d+)", content)
        if not time_match:
            time_match = re.search(
                r"Tempo Total de Execucao:\s*([\d.]+)\s*segundos", content
            )

    if not makespan_match:
        raise ValueError(
            f"Não foi possível extrair o makespan da saída.\nSTDOUT:\n{stdout[-500:]}"
        )

    makespan = int(makespan_match.group(1))
    exec_time = float(time_match.group(1)) if time_match else 0.0
    return makespan, exec_time


def run_single_execution(
    bin_path: Path,
    instance_path: Path,
    instance_out_dir: Path,
    run_idx: int,
    params: dict,
) -> dict:
    instance_name = instance_path.stem
    output_file = instance_out_dir / f"{instance_name}_run_{run_idx:02d}.txt"
    cmd = build_command(bin_path, instance_path, output_file, params)

    wall_start = time.perf_counter()
    proc = subprocess.run(cmd, capture_output=True, text=True)
    wall_elapsed = time.perf_counter() - wall_start

    if proc.returncode != 0:
        raise RuntimeError(
            f"Falha na instância {instance_name} (run {run_idx}, código {proc.returncode}):\n"
            f"STDERR: {proc.stderr}\nSTDOUT: {proc.stdout[-500:]}"
        )

    makespan, algo_time = parse_execution_result(proc.stdout, output_file)
    exec_time = algo_time if algo_time > 0.0 else wall_elapsed

    return {
        "run": run_idx,
        "makespan": makespan,
        "exec_time": exec_time,
        "output_file": output_file,
    }


def run_instance_batch(
    bin_path: Path,
    instance_path: Path,
    batch_dir: Path,
    runs: int,
    params: dict,
    bks: int | None = None,
    lb: int | None = None,
    use_manifest_lb: bool = True,
) -> dict:
    instance_name = instance_path.stem
    instance_out_dir = batch_dir / instance_name
    instance_out_dir.mkdir(parents=True, exist_ok=True)

    run_params = dict(params)
    if use_manifest_lb and lb is not None:
        run_params["limiteInferior"] = lb

    run_results = []
    for run_idx in range(1, runs + 1):
        res = run_single_execution(
            bin_path=bin_path,
            instance_path=instance_path,
            instance_out_dir=instance_out_dir,
            run_idx=run_idx,
            params=run_params,
        )
        run_results.append(res)
        print(
            f"  [{instance_name}] Run {run_idx}/{runs} -> "
            f"Makespan: {res['makespan']} | Tempo: {res['exec_time']:.4f}s"
        )

    # Melhor solução: menor makespan; em caso de empate, menor tempo de execução
    best_run = min(run_results, key=lambda r: (r["makespan"], r["exec_time"]))
    avg_makespan = sum(r["makespan"] for r in run_results) / len(run_results)
    avg_time = sum(r["exec_time"] for r in run_results) / len(run_results)
    gap_pct = ((best_run["makespan"] - bks) / bks) * 100.0 if bks else None

    return {
        "instance": instance_name,
        "instance_path": str(instance_path),
        "bks": bks,
        "lb": run_params.get("limiteInferior", 0),
        "best_makespan": best_run["makespan"],
        "gap_pct": gap_pct,
        "best_time": best_run["exec_time"],
        "best_run": best_run["run"],
        "avg_makespan": avg_makespan,
        "avg_time": avg_time,
        "runs": run_results,
    }


def write_batch_summary(
    summary_path: Path,
    family_name: str,
    family_dir: Path,
    bin_path: Path,
    batch_dir: Path,
    runs: int,
    params: dict,
    results: list[dict],
    total_batch_time: float,
    started_at: datetime,
    finished_at: datetime,
) -> None:
    lines = [
        "========================================================================",
        "               RESUMO DO BATCH DE TESTES - ALGORITMO MEMETICO           ",
        "========================================================================",
        f"Familia testada        : {family_name} ({family_dir})",
        f"Executavel             : {bin_path}",
        f"Pasta do batch         : {batch_dir}",
        f"Execucoes por instancia: {runs}",
        f"Inicio                 : {started_at.strftime('%Y-%m-%d %H:%M:%S')}",
        f"Fim                    : {finished_at.strftime('%Y-%m-%d %H:%M:%S')}",
        f"Tempo total do batch   : {total_batch_time:.4f} segundos ({format_duration(total_batch_time)})",
        "",
        "------------------------- PARAMETROS UTILIZADOS ------------------------",
    ]

    for key, value in params.items():
        lines.append(f"{key:<22}: {value}")

    lines.extend(
        [
            "",
            "------------------- RESULTADOS POR INSTANCIA (MELHOR) ------------------",
            f"{'Instancia':<14} | {'BKS':>6} | {'Melhor Makespan':>15} | {'Gap (%)':>8} | {'Tempo Melhor (s)':>16} | {'Run':>4} | {'Makespan Medio':>14} | {'Tempo Medio (s)':>15}",
            "-" * 112,
        ]
    )

    for r in results:
        bks_str = f"{r['bks']:>6d}" if r["bks"] is not None else f"{'-':>6}"
        gap_str = f"{r['gap_pct']:>7.2f}%" if r["gap_pct"] is not None else f"{'-':>8}"
        lines.append(
            f"{r['instance']:<14} | "
            f"{bks_str} | "
            f"{r['best_makespan']:>15d} | "
            f"{gap_str} | "
            f"{r['best_time']:>16.6f} | "
            f"{r['best_run']:>4d} | "
            f"{r['avg_makespan']:>14.2f} | "
            f"{r['avg_time']:>15.6f}"
        )

    lines.append("=" * 112)
    summary_path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(
        description="Executa testes em massa do Algoritmo Memético por família de instâncias."
    )
    parser.add_argument(
        "--family",
        "-f",
        required=False,
        default=None,
        help="Nome da família em instances/ (ex: la, ta, ft, abz) ou caminho para a pasta.",
    )
    parser.add_argument(
        "--runs",
        "-r",
        type=int,
        default=DEFAULT_RUNS_PER_INSTANCE,
        help=f"Número de execuções por instância (padrão: {DEFAULT_RUNS_PER_INSTANCE}).",
    )
    parser.add_argument(
        "--bin",
        type=Path,
        default=DEFAULT_BIN_PATH,
        help=f"Caminho para o executável compilado (padrão: {DEFAULT_BIN_PATH}).",
    )
    parser.add_argument(
        "--instances-root",
        type=Path,
        default=DEFAULT_INSTANCES_ROOT,
        help=f"Pasta raiz das instâncias (padrão: {DEFAULT_INSTANCES_ROOT}).",
    )
    parser.add_argument(
        "--out-dir",
        "-o",
        type=Path,
        default=DEFAULT_OUT_ROOT,
        help=f"Pasta raiz de saída (padrão: {DEFAULT_OUT_ROOT}).",
    )
    parser.add_argument(
        "--batch-name",
        "-n",
        type=str,
        default=None,
        help="Nome da subpasta deste batch dentro de out/AM (padrão: <familia>_<timestamp>).",
    )
    parser.add_argument(
        "--instances",
        "-i",
        nargs="+",
        default=None,
        help="Uma ou mais instâncias individuais (ex: -i la01 ta01js) ou filtro quando usado com --family.",
    )
    parser.add_argument(
        "--params-file",
        type=Path,
        default=None,
        help="Arquivo JSON opcional para sobrescrever DEFAULT_PARAMS.",
    )
    parser.add_argument(
        "--limite-inferior",
        type=int,
        default=None,
        help="Sobrescreve limiteInferior de DEFAULT_PARAMS (e do manifest).",
    )
    parser.add_argument(
        "--manifest",
        type=Path,
        default=DEFAULT_MANIFEST_PATH,
        help=f"Arquivo manifest JSON com BKS e LB (padrão: {DEFAULT_MANIFEST_PATH}).",
    )
    parser.add_argument(
        "--jobs",
        "-j",
        type=int,
        default=1,
        help="Número de instâncias executadas em paralelo (padrão: 1 = sequencial).",
    )

    args = parser.parse_args()

    if not args.family and not args.instances:
        parser.error("Informe --family/-f ou --instances/-i (ou ambos).")
    if args.runs < 1:
        raise ValueError("--runs deve ser pelo menos 1.")
    if not args.bin.exists():
        raise FileNotFoundError(f"Executável não encontrado: {args.bin}")

    params = load_params(args.params_file, args.limite_inferior)
    manifest_index = load_manifest_index(args.manifest)
    use_manifest_lb = args.limite_inferior is None

    if args.family:
        family_dir = resolve_family_dir(args.family, args.instances_root)
        family_name = family_dir.name
        instance_files = sorted(
            [p for p in family_dir.iterdir() if p.is_file() and p.suffix.lower() == ".txt"],
            key=natural_sort_key,
        )
        if args.instances:
            allowed = {Path(name).stem.lower() for name in args.instances}
            instance_files = [p for p in instance_files if p.stem.lower() in allowed]
    else:
        family_dir = args.instances_root
        instance_files = resolve_individual_instances(args.instances, args.instances_root)
        family_name = instance_files[0].stem if len(instance_files) == 1 else "custom"

    if not instance_files:
        raise FileNotFoundError("Nenhuma instância .txt encontrada para os critérios informados.")

    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    batch_name = args.batch_name or f"{family_name}_{timestamp}"
    batch_dir = args.out_dir / batch_name
    batch_dir.mkdir(parents=True, exist_ok=True)

    print(f"Iniciando batch '{batch_name}'")
    print(f"Família: {family_name} ({len(instance_files)} instâncias, {args.runs} execuções cada)")
    print(f"Saída: {batch_dir}\n")

    started_at = datetime.now()
    batch_start = time.perf_counter()

    results_by_name = {}
    if args.jobs <= 1:
        for inst_path in instance_files:
            bks, lb = get_instance_metadata(inst_path, manifest_index)
            print(f"Rodando instância {inst_path.stem}" + (f" (BKS={bks}, LB={lb})" if bks is not None else "") + "...")
            res = run_instance_batch(
                bin_path=args.bin,
                instance_path=inst_path,
                batch_dir=batch_dir,
                runs=args.runs,
                params=params,
                bks=bks,
                lb=lb,
                use_manifest_lb=use_manifest_lb,
            )
            results_by_name[inst_path.stem] = res
            gap_info = f", gap={res['gap_pct']:.2f}%" if res["gap_pct"] is not None else ""
            print(
                f"-> Melhor {inst_path.stem}: makespan={res['best_makespan']}{gap_info} "
                f"(tempo={res['best_time']:.4f}s, run={res['best_run']})\n"
            )
    else:
        with ThreadPoolExecutor(max_workers=args.jobs) as executor:
            future_to_inst = {}
            for inst_path in instance_files:
                bks, lb = get_instance_metadata(inst_path, manifest_index)
                fut = executor.submit(
                    run_instance_batch,
                    args.bin,
                    inst_path,
                    batch_dir,
                    args.runs,
                    params,
                    bks,
                    lb,
                    use_manifest_lb,
                )
                future_to_inst[fut] = inst_path
            for future in as_completed(future_to_inst):
                inst_path = future_to_inst[future]
                res = future.result()
                results_by_name[inst_path.stem] = res
                gap_info = f", gap={res['gap_pct']:.2f}%" if res["gap_pct"] is not None else ""
                print(
                    f"-> Concluído {inst_path.stem}: melhor makespan={res['best_makespan']}{gap_info} "
                    f"(tempo={res['best_time']:.4f}s, run={res['best_run']})"
                )

    total_batch_time = time.perf_counter() - batch_start
    finished_at = datetime.now()

    ordered_results = [results_by_name[p.stem] for p in instance_files]
    summary_path = batch_dir / "resumo_batch.txt"

    write_batch_summary(
        summary_path=summary_path,
        family_name=family_name,
        family_dir=family_dir,
        bin_path=args.bin,
        batch_dir=batch_dir,
        runs=args.runs,
        params=params,
        results=ordered_results,
        total_batch_time=total_batch_time,
        started_at=started_at,
        finished_at=finished_at,
    )

    print("Batch finalizado!")
    print(f"Tempo total: {total_batch_time:.2f}s ({format_duration(total_batch_time)})")
    print(f"Resumo salvo em: {summary_path}")


if __name__ == "__main__":
    main()
