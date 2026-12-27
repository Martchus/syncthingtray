##### Windows installer artifacts
The workflow additionally builds Inno Setup installers for the Windows targets. The job runs for every build and
produces one installer per target next to the regular archives, so a pull request can be installed and tried without
building anything locally.

`installer/syncthingtray.iss.in` is shared by all targets; `installer/BuildInstaller.cmake` fills in the project
metadata from `cmake/metadata.cmake` and passes the target-specific values (executable names, license file,
architecture) to the Inno Setup compiler. The installer:
* bundles the executable and the distribution license (`LICENSES.md`), plus the CLI wrapper for tray targets
* creates Start Menu and optional Desktop shortcuts
* does not add autostart entries - the application handles autostart at runtime via its settings
* offers exactly the languages the application itself ships

The default is a per-user installation, because the built-in updater cannot replace files in a shared program
directory; a system-wide installation is possible through the privilege page but requires updating by hand.

To build an installer locally, install Inno Setup 6 and run, from the repository root:

```
cmake -DARTIFACTS_DIR=<artifact dir> -DBUILD_DIR=build \
      -DBASE_NAME=syncthingtray -DARCHIVE_ARCH=x86_64-w64-mingw32 \
      -DEXE_NAME=syncthingtray.exe -DCLI_EXE_NAME=syncthingtray-cli.exe \
      -DAPP_SUFFIX= -DARCH_ALLOWED=x64compatible -DARCH_64_BIT=x64compatible \
      -P installer/BuildInstaller.cmake
```

`<artifact dir>` holds the unpacked CI artifact, i.e. the release ZIP and the `.ico` the build generated for the
executable. Leave `ARCH_ALLOWED`/`ARCH_64_BIT` empty for 32-bit builds; `APP_SUFFIX=Qt 5` labels Qt 5 builds as
"Syncthing Tray (Qt 5)" so they can be installed alongside the Qt 6 build.

When invoking CMake from PowerShell, quote values that end in an extension (`-DEXE_NAME=syncthingtray.exe`), or pass
each argument as its own array element. Unquoted, PowerShell splits the value and the extension is lost.
