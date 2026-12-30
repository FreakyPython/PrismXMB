# PrismXMB

Recolor your PSP's home menu (the XMB) live, from inside the XMB.

Hold **L + R** for half a second and a paint menu opens. Everything changes while you watch.

![Themes](images/themes.png)

| The paint menu | Game pictures keep their real colors |
|---|---|
| ![Menu](images/menu.png) | ![Games](images/games.png) |

## What it can do

- **18 themes:** Ocean, Midnight, Neon, Forest, Sunset, Gold, Candy, Hacker, Ice, Blood, Aurora, Sakura, Reef, Storm, Swamp, Love, Space, Disco
- **Surprise me:** press Triangle on the Theme row for a random look
- **Colors** for the sky (top, middle, bottom), waves, text and icons
- **Sky shapes:** down, across, diagonal, glow
- **Sky motion:** still, flow, breathe, color drift
- **Effects:** stars, snow, rain, bubbles, fireflies, hearts, petals, comets, code rain
- **Wave** height and speed
- **Rainbow** mode for text, icons, waves or everything
- **Rename** things in the menu, like Game to My Games

It only changes things in memory. No system files are touched, so without the plugin the XMB is exactly as it was.

## Buttons

| Button | What it does |
|---|---|
| L + R (hold) | open the paint menu |
| Up / Down | choose a row |
| Left / Right | change it |
| L / R | on a color: darker / lighter |
| Square | on a color: pale or strong |
| Triangle | on Theme: surprise me. On a color: back to original |
| Circle, X or START | save and close |

## Install

You need firmware **6.61**. If the plugin finds menu code it doesn't know, it does nothing. The ready-made files are in the [`install`](install) folder.

### PS Vita (Adrenaline)

1. Copy `install/vita-adrenaline/seplugins` into `ux0:pspemu/`.
   If you already have a `seplugins` folder, copy only `prismxmb.prx` and add this line to your `plugins.txt` (or `EPIplugins.txt` if you have one):

       xmb, ms0:/seplugins/prismxmb.prx, on

   Adrenaline 7 and older use `vsh.txt` with this line: `ms0:/seplugins/prismxmb.prx 1`
2. Close Adrenaline fully and open it again.

**To undo it:** delete `prismxmb.prx` with VitaShell, or hold R while opening Adrenaline and turn it off under Plugins.

### PSP (ARK-4)

1. Copy `prismxmb.prx` to `ms0:/SEPLUGINS/`.
2. Add this line to `ms0:/SEPLUGINS/PLUGINS.TXT`, then restart:

       vsh, ms0:/SEPLUGINS/prismxmb.prx, on

**To undo it:** hold START while turning the PSP on to skip plugins, then delete the file.

### PPSSPP (2.0 or newer)

1. Install the 6.61 firmware in PPSSPP's settings (PSP firmware) if you haven't yet.
2. Copy `install/ppsspp/PSP` into your PPSSPP memory stick folder.
3. Launch the XMB.

## Settings file

Your look is saved in `ms0:/PSP/prismxmb.txt`, a normal text file. To rename things in the XMB, add up to 12 lines like these and restart the XMB:

    rename = Game > My Games
    rename = Saved Data Utility > Save files

## Build it yourself

You need the [PSPSDK](https://pspdev.github.io).

    make

That makes `prismxmb.prx`. To add your own theme, copy a line in the `themes[]` list near the top of `main.c` and change the name and colors.

| File | What it is |
|---|---|
| `main.c` | the plugin |
| `font.h` | the letters in the paint menu, made from DejaVu Sans Bold |
| `stub.S` | the list of Sony menu functions we use |
| `exports.exp`, `Makefile` | how to build it |
| `plugin.ini` | tells PPSSPP about the plugin |

## How it works

The XMB draws everything with a Sony library called `scePaf`. When the XMB starts, the plugin finds a few of its functions in memory and makes them call our code first. When the XMB picks a color for text, for example, we swap in ours. This is called *hooking*. If anything in memory doesn't look as expected, the plugin leaves the XMB alone.

## Tested on

| Where | Result |
|---|---|
| Real 6.61 XMB in PPSSPP 2.0 on Linux | works |
| PPSSPP on Windows | the first version works, this one is not tested yet |
| PS Vita with Adrenaline | not tested yet |
| Real PSP | not tested yet |

## Known limits

- With a wallpaper turned on, you should see the wallpaper and not the sky (not tested).
- Bars and windows inside some apps keep their own colors.

## Thanks

- [xmb-ftp](https://github.com/skoomzi/xmb-ftp) by skoomzi, for showing how to hook the XMB
- [Adrenaline](https://github.com/isage/Adrenaline), for the names of Sony's menu functions
- [PPSSPP](https://www.ppsspp.org), which can run the real XMB

Not made by or connected to Sony.
