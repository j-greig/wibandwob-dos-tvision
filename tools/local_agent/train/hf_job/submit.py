# /// script
# requires-python = ">=3.11"
# dependencies = ["huggingface_hub>=2.7"]
# ///
"""Run the rollout sample as a Hugging Face Job, and fetch its results.

    uv run tools/local_agent/train/hf_job/submit.py pack                  # tarball only, to check what ships
    uv run tools/local_agent/train/hf_job/submit.py run [--flavor l4x1] [--desks 12] [--k 8] [--timeout 2h]
    uv run tools/local_agent/train/hf_job/submit.py fetch [--to ~/wwdos-rollouts/hf]
    # train on job 1's passing runs, then compare base and the tuned model in one job:
    uv run .../submit.py run --flavor l40sx1 --timeout 3h --name wwdos-sft1 \
        --env OUT=/out/sft1 --env "SELECT_FROM=/out/<job1 id>/rollouts.jsonl" --env TRAIN=1 \
        --env "EVALS=base=Qwen/Qwen3.5-4B=holdout=4 sft1=sft=all=4"

Needs a Hugging Face login with Jobs access (`hf auth login`) and credit on the account. `run` packs the
tracked source (plus the three vendor trees the build needs; never modules-private), syncs it to the
account's private jobs-artifacts bucket, and starts job.sh in the vllm/vllm-openai image. Results go to a
read-write volume in the same bucket; `fetch` copies them back. An l4x1 costs $0.80 an hour.
"""
from __future__ import annotations

import argparse
import subprocess
import sys
import tarfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[3]
STAGE = Path.home() / ".cache" / "wwdos-hf-job"
SKIP_TOP = {"screenshots", "pdf", "casts", "paintings", "tfilm", "partykit", "unkernel", "kernel", "workspaces",
            "logs", "tracks", "scores", "rooms", "residents"}
VENDOR = ["vendor/tvision", "vendor/tvterm", "vendor/tvterm/deps/tvision", "vendor/tvterm/deps/vterm/libvterm"]


def _ls(root: Path) -> list[str]:
    out = subprocess.run(["git", "-C", str(root), "ls-files", "-z"], check=True, capture_output=True).stdout
    return [p for p in out.decode().split("\0") if p]


def pack() -> Path:
    STAGE.mkdir(parents=True, exist_ok=True)
    tar_path = STAGE / "wwdos-src.tar.gz"
    n = 0
    with tarfile.open(tar_path, "w:gz") as tar:
        for rel in _ls(REPO):
            top = rel.split("/", 1)[0]
            p = REPO / rel
            if top in SKIP_TOP or top == "modules-private" or rel.startswith("vendor/") or not p.is_file():
                continue
            tar.add(p, arcname=rel); n += 1
        for sub in VENDOR:
            for rel in _ls(REPO / sub):
                p = REPO / sub / rel
                if p.is_file() and not p.is_symlink():
                    tar.add(p, arcname=f"{sub}/{rel}"); n += 1
        mp = REPO / "vendor/MicropolisCore/MicropolisEngine/src"
        for p in sorted(mp.rglob("*")):
            if p.is_file():
                tar.add(p, arcname=str(p.relative_to(REPO))); n += 1
    (STAGE / "job.sh").write_bytes((HERE / "job.sh").read_bytes())
    print(f"{tar_path}: {n} files, {tar_path.stat().st_size / 1e6:.1f} MB")
    return STAGE


def run(a) -> int:
    from huggingface_hub import run_job, sync_job_volume, whoami
    me = whoami()["name"]
    stage = pack()
    out_local = Path(a.to).expanduser()
    out_local.mkdir(parents=True, exist_ok=True)
    src = sync_job_volume(str(stage), "/src")
    out = sync_job_volume(str(out_local), "/out", read_only=False)
    env = {"DESKS": str(a.desks), "ROLLOUT_K": str(a.k), "MODEL": a.model, "STEPS": str(a.steps),
           "TEMPERATURE": str(a.temperature)}
    for kv in a.env or []:  # stage settings for job.sh: SELECT_FROM, TRAIN, EVALS, OUT, PER_GOAL, EPOCHS, LR
        k, _, v = kv.partition("=")
        env[k] = v
    job = run_job(image=a.image, command=["bash", "/src/job.sh"], env=env, flavor=a.flavor, timeout=a.timeout,
                  name=a.name, volumes=[src, out], labels={"project": "wwdos-local-agent"})
    print(f"job {job.id} as {me} on {a.flavor}: {job.url}")
    print(f"logs: hf jobs logs {job.id}    results: uv run {Path(__file__).relative_to(REPO)} fetch --to {out_local}")
    (out_local / "LAST_JOB").write_text(f"{job.id}\n{out.source}\n{out.path or ''}\n")
    return 0


def fetch(a) -> int:
    from huggingface_hub import sync_bucket
    out_local = Path(a.to).expanduser()
    job_id, source, path = (out_local / "LAST_JOB").read_text().splitlines()[:3]
    remote = f"hf://buckets/{source}" + (f"/{path}" if path else "")
    # merged checkpoints are 8 GB each: leave them in the bucket unless asked
    sync_bucket(remote, str(out_local), exclude=None if a.all else ["*/merged/*"])
    print(f"fetched {remote} -> {out_local} (job {job_id})")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("pack")
    r = sub.add_parser("run")
    r.add_argument("--flavor", default="l4x1")
    r.add_argument("--image", default="vllm/vllm-openai:latest")
    r.add_argument("--model", default="Qwen/Qwen3.5-4B")
    r.add_argument("--desks", type=int, default=12)
    r.add_argument("--k", type=int, default=8)
    r.add_argument("--steps", type=int, default=12)
    r.add_argument("--temperature", type=float, default=1.0)
    r.add_argument("--timeout", default="2h")
    r.add_argument("--to", default="~/wwdos-rollouts/hf")
    r.add_argument("--name", default="wwdos-rollouts")
    r.add_argument("--env", action="append", help="KEY=VALUE for job.sh (repeatable)")
    f = sub.add_parser("fetch")
    f.add_argument("--all", action="store_true", help="also fetch merged model weights")
    f.add_argument("--to", default="~/wwdos-rollouts/hf")
    a = ap.parse_args()
    if a.cmd == "pack":
        pack()
        return 0
    return {"run": run, "fetch": fetch}[a.cmd](a)


if __name__ == "__main__":
    sys.exit(main())
