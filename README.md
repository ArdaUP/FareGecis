# FareGecis

**Stops the mouse from jumping when it moves between two Windows monitors with different resolutions.**

[Türkçe](README.tr.md)

**[Download for Windows 11](../../raw/main/download/FareGecis.exe)** · [How to use it](#use-it) · [Limits](#limits)

![The same mouse move with and without FareGecis](docs/en/demo.gif)

FareGecis (Turkish for "mouse crossing") is one small Windows program with no installer and no settings. If the cursor leaves one screen 10% from the top, it enters the other screen 10% from the top. Move straight back and you land where you started, within 1 pixel.

It changes no resolution, scaling, refresh rate or mouse settings.

## Why the cursor jumps

Windows places monitors next to each other by pixel count. A 1440-row laptop screen beside a 1080-row monitor has 360 rows with nothing beside them. With Windows 11's *Ease cursor movement between displays* turned on, leaving through those rows snaps the cursor to the nearest corner. When you come back, it stays at that height.

![Why the cursor jumps, and how percentage mapping fixes it](docs/en/how-it-works.png)

FareGecis ignores the pixel offset and maps by percentage instead. The first row always meets the first row, and the last row always meets the last.

## Why it doesn't flicker

Getting the height right was only half the job. If a program first confines the cursor to the next screen and then corrects its height, you can see the wrong position for a moment.

![Confining the cursor first causes a flash; FareGecis moves it once](docs/en/no-flicker.png)

FareGecis listens for mouse movement with a low-level hook (`WH_MOUSE_LL`), which reports where the cursor is about to go. When that point crosses the shared edge, it:

1. works out the matching row on the other screen,
2. moves the cursor there with a single `SetCursorPos` call,
3. discards the original movement, so Windows never draws the wrong position.

## Does it work?

![36 real mouse crossings plotted against a perfect match](docs/en/real-test.png)

| Check | Result |
|---|---|
| Crossings with a real mouse | 36 of 36 in proportion |
| Mapping tests | 25,243 checks, 0 failures |
| Largest round-trip error, every row | 1 px |
| Average time per mouse movement | 3.5 µs over 47,583 movements |

All of this comes from one PC: Windows 11, a 2560×1440 laptop screen at 150% scaling and a 1920×1080 monitor at 100%. Reports from other setups are welcome in Issues.

## Use it

1. [Download `FareGecis.exe`](../../raw/main/download/FareGecis.exe) (157 KB, 64-bit), or build it yourself (below).
2. Run `FareGecis.exe`. An icon with two small screens appears near the clock.
3. Click the icon to pause (**Duraklat**), resume (**Devam**) or exit (**Çıkış**). The menu is in Turkish.

`Ctrl+Alt+Shift+F12` closes it at any time.

The program is not code-signed, so Windows SmartScreen may warn you about a downloaded copy. SHA-256 of version 1.0.0:

```
f613de2ffdb89cea2d99dfe27b68f2707743a48851cf478e6431a2c2c083f15c
```

**Start with Windows:** press `Win+R`, open `shell:startup`, and put a shortcut to `FareGecis.exe` there.

**Remove it:** exit, delete that shortcut, then delete the program. It writes nothing to the registry.

## Build it

You need Visual Studio or its Build Tools with the C++ workload.

```bat
derle.cmd
```

This runs the mapping tests and creates `bin\FareGecis.exe`. The code uses only the Win32 API.

| File | What it does |
|---|---|
| `src/esleme.h` | The mapping maths, with no Windows dependency |
| `src/main.cpp` | Mouse hook, tray icon, game and full-screen detection |
| `tests/` | Mapping tests and an automated end-to-end test |

## Limits

- Works for monitors placed side by side, not stacked. An edge with more than one neighbour is left to Windows.
- It removes its hook while a Riot, Steam, Epic or Xbox game, or any full-screen app, is in front. Compatibility with anti-cheat software is **not guaranteed**; exit the program before playing if you are unsure.
- A windowed game in an unknown folder is not detected. Use **Duraklat**.
- It may not work while a window running as administrator is in front.
- Touch, pen and software-generated movement are not mapped.
- Don't run it together with Little Big Mouse.

## Need more control?

[Little Big Mouse](https://github.com/mgth/LittleBigMouse) is a mature open-source tool that maps by physical screen size and has many more options. FareGecis is for people who only want a proportional crossing with nothing to set up.

## License

[MIT](LICENSE)
