export async function openScene(command, layouts) {
  const { width, height } = JSON.parse(await command("cmd:get_canvas_size"));
  const rows = height - 1;
  const scene = layouts.find(s => s.width <= width && s.height <= rows);
  if (!scene) return null;
  const dx = Math.floor((width - scene.width) / 2);
  const dy = Math.floor((rows - scene.height) / 2);
  for (const win of scene.windows) {
    const fields = { ...win, x: win.x + dx, y: win.y + dy };
    const args = Object.entries(fields).map(([k, v]) => k + "=" + encodeURIComponent(v));
    const reply = await command("cmd:open_primer " + args.join(" "));
    if (reply !== "ok") throw new Error(`${scene.name} / ${win.path}: ${reply}`);
  }
  return scene.name;
}
