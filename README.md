# Mandelbrot for Windows

An animated tour of 16 places in the Mandelbrot set. Follow the long antenna
to a miniature, watch six rays bloom into stars, or dive into the paired curls
of Seahorse Valley. The screen saver fills every display without menus or text.
Open **Settings** to explore the tour yourself.

The single `Mandelbrot.scr` file includes the native Win32 interface, OpenGL
shaders and icon. It calculates every view locally and works offline.
It targets Windows 10 and 11 on x64 and requires an OpenGL 4.0 or newer
graphics driver. There is no separate runtime to install.

**[Windows x64 downloads, release notes and checksums](https://github.com/DJW1080/Mandelbrot-Windows/releases)**

![Northern Lights settings window with the Deep star preview and Places to explore list](docs/Settings.png)

*The Northern Lights theme in Settings under Wine. Changing the palette in Studio controls affects the fractal, leaving the window colours unchanged.*

## Install and use

1. Extract the ZIP to a permanent local folder, such as
   `Documents\Screen Savers\Mandelbrot`. Leave the file there while it is selected.
2. Right-click **Mandelbrot.scr** and choose **Install**. On Windows 11, you
   may need to open **Show more options** first.
3. In **Screen Saver Settings**, select **Mandelbrot** and open **Settings**.
   Choose a starting place, colours, quality and speed, then click **Save settings**.
4. Set the Windows **Wait** time and your preferred sign-in behaviour.
   Click **Preview** to try it, then **Apply** and **OK**.

You can also right-click the file and choose **Configure** or **Test** before
installing. The included build is unsigned. If a managed PC blocks it, check
with your administrator.

**Windows handles idle activation, power management and sign-in.** The saver
does not install a background watcher or change your lock settings. To remove
it, search Windows for **Change screen saver**, select **(None)** or another
saver and apply that choice before deleting the extracted files.

## Explore the tour

**Upgrading from v0.1.x?** Your palette, quality, speed and colour cycling
carry over. Choose **Defaults** and **Save settings** to use the new **Cobalt
& gold** palette and the tour shown here. **Cancel** discards changes.

- **Places to explore** groups 16 journeys by the features they visit.
  Pick a thumbnail or use the previous and next arrows. That selection sets
  the starting place for the saver. Automatic playback advances the preview
  without changing your saved starting place.
- **Pause** lets the picture finish rendering. Drag the bar below the preview
  to pause at any point in the zoom. Press **Resume** to keep moving.
- **Full screen** starts the moving tour from the preview position on every
  monitor. Any key, click, scroll or deliberate mouse movement returns to
  Settings. Mouse movement has a short grace period after all displays show
  their first frame.
- **Save image** renders a PNG at the chosen quality and preview aspect
  ratio, at least 1,920 pixels wide. During a transition it saves the incoming
  place. The file contains the fractal alone.

## Studio controls

- **Repeat this place** loops the current zoom. Turn it off to visit all
  16 places in sequence. At 1.00× speed each zoom takes 32 seconds and the
  complete tour takes 8 minutes 32 seconds.
- **Colour palette** offers Cobalt & gold and the original 12 palettes.
  **Cycle colours** moves the colours through the gradient while the camera
  zooms. The thumbnail guide always uses Cobalt & gold.
- **Rendering quality** controls iteration limits and sampling. Eco and Balanced
  use one sample per pixel, High uses two and Ultra uses four. Ultra is the
  default. Try Eco on slower graphics hardware.
- **Journey speed** runs from 0.01× to 2.00× on a logarithmic slider.
- **Copy view details** copies the name, zoom, approximate centre coordinates,
  palette and position in the current journey as text.

On a small display or at large text sizes, the settings window reduces the
preview size first. If scrollbars appear, use the wheel or press **Tab** to
bring each control into view.

If the screen saver closes immediately, right-click `Mandelbrot.scr`, choose
**Configure** and use **Full screen** in the settings window. If the preview
ends within ten seconds, the bottom of the window shows what ended it.

The renderer targets 30 presentations per second. It measures how long the
GPU spends computing double-precision orbits and adjusts the amount of work
per frame. During a fast zoom it can use a smaller, more recent image to keep
detail visible. **Pause** in Settings to let the preview finish at its full
resolution and selected quality. The settings window also shows the graphics
device or a driver error if the preview fails.

## Deep zooms

The overview defines 1×. The camera preserves vertical framing on wide
displays and fits the whole set horizontally in portrait. The six Deep Zoom
places use a mathematical reference orbit at a point where the Mandelbrot
iteration reaches a repelling fixed point. The renderer tracks each pixel's
offset from that orbit, so it can still resolve neighbouring pixels when
their coordinates round to the same double. **Googol spiral** starts at
10¹⁰⁰×. These extreme magnifications apply to the selected deep destinations.

## Windows integration

| Invocation | Result |
| --- | --- |
| `Mandelbrot.scr /s` | Full screen, one window per monitor |
| `Mandelbrot.scr /c` or no arguments | Settings and live preview |
| `Mandelbrot.scr /c:HWND` | Settings owned by the supplied window |
| `Mandelbrot.scr /p HWND` | Child preview inside the supplied window |

The only application preference is the versioned binary value `Preferences`
under `HKEY_CURRENT_USER\Software\Mandelbrot Screen Saver`. Unreadable
preferences fall back to defaults and remain untouched until you save.

## Build from source

Use a C++17 compiler and CMake 3.20 or later. The Visual Studio 2022 generator
requires CMake 3.21 or later. With the Desktop development with C++ workload
and the Windows SDK installed, run these commands in the source directory.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cpack --config build/CPackConfig.cmake -C Release -B dist
```

The Visual Studio output is `build\Release\Mandelbrot.scr`. The four desktop
tests require an interactive desktop and OpenGL 4.0. The full-screen test
opens the saver briefly. Avoid using the keyboard or mouse while it runs.
The package test builds and unpacks a ZIP to verify its contents. To run
just the portable tests, add `-L portable` to the CTest command.

For a Linux cross-build, install CMake, Ninja and the MinGW-w64 x86-64 C++
toolchain with windres. The resulting Windows binary is `build/Mandelbrot.scr`.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-x64.cmake
cmake --build build
cpack --config build/CPackConfig.cmake -B dist
```

The portable journey, preferences, command-line, layout and rendering budget tests
can also run natively on Linux.

```sh
cmake -S . -B build-tests
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

## Origin and verification

The presentation and place browser take inspiration from the
[Fractal Garden Mandelbrot explorer](https://fractal.garden/mandelbrot).
The thumbnail images are rendered by the saver. The original tour, colour
stops, quality presets, GLSL and icon were adapted from
[DJW1080/Mandelbrot-LinuxMint](https://github.com/DJW1080/Mandelbrot-LinuxMint/tree/d7d7dfa2bd70c6ec2053ff889a87da105088713c)
under the MIT licence. See `LICENSE`. The Windows host, settings and WGL
integration are written in C++ for this port.

The x64 MinGW build was exercised in an isolated Wine 9 desktop with Mesa
software OpenGL. Checks covered shader output, all palettes and regions,
preview resizing and shutdown, the settings controls, preferences, PNG
export, compact layouts and input dismissal.
Installation through Windows itself, physical GPUs and multiple monitors
still need testing on Windows.
