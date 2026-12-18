# Tested games

This page lists the games that have been tested with XWK and how far they get. It only
describes compatibility: XWK does not include, download or link to any game content. You need
your own copy of each game.

## How the games were tested

Windows 10/11, with a real Kinect 360 (`--kinect=auto`, the default, or `--kinect=real`) and
with the emulated player (`--kinect=idle`) plus a controller. See
[docs/kinect.md](../kinect.md) for the Kinect options.

"NUI entry points found" is how many functions of the Kinect NUI library XWK recognized
inside the game's executable (see [How it works](../../README.md#how-it-works)). The title ID
is shown in the emulator window title.

## List

| Game | Publisher | Title ID | NUI entry points found | Kinect | Status |
|---|---|---|---|---|---|
| Just Dance 2014 | Ubisoft | 555308C1 | 10/10 | Real, emulated | Menus and songs playable with a real Kinect 360; the emulated player also joins the song |
| Just Dance 2018 | Ubisoft | 555308D7 | 10/10 | Real, emulated | Menus and songs playable with a real Kinect 360; the emulated player also joins the song |
| Just Dance 2019 | Ubisoft | 555308D9 | 10/10 | Real, emulated | Menus and songs playable with a real Kinect 360; the emulated player also joins the song |

### Notes

- **555308D7, 555308D9:** press START and a direction first: the menus switch from the Kinect
  cursor to the controller.

## Adding a game

Follow the rules in [CONTRIBUTING.md](../../.github/CONTRIBUTING.md#compatibility-list). In
short: test with your own copy, describe only what you observed, name the publisher and add its
trademark below if it is not there yet, and never add images, logos, audio, video or other game
content.

## Trademarks

Game titles are mentioned only to identify which games were tested. They are trademarks of
their respective owners, who are not affiliated with XWK and do not endorse it.

- Just Dance is a trademark of Ubisoft Entertainment.
- Xbox, Xbox 360 and Kinect are trademarks of the Microsoft group of companies.
