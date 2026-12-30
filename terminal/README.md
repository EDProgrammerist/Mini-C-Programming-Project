# Terminal Access v1.87

![C](https://img.shields.io/badge/C-00599C?logo=c&logoColor=white)
![Windows](https://img.shields.io/badge/Platform-Windows-0078D4)
![Terminal](https://img.shields.io/badge/Interface-Terminal-242424?logo=windowsterminal&logoColor=white)

Terminal Access is a retro C demo that simulates logging into a fictional computer. It uses green console text, a typewriter effect, and loading sequences to recreate the feel of an old terminal.

## Features

- Typewriter-style startup and shutdown with animated loading dots.
- An access-code prompt with separate success and denial screens.
- A fictional system-status report and a randomly generated hexadecimal value on success.

## Quick Start

Open a Windows terminal in this folder and run the included executable.

~~~powershell
.\main.exe
~~~

Wait for the access-code prompt, then enter **1998** to see the success sequence. Any other numeric code shows the denial sequence.

## Tech Stack

- C and the standard library.
- Win32 console functions for text color on Windows.

## Project Files

| File | Purpose |
| --- | --- |
| [main.c](main.c) | Source for the terminal demonstration. |
| [main.exe](main.exe) | Prebuilt Windows executable. |

The current source has a duplicated block after `clear_screen()` that causes compiler errors. Use the included executable to run this version.

## Badge Reference

[Badges4-README.md-Profile](https://alexandresanlim.github.io/Badges4-README.md-Profile/)
