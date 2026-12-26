# Nuclear War for Windows
**[Download nuclearwar.exe for Windows (64-bit)](https://github.com/segrax/Nuclear-War/releases/download/windows-latest/nuclearwar.exe)**
<img width="962" height="752" alt="game" src="https://github.com/user-attachments/assets/23cbc9f1-7250-49e9-adeb-1c9c5c239625" />


This is a native Windows port of New World Computing’s 1989 Amiga game
*Nuclear War*, written in C. You need the original game files from both
Amiga disks to play.

## Set up the game

1. Save `nuclearwar.exe` in its own folder.
2. Create an `assets` folder beside `nuclearwar.exe`. Copy the extracted
   `data` and `fonts` folders from both disks into it, merging folders
   with the same name. Keep all subfolders intact.

Check that your game folder matches this layout.

```text
nuclearwar.exe
assets/
  data/
  fonts/
  HighScores
```

`HighScores` is optional. Copy it from disk 2 to keep the original scores.
Double-click `nuclearwar.exe` to play.

## Build from source

Install CMake and Visual Studio with **Desktop development with C++**.
From the repository root, run

```powershell
cmake -S . -B build-msvc -A x64
cmake --build build-msvc --config Release --parallel
```

The executable is in `build-msvc/Release/`. If you put `assets/` in the
repository root before configuring, CMake copies it beside the executable
when it builds. Otherwise, follow the setup above.
