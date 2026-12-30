// What the model costs us, so a day has a ceiling.

/** What a call costs, in Cloudflare's neurons. PRICES: neurons for a million tokens in, in again (cached), out. */
export function neurons(usage, prices) {
  const [fresh, cached, out] = prices.split(",").map(Number);
  const again = usage.prompt_tokens_details?.cached_tokens || 0;
  return Math.ceil(((usage.prompt_tokens - again) * fresh + again * cached + usage.completion_tokens * out) / 1e6);
}

/** Pass a stream on and hand over the token count it ends with. A visitor who leaves early leaves no count. */
export function counted(stream, tell) {
  const decoder = new TextDecoder();
  let tail = "";
  return stream.pipeThrough(new TransformStream({
    transform(piece, out) { tail = (tail + decoder.decode(piece, { stream: true })).slice(-4000); out.enqueue(piece); },
    async flush() {
      const last = tail.split("\n").filter((l) => /"usage":\s*\{/.test(l)).at(-1);
      try { await tell(JSON.parse(last.replace(/^data: /, "")).usage); } catch { /* the most it can cost stays booked */ }
    },
  }));
}
