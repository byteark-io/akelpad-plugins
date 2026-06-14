# AkelPad Plugins

A set of custom plugins for the [AkelPad](https://akelpad.sourceforge.net/) text editor,
built with modern Visual Studio (2022).

## Plugins

### TextTools
Text manipulation commands:
- `TextTools::TrimLines` — trim leading and trailing whitespace from each line
- `TextTools::JoinLines` — join all lines into one (newlines → single space)
- `TextTools::MoveLinesUp` — move the current line or selected block up
- `TextTools::MoveLinesDown` — move the current line or selected block down
- `TextTools::StripFirstChar` — remove the first character of the current line / each selected line

Suggested hotkeys (via the **Hotkeys** plugin):
- `Ctrl+Shift+Up` → `TextTools::MoveLinesUp`
- `Ctrl+Shift+Down` → `TextTools::MoveLinesDown`

### AutoFile
Automatically assigns a filename to new (untitled) documents and saves them to a
configurable working folder, so unsaved tabs are never lost.

- `AutoFile::Main` — activate/deactivate (stays resident)
- `AutoFile::Settings` — configure working folder, naming pattern, extension

Naming pattern tokens: `%Y %y %m %d %H %M %S` and `#` (sequence counter).
Default: `note-%Y-%m-%d-###` → `note-2026-06-13-001.txt`

### FileList
A dockable sidebar listing all open files (tabs). Click to switch; right-click for
Close Tab / Save Tab / Open in Explorer. Resizable and the width is remembered.

- `FileList::Main` — toggle the sidebar

## Building

Requirements: Visual Studio 2022 (with C++ and Windows SDK).

Each plugin is a standalone Windows DLL. Example build (32-bit) from a plugin's folder:

```bat
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x86
rc /R /Fo"TextTools.res" "Resources\TextTools.rc"
cl /O1 /GF /Gy /GS- /W3 /wd4996 TextTools.c ..\crt_mini.c TextTools.res /LD ^
   /link kernel32.lib user32.lib comctl32.lib gdi32.lib shell32.lib ^
   /MACHINE:I386 /NODEFAULTLIB /RELEASE /OPT:REF /OPT:ICF /DEBUG:NONE /ENTRY:DllMain /OUT:TextTools.dll
```

Notes for building AkelPad plugins with modern VS:
- `/GS-` disables buffer security checks (no CRT dependency)
- `crt_mini.c` provides `memset`/`memcpy` that the optimizer may emit
- `/NODEFAULTLIB` + `/ENTRY:DllMain` keeps the DLL minimal

## Installation

Copy the built `.dll` into `AkelPad\AkelFiles\Plugs\`, then enable it from
**AkelPad → Plugins**.

## License

These plugins use the AkelPad plugin SDK headers (`AkelDLL.h`, `AkelEdit.h`) which are
part of AkelPad (BSD-style license). Plugin source provided as-is.
