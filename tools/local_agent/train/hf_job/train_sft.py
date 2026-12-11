"""LoRA SFT of the student on rollouts.py select rows ({"messages", "tools"}; the last message is the target).

Each row is rendered with the model's own chat template, thinking off, exactly as vLLM renders the request at
inference: prompt = messages[:-1] + generation prompt, target = the rest of the full rendering. Only target
tokens carry loss. The model is loaded with its native class (Qwen3.5 is a vision-language checkpoint), LoRA goes
on the language model's linear layers only, and the merged model is saved in the original format so vLLM serves
it like the base.

    python train_sft.py --data /out/rft1 --base Qwen/Qwen3.5-4B --out /out/sft1 [--epochs 2] [--lr 1e-4]
"""
from __future__ import annotations

import argparse
import json
import math
import random
import time
from pathlib import Path

import torch
from torch import nn


def render(tok, messages, tools):
    kw = dict(tools=tools, tokenize=False, enable_thinking=False)
    prompt = tok.apply_chat_template(messages[:-1], add_generation_prompt=True, **kw)
    full = tok.apply_chat_template(messages, **kw)
    if full.startswith(prompt):
        return prompt, full[len(prompt):]
    # the template may render the last assistant turn differently from the generation prompt (empty think block)
    mark = "<|im_start|>assistant\n"
    i = full.rfind(mark)
    if i < 0:
        return None
    target = full[i + len(mark):]
    if prompt.endswith("</think>\n\n") and target.startswith("<think>"):
        j = target.find("</think>")
        target = target[j + len("</think>"):].lstrip("\n")
    return prompt, target


def load_rows(data: Path, split: str):
    p = data / f"{split}.jsonl"
    return [json.loads(ln) for ln in p.read_text().splitlines() if ln.strip()] if p.exists() else []


def encode(tok, rows, max_len):
    out, dropped = [], 0
    for r in rows:
        rt = render(tok, r["messages"], r.get("tools"))
        if rt is None:
            dropped += 1
            continue
        p_ids = tok(rt[0], add_special_tokens=False)["input_ids"]
        t_ids = tok(rt[1], add_special_tokens=False)["input_ids"]
        if not t_ids or len(p_ids) + len(t_ids) > max_len:
            dropped += 1
            continue
        out.append({"input_ids": p_ids + t_ids, "labels": [-100] * len(p_ids) + t_ids})
    return out, dropped


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", required=True)
    ap.add_argument("--base", default="Qwen/Qwen3.5-4B")
    ap.add_argument("--out", required=True)
    ap.add_argument("--epochs", type=float, default=2)
    ap.add_argument("--lr", type=float, default=1e-4)
    ap.add_argument("--rank", type=int, default=16)
    ap.add_argument("--accum", type=int, default=8)
    ap.add_argument("--max-len", type=int, default=12288)
    ap.add_argument("--seed", type=int, default=42)
    a = ap.parse_args()

    from peft import LoraConfig, get_peft_model
    from transformers import AutoConfig, AutoModelForCausalLM, AutoTokenizer
    try:
        from transformers import AutoModelForImageTextToText
    except ImportError:  # older transformers
        AutoModelForImageTextToText = None

    random.seed(a.seed)
    torch.manual_seed(a.seed)
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    tok = AutoTokenizer.from_pretrained(a.base)
    train, d1 = encode(tok, load_rows(Path(a.data), "train"), a.max_len)
    valid, d2 = encode(tok, load_rows(Path(a.data), "valid"), a.max_len)
    lens = sorted(len(x["input_ids"]) for x in train)
    print(f"train {len(train)} rows (dropped {d1}), valid {len(valid)} (dropped {d2}); "
          f"tokens median {lens[len(lens) // 2] if lens else 0} max {lens[-1] if lens else 0}", flush=True)
    if not train:
        raise SystemExit("no training rows")

    DEV = "cuda" if torch.cuda.is_available() else "cpu"  # cpu only for dry runs with a tiny model
    cfg = AutoConfig.from_pretrained(a.base)
    vl = hasattr(cfg, "vision_config") and AutoModelForImageTextToText is not None
    cls = AutoModelForImageTextToText if vl else AutoModelForCausalLM
    model = cls.from_pretrained(a.base, dtype=torch.bfloat16, device_map={"": DEV})
    model.config.use_cache = False
    skip = ("visual", "vision", "lm_head", "mtp", "embed")
    targets = [n for n, m in model.named_modules() if isinstance(m, nn.Linear) and not any(s in n for s in skip)]
    print(f"{cls.__name__}; LoRA r={a.rank} on {len(targets)} linear layers", flush=True)
    model = get_peft_model(model, LoraConfig(r=a.rank, lora_alpha=2 * a.rank, lora_dropout=0.0,
                                             target_modules=targets, task_type="CAUSAL_LM"))
    model.gradient_checkpointing_enable(gradient_checkpointing_kwargs={"use_reentrant": False})
    model.enable_input_require_grads()
    params = [p for p in model.parameters() if p.requires_grad]
    opt = torch.optim.AdamW(params, lr=a.lr, weight_decay=0.0)
    steps = math.ceil(len(train) * a.epochs / a.accum)
    sched = torch.optim.lr_scheduler.LambdaLR(
        opt, lambda s: min(1.0, (s + 1) / max(1, steps // 10)) * 0.5 * (1 + math.cos(math.pi * min(s, steps) / steps)))

    def loss_of(ex):
        ids = torch.tensor([ex["input_ids"]], device=DEV)
        # Targets are the last n tokens, so only their logits are needed: full-sequence fp32 logits
        # over a 248k vocab take ~5 GB at 5k tokens and run a 24 GB card out of memory.
        n = sum(1 for t in ex["labels"] if t != -100)
        logits = model(input_ids=ids, logits_to_keep=n + 1).logits[0, :-1].float()
        return torch.nn.functional.cross_entropy(logits, ids[0, -n:])

    def evaluate():
        if not valid:
            return None
        model.eval()
        with torch.no_grad():
            v = sum(loss_of(ex).item() for ex in valid) / len(valid)
        model.train()
        return round(v, 4)

    log = []
    print(f"{steps} optimizer steps; valid loss before {evaluate()}", flush=True)
    model.train()
    order, step, t0, acc = [], 0, time.time(), 0.0
    n_micro = math.ceil(len(train) * a.epochs)
    for i in range(n_micro):
        if not order:
            order = list(range(len(train)))
            random.shuffle(order)
        loss = loss_of(train[order.pop()]) / a.accum
        loss.backward()
        acc += loss.item()
        if (i + 1) % a.accum == 0 or i + 1 == n_micro:
            torch.nn.utils.clip_grad_norm_(params, 1.0)
            opt.step(); sched.step(); opt.zero_grad(set_to_none=True)
            step += 1
            rec = {"step": step, "loss": round(acc, 4), "lr": sched.get_last_lr()[0], "s": round(time.time() - t0)}
            if step % 10 == 0 or step == steps:
                rec["valid"] = evaluate()
            log.append(rec)
            print(json.dumps(rec), flush=True)
            acc = 0.0
    (out / "train_log.jsonl").write_text("".join(json.dumps(r) + "\n" for r in log))
    model.save_pretrained(out / "adapter")
    merged = model.merge_and_unload()
    merged.save_pretrained(out / "merged", safe_serialization=True)
    tok.save_pretrained(out / "merged")
    try:  # processor files (preprocessor, chat template) so vLLM loads the merged checkpoint like the base
        from huggingface_hub import snapshot_download
        snap = Path(snapshot_download(a.base, allow_patterns=["*.json", "*.jinja", "*.txt"]))
        for f in snap.iterdir():
            if f.is_file() and not f.name.endswith(".index.json") and not (out / "merged" / f.name).exists():
                (out / "merged" / f.name).write_bytes(f.read_bytes())
    except Exception as e:  # noqa: BLE001
        print(f"processor files not copied: {e}", flush=True)
    print(f"saved adapter and merged model to {out} in {round(time.time() - t0)} s", flush=True)


if __name__ == "__main__":
    main()
