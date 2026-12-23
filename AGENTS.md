# Agent instructions: XWK

Read this whole file before touching the project, then read `HISTORICO.md` (local only, see
below): it is the source of truth for what has been done, found and decided.

## Goal

**XWK** is an Xbox 360 emulator focused on **Kinect games**, built as a fork of
[Xenia Canary](https://github.com/xenia-canary/xenia-canary) (BSD 3-Clause). Regular Xbox 360
games are already well served by existing emulators; XWK adds what they lack: a Kinect 360
sensor (or an emulated one) feeding the games, plus regular controllers for the parts of the
games that need them.

- Kinect games link Microsoft's NUI library statically into their executable. XWK finds that
  library in each game and replaces its entry points (skeleton frames, image streams,
  identity) with host code.
- Skeletons come from a Kinect 360 on USB (libfreenect) with our own pose tracking (RTMPose on
  ONNX Runtime plus depth), or from an emulated player.
- First test targets: Just Dance 2014, 2018 and 2019 (USA).

Prior work: the maintainer's local static-recompilation port of Just Dance 2014 (not public;
its project log documents the NUI findings for that game). Where it is available on the
machine, reuse its code where it fits; do not change that project from here.

## Mandatory rules

1. **Keep `HISTORICO.md` up to date.** It is a local file: it is **not** committed and is
   **not** listed in `.gitignore` (it is excluded through `.git/info/exclude`). After any
   exploration, test, install or decision, append an entry **at the end**: date, Done,
   Found, Decided, Pending. Never delete or rewrite old entries; corrections are new entries.
2. **Separate fact from assumption.** Mark what was *observed*, *inferred* or is a
   *hypothesis*, and cite the evidence (file, address, command, log).
3. **Game content never leaves the machine.** ISOs, `.zip`, `default.xex`, extracted assets,
   game memory dumps and captures do not go into Git, to the internet or to any external
   service. Users bring their own games.
4. **Everything in the repository is in English**: code, comments, README, commit messages,
   docs. Talk to the user in Brazilian Portuguese. The exception is `assets/languages/`, the
   translations of the interface: new texts of the interface use `Tr`, see `docs/languages.md`.
5. **Commit each finished step** with a Conventional Commits message (`feat:`, `fix:`,
   `docs:`, `chore:` ...), after checking `git status` that no game content or large files
   are staged. Then push `main` to `origin` (the private GitHub repository `danonep2/XWK`); the user asked for every commit to be pushed. Never push to `upstream`.
6. **Keep the Xenia license and notices.** Keep the copyright headers of inherited files and
   the `LICENSE` file. Do not use the Xenia name to promote XWK ("based on Xenia Canary" as
   credit is fine). New third-party code must have a compatible license; record it in
   `THIRD_PARTY.md`.
7. **Do not change Windows security.** Memory Integrity (HVCI), Defender, UAC, drivers and
   system settings change only on the user's explicit request. HVCI stays on.
8. Before installing software, say what, from where and how big. Use official sources and
   check hashes or signatures when available.
9. **Do not use code or headers from leaked Microsoft SDKs.** Knowledge comes from reverse
   engineering of the user's own games and from public documentation (Kinect for Windows SDK).

## Layout

| Path | Content |
|---|---|
| `src/xwk/...` | Sources from Xenia Canary, with the names of XWK (see `tools/upstream/merge.py`) |
| `src/xwk/kernel/kinect/`, `src/xwk/kinect_real/` | XWK: Kinect support (NUI replacement, sensor, pose tracking) |
| `README.md`, `THIRD_PARTY.md` | User-facing docs (English) |
| `HISTORICO.md` | Local project log (not in Git) |
| `deps/` | Local binary dependencies (ignored) |
| `work/` | Game files, logs, captures (ignored, never committed) |

The `upstream` remote points to Xenia Canary. Its folders, files and identifiers
have other names here (`src/xenia`, `xenia-app`, `XENIA_*`), so never merge it directly: run
`git fetch upstream`, then `python tools/upstream/merge.py`, and solve the conflicts that are left.

## Known pitfalls

- **MSIX container:** agents running inside the Claude app see `AppData\Roaming` redirected.
  Prefer folders outside `AppData`.
- **Kinect:** the camera uses the **WinUSB** driver. Do not reinstall or "repair" the Kinect
  SDK: it brings back `kinectcamera.sys`, which HVCI blocks.
