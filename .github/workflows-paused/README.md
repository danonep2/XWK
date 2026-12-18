# Paused workflows

These GitHub Actions workflows were inherited from Xenia Canary. They are paused:
GitHub only runs workflows from `.github/workflows/`, so nothing in this folder runs.

To enable one again, move it back to `.github/workflows/` after adapting it to XWK
(build dependencies such as the Vulkan SDK, release targets and secrets).

Already enabled: `Windows_x86.yml` (in `.github/workflows/`), manual runs only.
