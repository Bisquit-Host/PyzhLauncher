<p align="center">
  <img alt="Pyzh Launcher" src="/program_info/org.prismlauncher.PrismLauncher_256.png" width="160">
</p>

<h1 align="center">Pyzh Launcher</h1>

<p align="center">
  A faster Minecraft launcher with a redesigned interface.<br />
  It's a <b>fork</b> of <a href="https://prismlauncher.org">Prism Launcher</a>, and is <b>not</b> endorsed by or affiliated with that project.
</p>

## What's different

- **A new interface:** redesigned library, settings, mod downloads and updates, and one modpack browser for all platforms. Follows the light and dark mode of macOS, with the usual keyboard shortcuts.
- **Much faster:** scrolling, logs, screenshots, mod updates, exporting and copying instances, and the time between pressing Play and the game starting.
- **Safer modpack updates:** old files are only removed once all the new ones have been downloaded.

Instances, accounts and settings are stored in the same folder as those of Prism Launcher, so both can be used with the same data, but not at the same time.

It's made for and tested on Macs with Apple silicon. Windows and Linux haven't been tested.

## Building

The [build instructions of Prism Launcher](https://prismlauncher.org/wiki/development/build-instructions) apply. To get an app that can be given to others on macOS, build it and run:

```
scripts/package-macos.sh <build folder> <Qt folder> <output folder>
```

The icon is a 3D model, see [program_info/icon-source](program_info/icon-source).

## Issues

Please report problems with this fork [here](https://github.com/Bisquit-Host/PyzhLauncher/issues), and not to Prism Launcher.

## License and credits

Available under the [GPL-3.0-only](LICENSE) license, see [COPYING.md](COPYING.md) for everything that's included. Almost all of this is the work of the contributors of Prism Launcher, PolyMC and MultiMC. Thank you!

Note that if you build this software without removing the provided API keys in [CMakeLists.txt](CMakeLists.txt) you are accepting the following terms and conditions:

- [Microsoft Identity Platform Terms of Use](https://docs.microsoft.com/en-us/legal/microsoft-identity-platform/terms-of-use)
- [CurseForge 3rd Party API Terms and Conditions](https://support.curseforge.com/en/support/solutions/articles/9000207405-curse-forge-3rd-party-api-terms-and-conditions)

If you do not agree with these terms and conditions, then remove the associated API keys from the [CMakeLists.txt](CMakeLists.txt) file by setting them to an empty string (`""`).

## License [![https://github.com/PrismLauncher/PrismLauncher/blob/develop/LICENSE](https://img.shields.io/github/license/PrismLauncher/PrismLauncher?label=License&logo=gnu&color=C4282D)](LICENSE)

All launcher code is available under the GPL-3.0-only license.

The logo and related assets are under the CC BY-SA 4.0 license.
