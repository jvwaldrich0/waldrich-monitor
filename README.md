<div align="center">

<img src="data/icon.svg" alt="" width="96">

# Waldrich Monitor

**What your computer is doing, live, in dark and light glass, for KDE Plasma 6.**

![KDE Plasma 6](https://img.shields.io/badge/KDE_Plasma-6-1D99F3?logo=kde&logoColor=white)
![Qt 6](https://img.shields.io/badge/Qt-6-41CD52?logo=qt&logoColor=white)
[![GPL-3.0-or-later](https://img.shields.io/badge/license-GPL--3.0--or--later-green)](LICENSE)

<a href="docs/demo.mp4"><img src="docs/demo.webp" alt="22-second tour: the processor gets busy, the app behind it is found and ended, the graph falls, a process is found by typing, the tree shows who started what, the window gets narrow, and the dark and light glass" width="100%"></a>

<img src="docs/dark.webp" alt="The overview in dark glass: processor, memory, network, graphics, temperatures, disks and the apps that use the most" width="860">
<img src="docs/light.webp" alt="The list of apps in light glass, with the details of the open one beside it" width="860">

</div>

Made to sit next to [Vitro](https://github.com/jvwaldrich0/vitro), [Waldrich Tasks](https://github.com/jvwaldrich0/waldrich-tasks) and [Waldrich KeePass](https://github.com/jvwaldrich0/waldrich-keepass). It works with any Plasma theme, and follows your colors and accent.

- **Everything at a glance**: processor and each of its cores, memory and swap, network, graphics card, temperatures, disks and their free space. Point at a graph to read any moment of the last minute.
- **Apps, not only processes**: a browser is one line with all of its processes inside.
- **Processes** as a list or as a tree, yours or everybody's, sorted by any column.
- **Find it as you type**, by name, command or PID.
- **Details**: the last two minutes of an app or process, who started it, its command, what it read and wrote.
- **End or force end**, always after a question. It warns when your session depends on that process, and tells when one doesn't listen.
- **Light**: it stops measuring while nobody can see it: minimized, on another desktop, or with the screen locked.
- **Any width**: a narrow window has everything too.

## How light

Measured against Plasma System Monitor 6.7.5, one after the other in the same virtual screen, on a computer with about 610 processes:

| | Waldrich Monitor | Plasma System Monitor |
|---|---|---|
| Opens in | 0.12 s | 0.21 s |
| Memory (PSS) | 52 MB | 92 MB, and 8 MB of its service |
| Processor, overview open | 1.6% of one core | 3.4% of one core |
| Processor, minimized | 0% | 3% of one core |

It reads `/proc` and `/sys` by itself, without a service that stays behind. One reading of all processes takes 7 ms, in a thread of its own. Animations run at 55 to 72 frames per second with software rendering too.

## Good to know

- The percentages of processes are parts of the **whole computer**: one full core of eight is 12.5%. Other monitors may show 100% for that.
- Memory is what a process has only for itself. What it shares with others is in its details.
- Only **your** processes can be ended. It never asks for a password.
- A number with ≈ is an estimate: Intel graphics don't tell their use, so it comes from how long the card slept.
- A laptop's NVIDIA card isn't woken up to be measured.

### Waldrich Island

[Waldrich Island](https://github.com/jvwaldrich0/waldrich-island) shows the processor, memory, heat and network in an addon, and warns when one passes its limit. It reads them by itself, so this window doesn't have to be open. The limits of your own and the link that opens Waldrich Monitor are in [a pull request](https://github.com/jvwaldrich0/waldrich-island/pull/50), not in a release yet.

## Not here

Changing the priority or pausing a process, ending processes of other users or of the system, pages of your own, network and graphics use of each process, fans and battery, and history older than two minutes. Plasma System Monitor, btop or htop have most of these.

## Install

You need Qt 6.9 or later, KWindowSystem 6, KConfig 6, CMake and a C++20 compiler. On Arch Linux:

```sh
sudo pacman -S --needed base-devel git cmake qt6-declarative qt6-svg qt6-tools kwindowsystem kconfig
git clone https://github.com/jvwaldrich0/waldrich-monitor
cd waldrich-monitor
./install.sh
```

It installs for your user only, in `~/.local`, and Plasma System Monitor stays as it is. `./install.sh --remove` takes it out.

## Keyboard

| Keys | |
|---|---|
| `Ctrl+1`, `Ctrl+2`, `Ctrl+3` | Overview, apps, processes |
| Any letter, `Ctrl+F` | Search |
| `Up`, `Down` | Choose a line |
| `Right`, `Left` | Open or close what is inside of it |
| `Enter` | Details |
| `Delete` | End, after a question |
| `Shift+Delete` | Force end, after a question |
| `Ctrl+T` | Processes as a tree |
| `Alt+Left` | Back |
| `Ctrl+,` | Preferences: how often it measures |
| `Ctrl+W`, `Ctrl+Q` | Close |

## Status

Early, and developed on one machine: Arch Linux, Plasma 6.7, Qt 6.12, an Intel processor with its own graphics and an NVIDIA card.

- Tested on X11 and on Wayland (KWin), in virtual screens.
- **AMD graphics were not tried**: their numbers come from what the kernel driver documents.
- Not tried: stopping while the screen is locked, with a real locker; processors with more than 16 cores; virtual machines and containers with their own `/proc`.

The interface is in English, Portuguese and Spanish; the languages are in `i18n/`. The tests use a made-up computer, in `tests/sample.cpp`, and end only processes that they start: `cmake --build build --target tst_monitor && ctest --test-dir build`. To see the app with it, configure with `-DSAMPLE=ON` and run `build/waldrich-monitor-sample`.

## License

[GPL-3.0-or-later](LICENSE). See [AUTHORS](AUTHORS).
