# /// script
# requires-python = ">=3.11"
# dependencies = ["torch", "numpy", "huggingface_hub"]
# ///
"""Teach an imagining net on a rented graphics card (Hugging Face Jobs). It costs money: ask James first.

From a machine that is logged in, with imagine.py and the practice screens in a PRIVATE dataset repo of the same account:

    hf upload NAME/dream-desk tools/dream/imagine.py imagine.py --repo-type dataset --private
    hf upload NAME/dream-desk SCREENS.npz screens.npz --repo-type dataset
    hf jobs uv run --flavor a10g-small --timeout 50m --secrets HF_TOKEN tools/dream/hf_job.py NAME/dream-desk RUN --minutes 35 --batch 32 --c 128 --deep 6

Everything after RUN goes to `imagine.py learn`. Each kept stage is sent back to runs/RUN/ as it is made, so a job that is cut short loses little.
--timeout is the money limit: minutes x the price a minute (`hf jobs hardware`).
"""
import subprocess
import sys
import threading
import time
from pathlib import Path

from huggingface_hub import HfApi, hf_hub_download

repo, run, rest = sys.argv[1], sys.argv[2], sys.argv[3:]
here, api = Path("/tmp/dream"), HfApi()
if not api.repo_info(repo, repo_type="dataset").private:
    sys.exit(f"{repo} is public: the practice screens are private")
for f in ("imagine.py", "screens.npz"):
    hf_hub_download(repo, f, repo_type="dataset", local_dir=here)
for flag in ("--start", "--extra"):                                              # these name a folder or a file in the dataset repo
    if flag in rest:
        i = rest.index(flag) + 1
        for f in [rest[i]] if flag == "--extra" else [f"{rest[i]}/imagine.pt", f"{rest[i]}/vocab.json"]:
            hf_hub_download(repo, f, repo_type="dataset", local_dir=here)
        rest[i] = str(here / rest[i])
out = here / "out"
out.mkdir(parents=True, exist_ok=True)
going = subprocess.Popen(f"python -u {here}/imagine.py learn {here}/screens.npz {out} {' '.join(rest)} 2>&1 | tee {out}/log.txt", shell=True)


def send():
    api.upload_folder(repo_id=repo, repo_type="dataset", folder_path=out, path_in_repo=f"runs/{run}", commit_message=f"{run}: stages so far")


while going.poll() is None:
    time.sleep(5)
    if int(time.time()) % 300 < 5 and any(out.glob("*/vocab.json")):
        threading.Thread(target=lambda: send(), daemon=True).start()
send()
print("sent", sorted(p.name for p in out.iterdir()))
