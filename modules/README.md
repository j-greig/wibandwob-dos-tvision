# WibWobDOS Modules

## Directory layout

```
modules/              ← public modules (tracked in this repo)
modules-private/      ← your private modules (a clone of your own private repo; ignored by git)
```

## Public modules

Add modules directly under `modules/`. They're tracked in the main repo and
visible to everyone.

## Private modules

`modules-private/` is ignored by this repo (`.gitignore`). Clone your own private repo there, or symlink a clone
that lives elsewhere. It is not a submodule: `.gitmodules` is public and would name the private repo.

```bash
git clone https://github.com/YOU/your-private-modules.git modules-private
# or: ln -s ~/Repos/your-private-modules modules-private
```

Use it for art, primers, prompts, client work or a whole app that must stay out of the public repo. The app
builds and runs without it.

- Commit and push inside `modules-private/`. `git status` in this repo does not show changes made there.
- A private app with its own `CMakeLists.txt` builds from this repo's root, so it can link `vendor/tvision`:
  `cmake -B build-<name> -S modules-private/<name>`.
- With several worktrees of this repo, mount `modules-private` in each worktree that needs it.
