# Ripe Run

*A pirate who can't swim, five islands and a 90-second tide.*

A third-person island-hopping platformer game made in **Unreal Engine 5.8** with gameplay written entirely in C++.

![Crossing the rope bridge](media/shot1.jpg)

## About

You're a pirate who can't swim, racing the tide across five islands to dig up a buried chest. The fruit on the trees gives you short powers. Spring fruit bounces, wing fruit glides, frost fruit freezes a strip of ice over the water and iron fruit smashes the barricade. Ripeness sets the strength: green is weak, ripe is full power and overripe backfires. Fruit keeps ripening in your basket, faster next to ripe neighbours, so when you eat it matters as much as what you eat.

**Goal:** Reach the last island and dig up the chest before the tide comes in (90 seconds). Three falls into the sea and you lose.

![Gameplay](media/gameplay.gif)

**[Watch the full gameplay video (MP4, with sound)](media/gameplay.mp4)**

## Controls

| Key | Action |
|---|---|
| W A S D | Move |
| Space | Jump |
| E | Pick fruit |
| F | Eat |
| Q | Toss |
| 1-4 / mouse wheel | Choose a basket slot |
| R | Restart |
| Esc | Menu |

## Highlights

- Four fruit powers, each with a weak, full and backfiring version
- A 4-slot basket where fruit keeps ripening, faster beside ripe neighbours
- Tossed fruit draws diving gulls
- Five islands against a rising tide

## Screenshots

| | |
|---|---|
| ![Dig up the treasure](media/shot2.jpg)<br>Dig up the treasure | ![Hopping the barrels](media/shot3.jpg)<br>Hopping the barrels |
| ![A frost-fruit ice path over the sea](media/shot4.jpg)<br>A frost-fruit ice path over the sea | ![Riding the blowhole up to the spring tree](media/shot5.jpg)<br>Riding the blowhole up to the spring tree |
| ![Digging up the chest](media/shot6.jpg)<br>Digging up the chest |  |

## Play it

1. Install **Unreal Engine 5.8** (Epic Games Launcher) and **Visual Studio 2022** with the *Game development with C++* workload.
2. Download `RipeRun-UE5.8-project.zip` from the [Releases](../../releases) page and unzip it.
3. Double-click `RipeRun.uproject` and say **Yes** when it asks to build the modules.
4. Press **Play** in the editor, or right-click the `.uproject` and choose *Launch game*.

This repository holds the source and config. The levels, art and audio (`Content/`) are only in the release zip, because they are too large for git.

## Project layout

| Folder | What's in it |
|---|---|
| `Source/RipeRun/` | all gameplay code (C++) |
| `Config/` | engine, input and game settings, including tuning values |
| `media/` | screenshots for this page |

## Credits and licence

Third-party assets (all free to use and redistribute) are listed with their authors and licences in [CREDITS.md](CREDITS.md). The licence and notice files that came with them are in [licenses/](licenses/) and in the release zip.
The code and original content are **all rights reserved**: see [LICENSE](LICENSE).
