# Contributing to XWK

Thanks for your interest! XWK is an Xbox 360 emulator focused on Kinect games, based on
[Xenia Canary](https://github.com/xenia-canary/xenia-canary). Contributions of any size are
welcome: bug reports, testing with your own games and sensor, documentation and code.

## Where to ask what

- **Bugs and feature requests:** open an issue in this repository using the templates.
- **General emulation problems** that also happen in Xenia Canary without any Kinect code
  involved (CPU, GPU, audio, file system) are usually better reported to Xenia Canary. Please
  do **not** send XWK questions to the Xenia Canary issue tracker or Discord: they do not
  support this fork.
- The issue tracker is not a place to share, request or discuss game files. Illegal activity
  (for example downloading games) is not welcome and leads to a ban.

## Information sourcing

All information in XWK must come from:

- reverse engineering of games, hardware and tools that you legally own;
- public documentation (for example the Kinect for Windows SDK documentation, conference
  talks, Microsoft's public developer material);
- public code from other open-source projects with a compatible license.

Do **not** use leaked Microsoft SDKs (XDKs) or code, headers or information taken from them.
Contributions that do will be removed and the author banned.

**Never commit game content**: disc images, executables (`.xex`), extracted assets, memory
dumps, captures or byte sequences copied from a game. When XWK needs to recognize code inside a
game (see `src/xenia/kernel/kinect/nui_signatures.cc`), store only hashes, never the bytes.

## Code

- Follow [docs/style_guide.md](../docs/style_guide.md) and run `xb format` before committing.
- Everything in the repository is written in English: code, comments, docs, commit messages.
- New files start with the XWK header used in `src/xenia/kernel/kinect/`. Keep the original
  copyright header in files inherited from Xenia Canary.
- Where code depends on how the console or a game behaves, leave a comment saying how that was
  found out (call arguments and results, logs, the game's title ID), and whether it is
  verified or an approximation. Refer to games by their hexadecimal title ID in code.
- Prefer behavior expressed in terms of the console or NUI interfaces over game-specific
  hacks. If a title-specific workaround is unavoidable, explain why next to it.

## Commits and pull requests

- Use [Conventional Commits](https://www.conventionalcommits.org/) messages, for example
  `feat(kinect): ...`, `fix(hid): ...`, `docs: ...`.
- Each commit should build and run on its own. Small pull requests with a clear purpose are
  easier to review.
- Describe what you tested and how: game (title ID), real Kinect or emulated player
  (`--kinect=...`), controller, and what you saw.

## Third-party code

New dependencies must have a license compatible with BSD 3-Clause and must be listed in
[THIRD_PARTY.md](../THIRD_PARTY.md). GPL code is not accepted in the emulator itself; LGPL code
is discouraged because it complicates building and distribution.

## License

XWK is licensed under the [BSD 3-Clause license](../LICENSE), like Xenia Canary. By sending a
pull request you agree that your contribution is released under that license. Code under
`third_party/` keeps its own license.
