# Ed James Holiday Card

![C](https://img.shields.io/badge/C-00599C?logo=c&logoColor=white)
![Windows Terminal](https://img.shields.io/badge/Windows_Terminal-242424?logo=windowsterminal&logoColor=white)
![Sixel](https://img.shields.io/badge/Graphics-Sixel-2E8B57)

An animated Christmas and New Year 2027 card that runs directly inside Windows Terminal. It features Ed James, a decorated Christmas tree, and a retro green-and-gold design.

## Features

- Falling snow, twinkling tree lights, and a pulsing gold star.
- Glowing **Merry Christmas** and **Happy New Year** greetings.
- Native 1080p artwork for larger panes and a native 720p version for smaller panes. The card stays at its native pixel size.
- Artwork embedded in the executable.

## Quick Start

Open **Windows Terminal** in this folder and run the included executable. The terminal must support Sixel graphics.

~~~powershell
.\holiday.exe
~~~

Maximize the Terminal window if the card asks for more room. Press **Enter** or **Esc** to exit.

## Tech Stack

- C and the Win32 console API.
- Sixel graphics for displaying the animated artwork inline.

## Project Files

| File | Purpose |
| --- | --- |
| [holiday.c](holiday.c) | Main C file for terminal setup, rendering, and keyboard controls. |
| [holiday.exe](holiday.exe) | Standalone Windows executable with embedded artwork. |

Rebuilding the executable also requires the original artwork, resource file, renderer sources, and headers.