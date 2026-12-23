# Releases

Releases are created by hand only, with the **Create release** workflow
(`.github/workflows/Create_release.yml`). No push, pull request, tag or schedule starts it.

1. Write the notes in `docs/releases/v<version>.md`: this file is the description of the release.
   Describe what the build of the release has, not what only local builds have.
2. Push it to `main`, with everything that goes in the release.
3. In the **Actions** tab, open **Create release**, choose **Run workflow** and type the version
   without the `v`. Or:

   ```powershell
   gh workflow run Create_release.yml -f version=0.1.0
   ```

The workflow stops before building if the notes are missing or if the version already exists. Then it
builds XWK for Windows from `main`, creates the tag `v<version>` and publishes the release with
`xwk_v<version>_windows_x64.7z`: `xwk.exe`, `LICENSE`, `THIRD_PARTY.md` and
`THIRD_PARTY_LICENSES.txt` (see `tools/licenses/collect.py`).
