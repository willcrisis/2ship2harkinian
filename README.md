[comment]: <> (Todo: Make Light Mode Image)
[comment]: <> (Todo: Make Dark Mode Image)

# 2 Ship 2 Harkinian

> **This is an unofficial fork with a Modern Controls mod.** It is not affiliated with or endorsed by HarbourMasters.
> For the official port, go to [HarbourMasters/2ship2harkinian](https://github.com/HarbourMasters/2ship2harkinian).
>
> **Modern Controls** is this fork's only control scheme: a modern controller layout inspired by recent Zelda
> remakes: one ready item on ZR chosen from an item row (hold R), a mask row on D-pad Up, the ocarina
> on D-pad Left, the Lens of Truth on D-pad Down, Tatl on D-pad Right, and button icons that match an Xbox,
> PlayStation or Switch controller. While you aim an item on ZR, the left stick moves Link and the right stick aims.
> The layout follows the kind of controller you connect. For the N64 controls, use
> the official port. The code lives in `mm/2s2h/Enhancements/Controls/`.
>
> **Download:** [latest release](https://github.com/willcrisis/2ship2harkinian/releases) (Windows, macOS, Linux).
>
> This mod was written with AI assistance (Claude), designed and play-tested by a person. The button icons are
> drawn by a script, `tools/make_modern_controls_icons.py`. Build it as described below; you need your own copy of
> the game.

## Discord

Official Discord: https://discord.com/invite/sxrPyuh697

If you're having any trouble after reading through this `README`, feel free ask for help in the 2 Ship 2 Harkinian Support text channels. Please keep in mind that we do not condone piracy.

# Quick Start

2Ship does not include any copyrighted assets.  You are required to provide a supported copy of the game.

### 1. Verify your ROM dump
You can verify you have dumped a supported copy of the game by using the compatibility checker at https://2ship.equipment/. If you'd prefer to manually validate your ROM dump, you can cross-reference its `sha1` hash with the hashes [here](docs/supportedHashes.json).

### 2. Download 2 Ship 2 Harkinian with Modern Controls from [Releases](https://github.com/willcrisis/2ship2harkinian/releases)

### 3. Launch the Game!
#### Windows
* Extract the zip into a folder of its own
* Launch `2ship.exe`

#### Linux
* Place your supported copy of the game in the same folder as the appimage.
* Execute the `.appimage` you downloaded. You may have to `chmod +x` it via terminal first. You can rename it.

#### macOS
* Run `2ship.app`.
* When prompted, select your supported copy of the game.

### 4. Updates
When the game starts, it asks GitHub whether this fork has a newer release and shows a small notice if so. To install it, open the menu and go to `Settings > General`: on Windows and Linux the game replaces itself and restarts, on macOS it opens the downloaded disk image. The previous version stays next to the new one (`<name>.appimage.old` on Linux, `update/old` on Windows). Saves, settings, mods and your copy of the game are not touched. You can turn the check at start off in the same place.

### 5. Play!

Congratulations, you are now sailing with 2 Ship 2 Harkinian! Have fun!

# Configuration

### Default keyboard configuration
| N64 | A | B | Z | Start | Analog stick | C buttons | D-Pad |
| - | - | - | - | - | - | - | - |
| Keyboard | X | C | Z | Space | WASD | Arrow keys | TFGH |

### Other shortcuts
| Keys | Action |
| - | - |
| F1 | Toggle menubar |
| Start + Select (controller) | Open or close the menu |
| D-pad, L / R, confirm, cancel (controller) | In the menu: move, change tab, select, go back or close |
| F11 | Fullscreen |
| Tab | Toggle Alternate assets |
| Ctrl+R | Reset |

### Graphics Backends
Currently, there are three rendering APIs supported: DirectX 11 (Windows), OpenGL (all platforms), and Metal (macOS). You can change which API to use in the `Settings` menu of the menubar, which requires a restart.

If you're having an issue with crashing, you can also change the API manually in the `2ship2harkinian.json` file by finding the `"Backend": {` section and updating the backend ID and name. Be sure to use one of the valid values:

- `0` = DirectX 11 (default on Windows)
- `1` = OpenGL
- `2` = Metal (default on macOS)

# Custom Assets

Custom assets are packed in `.o2r` or `.otr` files. To use custom assets, place them in the `mods` folder.

If you're interested in creating and/or packing your own custom asset `.o2r`/`.otr` files, check out the following tools:
* [**retro - OTR and O2R generator**](https://github.com/HarbourMasters/retro/releases/latest)
* [**fast64 - Blender plugin**](https://github.com/HarbourMasters/fast64)

# Development

If you want to manually compile 2S2H, please consult the [building instructions](docs/BUILDING.md).

# Nightly Builds
If you want to playtest a continuous integration build, you can find them at the links below. Keep in mind that these are for playtesting only, and you will likely encounter bugs and possibly crashes. 

* [Windows](https://nightly.link/2ship2harkinian/2ship2harkinian/workflows/main/develop/2ship-windows.zip)
* [Linux](https://nightly.link/2ship2harkinian/2ship2harkinian/workflows/main/develop/2ship-linux.zip)
* [Mac](https://nightly.link/2ship2harkinian/2ship2harkinian/workflows/main/develop/2ship-mac.zip)

<a href="https://github.com/Kenix3/libultraship/">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="./docs/poweredbylus.darkmode.png">
    <img alt="Powered by libultraship" src="./docs/poweredbylus.lightmode.png">
  </picture>
</a>

