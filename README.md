# Mandelbrot for Windows

A native 64-bit Windows screen saver with an animated settings preview. The single
`Mandelbrot.scr` file includes the Win32 interface, OpenGL shaders and icon.
It targets Windows 10 and 11 on x64 and requires an OpenGL 4.0 or newer
graphics driver. There is no separate runtime to install.

**[Windows x64 downloads, release notes and checksums](https://github.com/DJW1080/Mandelbrot-Windows/releases)**

![Mandelbrot settings showing Seahorse valley in the Aurora palette](docs/Settings.png)

*The settings window running under Wine. Window styling follows the host system.*

## Install and use

1. Extract the ZIP to a permanent local folder, such as
   `Documents\Screen Savers\Mandelbrot`. Leave the file there while it is selected.
2. Right-click **Mandelbrot.scr** and choose **Install**. On Windows 11, you
   may need to open **Show more options** first.
3. In **Screen Saver Settings**, select **Mandelbrot** and open **Settings**.
   Choose your colours, quality and speed, then click **Save**.
4. Set the Windows **Wait** time and your preferred sign-in behaviour.
   Click **Preview** to try it, then **Apply** and **OK**.

You can also right-click the file and choose **Configure** or **Test** before
installing. The included build is unsigned. If a managed PC blocks it, check
with your administrator.

**Windows handles idle activation, power management and sign-in.** The saver
does not install a background watcher or change your lock settings. To remove
it, search Windows for **Change screen saver**, select **(None)** or another
saver and apply that choice before deleting the extracted files.

## Controls

- **Colour palette** offers the 12 original palettes from Aurora to Monochrome.
  The swatches show the six colours in each cycle.
- **Rendering quality** controls orbit iterations and sampling. Eco and Balanced
  use one sample per pixel, High uses two and Ultra uses four. Ultra is the
  default. Try Eco on slower graphics hardware.
- **Journey speed** runs from 0.01× to 2.00× on a logarithmic slider. At 1.00×
  each region lasts 40 seconds. The tour visits Seahorse valley, The whole set,
  Spiral garden and Northern filaments in sequence.
- **Pause** lets the current image finish refining. **Next region** changes the
  preview even while paused. **Full screen** starts a fresh tour on every
  monitor using the current choices. Any key, click, scroll or deliberate mouse
  movement returns to the dialog. Mouse movement has a short grace period
  starting after the first frame appears on all monitors.
- **Restore defaults** loads Aurora, Ultra and 1.00× into the dialog. **Save**
  writes preferences for the current Windows account. **Cancel** discards changes.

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

The Visual Studio output is `build\Release\Mandelbrot.scr`. The three desktop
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

The portable journey, command-line, dialog layout and rendering budget tests
can also run natively on Linux.

```sh
cmake -S . -B build-tests
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

## Origin and verification

The tour, colour stops, quality presets, GLSL and icon were adapted from
[DJW1080/Mandelbrot-LinuxMint](https://github.com/DJW1080/Mandelbrot-LinuxMint/tree/d7d7dfa2bd70c6ec2053ff889a87da105088713c)
under the MIT licence. See `LICENSE`. The Windows host, settings and WGL
integration are written in C++ for this port.

The x64 MinGW build was exercised in an isolated Wine 9 desktop with Mesa
software OpenGL. Checks covered shader output, all palettes and regions,
preview resizing and shutdown, preferences, compact layouts, display scaling
and input dismissal.
Installation through Windows itself, physical GPUs and multiple monitors
still need testing on Windows.
