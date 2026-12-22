# prompt0 — 2026 prompt production

Perl workflow to bootstrap a dated production area and run a per-run
**pipeline of task scripts**. Successor to `run2025/scripts/processRuns`.
SLURM jobs still go through `slurm/run`.

```tcsh
cd /path/to/mu3eanca/prod/prompt0
```

---

## Layout

| Path | Role |
|------|------|
| `prompt` | CLI driver |
| `Prompt.pm` | Production-area setup/init |
| `Pipeline.pm` | Per-run task list, aliases, fail-fast |
| `TaskLib.pm` | Helpers for `tasks/*` (paths, RDB, ctx) |
| `tasks/` | One executable script per task |
| `prompt-base.cfg` | Shared defaults (pipeline, run_year, slurm wrappers, …) |
| `prompt-v7.1.cfg` | Version config (`base:` + workdir, GT, `[repo]` pins) |
| `host-merlin6.cfg` | merlin6 paths (`-H merlin6`; auto on `merlin-l-*`) |
| `host-moor.cfg` | Mac overlay (auto on `moor`) |

Shared clone/build: `../common/` (`ProdConfig`, `Setup`).

Host overlay is **`host-<platform>.cfg`**, not `config-<hostname>.cfg` as in startGT/relval. merlin6 is the platform; login nodes `merlin-l-001` / `merlin-l-002` map to it.

Production area:

```text
{setup_basedir}/{prompt_workdir}/
  mu3e/
  minalyzer/
  mutrig-offline-calibration/
  slurm/{prompt_workdir}.tar.gz
  slurm/jobs/{mlzr,trirec,sort,cor26,mmeta,anacomba,vertex,postdqm}/
  slurm/storage1/{mlzr,trirec,sort,cor26,mmeta,anacomba,vertex,postdqm}/
  githashes
  payloads/          # cdb_payload_dir, when set in the version cfg
```

`prompt_workdir` is **date-based** (`YYMMDD`), so a new cycle is a new directory, not a new release tag.

---

## Quick start

```tcsh
# 1) Edit host-merlin6.cfg paths if needed (once per platform).

# 2) Edit prompt-v7.1.cfg: prompt_workdir (today's YYMMDD) and [repo] pins.
#    Shared defaults live in prompt-base.cfg.

# 3) Dry-run first:
./prompt -H merlin6 -n list
./prompt -H merlin6 -n setup

# 4) On merlin6, with the usual software environment sourced:
./prompt setup
./prompt init
# or
./prompt bootstrap
```

`-s` overrides the dated workdir without editing the cfg:

```tcsh
./prompt -s 260915 bootstrap
```

---

## Targets

| Target | Description |
|--------|-------------|
| `setup` | Clone / checkout / build / relink `[repo]` packages (`-p` to restrict) |
| `init` | SLURM job/storage dirs, `githashes`, payload dir, alignment ROOT, tar for `slurm/run` |
| `bootstrap` | `setup` then `init` |
| `status` | Paths, binaries, tar |
| `list` | Resolved config + packages (default) |
| `run RUN ...` | Execute the pipeline for each run (`-P` selects the list). Numbers may be `12345` or `12345..12350` |
| `process RUN` | One starting run. Find `runNNNNN.mid.lz4` at that number and every higher one under `{raw_input_base}/010`, `011`, … and run the pipeline in that order. A file touched in the last two minutes is taken only when `fuser` shows it closed and its size and mtime stay put for `raw_settle` seconds (default 2); otherwise it waits for a later pass. Then sleep `process_sleep` seconds (default 60) and look again. `-n` scans once and does not sleep |
| `processEven RUN` | Same scan as `process`. Only even run numbers are passed to the pipeline |
| `processOdd RUN` | Same scan as `process`. Only odd run numbers are passed to the pipeline |
| `poolN RUN` | One run: reprocess raw files from that run upward. A range `A..B` reprocesses only runs in that inclusive range that have a raw file; missing numbers are logged and skipped. At most N children until the task named by `pool_long_from` for this `-P` spec (default `mu3esort`; `reco0=` holds the slot until the child exits). Later tasks do not hold a slot. The master prints submissions and exits only. Each child writes `runs/RUN/<stamp>-<pipeline>.log`. Stops when every child has finished |
| `prodN RUN` | Same pool as `poolN`. Each pass scans again from the start run and queues every raw file not already taken. A file that is still open or still growing is left for the next pass (`raw_settle`, same test as `process`). A free slot starts the newest waiting run, then the oldest, and alternates. After the current files, sleep `process_sleep` and look again |
| `cleanup RUN ...` | Remove per-run output; keep timestamped logs in `runs/XXXXX/` |
| `linkSort` | In `{data}/{year}/sort/{prompt_workdir}/`, symlink each missing `runNNNNN-sorted.root` (and any `runNNNNN-0xHH-sorted.root`) to the same path in the newest older `vNN` | 
| `linkMlzr` | Same for `{data}/{year}/mlzr/{prompt_workdir}/dqm_histos_NNNNN.root` |
| `linkCsv` | Same for `{setup_basedir}/{prompt_workdir}/mu3eanca/run2026/csv/pixelqualitylm-runN.csv` and `validatepixelqualitylm-runN.csv` |

Options:

```
-c FILE        config (default: prompt-v7.1.cfg)
-H PLATFORM    host-PLATFORM.cfg (default: hostname, with merlin-l-* → merlin6)
-s YYMMDD      override prompt_workdir
-p ID          only this [repo] id (setup; repeatable / comma-separated)
-P PIPE        pipeline alias or comma-separated tasks (default: cfg pipeline:)
-r RUNS        run numbers: 12345,12346 or inclusive 12345..12350
-j N           make -jN
-n             dry-run (do not start the tasks)
-z             run the tasks; do not upload to the RDB or the CDB
-f, --force    redo a task whose output file already exists (also --redo)
-M, --mem MEM  sbatch --mem for this invocation only (wrappers stay at 8G)
```

`-f` goes with the other options, before the target:

```tcsh
./prompt -f -P beam run 12345
./prompt -f -P midasmeta run 11800
./prompt -M 12G -P dqm run 11800
./prompt -c prompt-v09.cfg -n linkSort
./prompt -c prompt-v09.cfg linkMlzr
./prompt -c prompt-v09.cfg linkCsv
```

---

## Per-run pipeline

Each run walks a comma-separated list of **task scripts** in `tasks/`. An
entry in that list may be another alias, which is expanded in place. If a
task exits non-zero, the rest of the list is skipped for **that run** (the
next run still starts). `./prompt list` prints aliases and the known scripts.

```
pipeline: beam
pipeline_alias: beam=midasmeta,cdb_eventstuffv2,skipSmallRuns,minalyzer,rdb_getRunRecord,minalyzer_pdf,fillQualityPixels,cdb_pixelqualitylm,mu3esort,mu3ecor26,mu3etrirec
pipeline_alias: test=midasmeta
```

| Task | Description | Status |
|------|-------------|--------|
| `midasmeta` | SLURM `mu3e_midas_meta` (`njobs => 1`, job name `a` + run) on the raw MIDAS file; writes `<raw>.json` for `cdb_eventstuffv2` | live |
| `cdb_eventstuffv2` | eventstuffv2 payload from the midasmeta JSON, IOV insert, Mongo upload | live |
| `skipSmallRuns` | Stop this run if RDB Events < `min_events` (exit 1) | live |
| `minalyzer` | SLURM minalyzer over the raw file; hadd to `dqm_histos_XXXXX.root` | live |
| `rdb_getRunRecord` | `syncJSON --rdb` for this run into `cdb_json` (`-a -f RUN -l RUN`) | live |
| `minalyzer_pdf` | Login-node `Minalyzer_pdf` plots; upload the PDF to the RDB (`description=dqm`). `minalyzer_pdf_ignore_fail` continues when the PDF step fails and `detector_status_runRUN.json` exists | live |
| `batch_pipeline` | One SLURM job runs the `batch_pipeline` task list for this run; the login node submits and waits. Script and SLURM log/err are in `slurm/jobs/postdqm/RUN/` | live |
| `fillQualityPixels` | Login-node pixel quality LM from the merged ROOT (`run2025/analysis`) | live |
| `fillDetectorQualityPayloads` | Login-node tile, fibre, and pixel payloads from `detector_status_runRUN.json` and the fillQualityPixels CSV (`run2026`) | live |
| `cdb_pixelqualitylm` | IOV insert and CDB upload of the pixelqualitylm payload written by `fillQualityPixels` | live |
| `mu3esort` | SLURM mu3eSort (`njobs => 1`, no event splitting); output `run{srun}-sorted.root` under `sort/{workdir}/{block}/` | live |
| `mu3ecor26` | SLURM `mu3eCor26` (`njobs => 1`, no event splitting) on `run{srun}-sorted.root`; uploads `results/results-<run>/results-<run>.pdf` (`description=cor26`) | live |
| `mu3etrirec` | SLURM mu3eTrirec on the sorted ROOT (event splitting); hadd to `run{srun}-trirec.root` under `trirec/{workdir}/{block}/` | live |
| `mu3evertex` | SLURM mu3eVertexFit on the trirec ROOT (event splitting); hadd to `run{srun}-vertex.root` under `vertex/{workdir}/{block}/` | live |

```tcsh
./prompt -n run 12345
./prompt -z -P beam run 12345
./prompt -f -P beam run 12345
./prompt -P beam run 12345
./prompt -P batch_pipeline pool100 12345
./prompt -P minalyzer_pdf run 12345
./prompt -P fillQualityPixels run 9410
./prompt -P mu3esort run 9410
./prompt -P mu3etrirec run 9410
./prompt -P mu3evertex run 9410
./prompt -P midasmeta,skipSmallRuns -n run 12345 12346
./prompt -P beam -r 12345..12350 run
```

`A..B` includes both ends. A number from that range whose raw file is absent is logged and skipped; the following numbers still run, and the skip does not make `./prompt` exit non-zero. A single number still goes through the tasks, so a missing raw file there remains a hard failure. `A..B` may be mixed with commas and with numbers after `run` (`-r 12345..12350,13000 run 14000..14002`).

Exit codes from a task:

| Exit | Meaning |
|------|---------|
| 0 | Continue with the next task |
| 1 | Soft skip (e.g. `skipSmallRuns` when Events < `min_events`) |
| 2+ | Hard failure; `./prompt run` exits non-zero at the end |

Per-run log (stdout + stderr of `./prompt` and every task, also echoed
to the terminal). One file; the name uses the pipeline alias (`beam`, `test`):

```text
{setup_basedir}/{prompt_workdir}/runs/09410/
  ctx.cfg
  YYMMDD-HHMMSS-test.log
```

---

## Run year

Raw (and `{year}` in host `data_dir` / `raw_input_base`) follow the run number
in `prompt-base.cfg`:

```
run_year: 9410=2025
run_year: 2026
```

Runs `<= 9410` are 2025; `9411` and later are 2026 until you add the next bound.

---

## Adding a software package

In `prompt-v7.1.cfg` (or a date-copied cfg), add a `[repo]` block next to `mu3e`. `workdir` is the directory name under the production area (the git clone). `id` can contain hyphens. Optional `build_subdir` is a path inside that clone; cmake then runs as `cd <build_subdir> && mkdir _build && cd _build && cmake ..`. With `cmake: false`, repeat `make_subdir` and each directory is built with `make -jN`.

```
[repo]
id: some-tool
repo: "git@bitbucket.org:mu3e/some-tool"
checkout_branch: "dev"
workdir: some-tool
# build_subdir: summary_pdf
build: true
relink: false
submodules: false
# cmake_args: "-Dmu3e_DIR={mu3e}/install/{cmake_libdir}/cmake/mu3e"
```

If the batch job needs the package inside the tar (extracted by `slurm/run`):

```
tar_packages: some-tool
```

Prefixed keys also work (`minalyzer_repo:`, `minalyzer_checkout_branch:`, …) for ids that are `[A-Za-z0-9_]+`.

---

## Host overlay

`host-merlin6.cfg` (merlin6):

```
setup_basedir: "/data/experiment/mu3e/data/prod/prompt"
cmake_libdir: lib64
relink_script: "/psi/home/langenegger/mu3e/mu3eanca/perl/relinkBinFiles"
mu3eanca: "/psi/home/langenegger/mu3e/mu3eanca"
cdb_dbconn: "http://mu3edb0/cdb/"
data_dir: "/data/experiment/mu3e/data/{year}"
raw_input_base: "/data/experiment/mu3e/data/{year}/raw"
raw_input_layout: "runblock3"
slurm_run: "/psi/home/langenegger/mu3e/mu3eanca/slurm/run"
slurm_queue: "-p hourly"
```

Copy to `host-merlin7.cfg` when merlin7 paths are settled (`/data/project/mu3e/...`).
