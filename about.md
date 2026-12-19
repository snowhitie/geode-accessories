# Accessories

**Accessories** is a Geometry Dash mod for importing and customizing visual accessories for player icons. This build targets **Geometry Dash 2.2091** and **Geode 6.1.0** and is prepared for **RGEODE (Rick GDPS)**.

## Features

- Import accessory **.zip** archives in-game with **+ ADD**.
- Export the selected accessory as a **.zip** archive with **ZIP**.
- Organize accessories into folders and separate parts.
- Enable or disable folders and individual parts.
- Adjust position, scale and rotation for each part.
- Place parts in front of or behind the player icon.
- Preview Player 1 and Player 2. Player 2 uses the same placement and swaps the two player colors.
- Use **Lock Rotation** to keep a part upright while it follows the player.
- Save settings separately for each game mode and accessory part.

## Quick start

1. Open the Accessories menu from the icon garage.
2. Press **+ ADD** and choose a ZIP archive containing accessory PNG files.
3. Select the imported folder and the part you want to edit.
4. Press **EDIT**.
5. Adjust X, Y, Scale and Rotation.
6. Choose **Front** or **Back**.
7. Enable **Lock Rotation** if the part should remain upright on screen.

## Creating an accessory

An accessory can contain one part or several separately editable parts. The common texture layer names are:

```text
p1.png
p2.png
line.png
glow.png
selfcolor.png
```

A simple one-part accessory can use this structure:

```text
MyAccessory/
├── p1.png
├── p2.png
├── line.png
├── glow.png
└── selfcolor.png
```

You do not need to include every layer. Add only the PNG layers your accessory uses.

For a multi-part accessory, create a subfolder for each independently editable part:

```text
MyAccessory/
├── Crown/
│   ├── p1.png
│   └── p2.png
├── Glasses/
│   ├── p1.png
│   └── p2.png
└── Wings/
    ├── p1.png
    └── p2.png
```

Each part can have its own position, scale, rotation, Front/Back setting and Lock Rotation setting. The selected folder must contain at least one PNG file somewhere inside it.

## Editing controls

| Control | Action |
|---|---|
| X | Move horizontally (1 unit per step) |
| Y | Move vertically (1 unit per step) |
| Scale | Change size (0.1 per step) |
| Rotation | Change angle (5° per step) |
| Front / Back | Change draw order |
| Lock Rotation | Keep the part upright while following the player |
| Reset | Restore the part's default settings |

## Accessory library

Ready-made accessories are available in the [AccessoriesLibrary](https://github.com/snowhitie/AccessoriesLibrary) repository. Download an accessory ZIP archive and import it with **+ ADD**. To share an accessory you already have, select it in the folder list and press **ZIP** to export it.

## Support

For help, bug reports or questions about creating accessories, contact the developer on Discord:

**@snowhitie.**

When reporting a problem, include your Geometry Dash version, Geode version, platform and steps to reproduce it.
