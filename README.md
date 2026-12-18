<h1 align="center">XWK — Xbox 360 emulator for Kinect games</h1>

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

> **Status:** early development. Not affiliated with or endorsed by the Xenia project or
> Microsoft. Xbox, Xbox 360 and Kinect are trademarks of Microsoft.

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
.\build\bin\Windows\Release\xenia_canary.exe "path\to\game.iso"
```

The executable keeps Xenia Canary's name (`xenia_canary.exe`) for now, so the inherited build
scripts keep working.

Kinect options are described in [docs/kinect.md](docs/kinect.md). Other XWK options:

| Option | Meaning |
|---|---|
| `--create_profile=<gamertag>` | If no profile exists, create one and sign it in (no dialog). |
| `--press="50:a,58:right"` | Debug: a virtual controller presses buttons at the given seconds (unattended tests). |

## Tested games

With the emulated Kinect (`--kinect=idle`) and a controller (the default, `--kinect=auto`,
uses a connected Kinect 360 instead):

| Game | Title ID | NUI entry points found | Status |
|---|---|---|---|
| Just Dance 2014 | 555308C1 | 10/10 | Menus and songs playable; the emulated player joins the song |
| Just Dance 2018 | 555308D7 | 10/10 | Menus and songs playable; the emulated player joins the song |
| Just Dance 2019 | 555308D9 | 10/10 | Menus and songs playable; the emulated player joins the song |

In Just Dance 2018 and 2019, press START and a direction first: the menus switch from the
Kinect cursor to the controller.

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
