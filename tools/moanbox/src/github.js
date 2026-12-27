// Is this really our own GitHub job? It shows a token that GitHub signed for it; there is no password to keep or lose.
const ISSUER = "https://token.actions.githubusercontent.com";
const bytes = (s) => Uint8Array.from(atob(s.replace(/-/g, "+").replace(/_/g, "/")), (c) => c.charCodeAt(0));

export async function fromOurJob(req, env) {
  try {
    const [h, p, s] = (req.headers.get("authorization") ?? "").replace(/^Bearer /, "").split(".");
    const head = JSON.parse(new TextDecoder().decode(bytes(h))), c = JSON.parse(new TextDecoder().decode(bytes(p)));
    const now = Date.now() / 1000;
    if (head.alg !== "RS256" || c.iss !== ISSUER || c.aud !== env.SITE || !(c.exp > now) || !(c.nbf <= now + 60)) return false;
    if (c.repository !== env.REPO || c.ref !== "refs/heads/main" || c.workflow_ref !== env.REPO + "/.github/workflows/moan-box.yml@refs/heads/main") return false;
    const { keys } = env.TEST_KEYS ? JSON.parse(env.TEST_KEYS) : await (await fetch(ISSUER + "/.well-known/jwks", { cf: { cacheTtl: 3600 } })).json();
    const jwk = keys.find((k) => k.kid === head.kid);
    if (!jwk) return false;
    const key = await crypto.subtle.importKey("jwk", { kty: jwk.kty, n: jwk.n, e: jwk.e }, { name: "RSASSA-PKCS1-v1_5", hash: "SHA-256" }, false, ["verify"]);
    return await crypto.subtle.verify("RSASSA-PKCS1-v1_5", key, bytes(s), new TextEncoder().encode(h + "." + p));
  } catch { return false; }
}
