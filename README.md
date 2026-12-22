<p align="center"><img src="https://randomsource.dnp2.com/danonep2/xwk" alt="XWK — Xbox 360 emulator for Kinect games"></p>

# XWK

XWK is an experimental Xbox 360 emulator focused on **Kinect games**. It is a fork of
[Xenia Canary](https://github.com/xenia-canary/xenia-canary), which already runs a large part
of the Xbox 360 library. XWK adds the piece those games are missing: a Kinect sensor.

- **Real Kinect:** a Kinect 360 (model 1414/1473) on USB, read with
  [libfreenect](https://github.com/OpenKinect/libfreenect). The player's skeleton is estimated
  on the PC (a pose model on the color image plus the sensor depth) and handed to the game.
- **Emulated Kinect:** a virtual player standing in front of the sensor, so Kinect-only screens
  can be passed with a regular controller.
- **Controllers:** everything Xenia Canary supports (XInput, SDL gamepads, keyboard), for the
  menus and modes that need them.

> **Status:** early development. Not affiliated with or endorsed by the Xenia project,
> Microsoft or any game publisher. Xbox, Xbox 360 and Kinect are trademarks of Microsoft.

## How it works

Xbox 360 Kinect games link Microsoft's NUI library into their own executable; the console
system software only exposes a thin device layer. XWK recognizes the NUI library inside each
game when it loads and replaces its entry points (skeleton frames, image streams, identity)
with host code fed by the sensor or by the emulated player. Everything else (CPU, GPU, audio,
file system) is Xenia Canary.

## Requirements

- Windows 10 or later, 64-bit, with a GPU that supports Direct3D 12 or Vulkan.
- **Your own copy of the games** (disc image `.iso` or extracted folder). XWK does not include
  or download any game content.
- For a real sensor: a Kinect 360 with its USB/power adapter (or an Xbox 360 S/E Kinect
  port adapter), using the Windows **WinUSB** driver for the camera device.

### Building from source

- Visual Studio 2022 (or the Build Tools with the "Desktop development with C++" workload)
  and a Windows 11 SDK.
- CMake 3.10 or later and Python 3.6 or later (64-bit, on `PATH`).
- Git.

```powershell
git clone --recurse-submodules https://github.com/danonep2/XWK.git XWK
cd XWK
.\xb.bat setup
.\xb.bat build --config=release
```

More details on the build script are in [docs/building.md](docs/building.md) (inherited from
Xenia Canary).

## Running

```powershell
.\build\bin\Windows\Release\xwk.exe "path\to\game.iso"
```

**Choose games folder** in the main window lists the games of a folder and its subfolders: `.iso`
and `.zar` files, and folders with a `default.xex`. Their names and images are read from the
files. The games you played that are somewhere else are listed below them. **Settings** has every option in categories, with a
search, and says which ones need a restart or the next game. While a game runs, move the mouse
to show the bars with **Stop game**, **Screenshot** and **Settings**. Options can also be passed
on the command line (`--name=value`), which wins over the saved settings.

Settings are stored in `xwk.config.toml`. In portable mode (a
`portable.txt` file next to the executable, as in a build folder) settings, profiles and saves
stay next to the executable; otherwise they go to `Documents\XWK`. Discord rich presence is off
by default.

The interface is in English and Brazilian Portuguese (**Settings > General > Interface
language**). Adding a language takes one file: see [docs/languages.md](docs/languages.md).

Kinect options are described in [docs/kinect.md](docs/kinect.md). Other XWK options:

| Option | Meaning |
|---|---|
| `--create_profile=<gamertag>` | If no profile exists, create one and sign it in (no dialog). |
| `--press="50:a,58:right"` | Debug: a virtual controller presses buttons at the given seconds (unattended tests). |

## Tested games

The games tested so far and how far they get are listed in
[docs/compatibility](docs/compatibility/README.md).

## Contributing

Contributions are welcome: bug reports, tests with your own games and sensor, documentation and
code. Read [CONTRIBUTING.md](.github/CONTRIBUTING.md) first. Please report XWK problems here,
not to the Xenia Canary project.

## License

XWK is open source under the [BSD 3-Clause license](LICENSE), the same license as Xenia
Canary. The license keeps Xenia Canary's copyright notice (Ben Vanik, 2015) next to the XWK
contributors' own; files inherited from Xenia Canary keep their original headers. Third-party
components and their licenses are listed in [THIRD_PARTY.md](THIRD_PARTY.md).

## Disclaimer

This project is for research and to keep Kinect games playable on hardware you own. It is not
meant to enable piracy: dump your own discs. Discussion of illegal activity is not welcome.

Game titles are mentioned only to say which games were tested. They are trademarks of their
respective owners (for example, Just Dance is a trademark of Ubisoft Entertainment), who are
not affiliated with XWK and do not endorse it.
