<p align="center">
  <img alt="Pyzh Launcher" src="/program_info/org.prismlauncher.PrismLauncher_256.png" width="160">
</p>

<h1 align="center">Pyzh Launcher</h1>

<p align="center">
  A faster Minecraft launcher with a redesigned interface.<br />
  It's a <b>fork</b> of <a href="https://prismlauncher.org">Prism Launcher</a>, and is <b>not</b> endorsed by or affiliated with that project.
</p>

<p align="center">
  <a href="https://github.com/Bisquit-Host/PyzhLauncher/releases/latest"><b>Download for macOS</b></a>
</p>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="/docs/screenshots/library-dark.png">
  <img alt="The library of Pyzh Launcher, with all instances sorted into groups, and the selected one on the right" src="/docs/screenshots/library-light.png">
</picture>

## What's different

- **A new interface:** redesigned library, settings, mod downloads and updates, and one modpack browser for all platforms. Follows the light and dark mode of macOS, with the usual keyboard shortcuts.
- **Much faster:** scrolling, logs, screenshots, mod updates, exporting and copying instances, and the time between pressing Play and the game starting.
- **Safer modpack updates:** old files are only removed once all the new ones have been downloaded.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="/docs/screenshots/browser-dark.png">
  <img alt="The modpack browser, showing modpacks from Modrinth" src="/docs/screenshots/browser-light.png">
</picture>

## Installing

You need a Mac with Apple silicon (M1 or newer) and macOS 13 or newer.

1. Download the `.dmg` from the [latest release](https://github.com/Bisquit-Host/PyzhLauncher/releases/latest), open it, and drag **Pyzh Launcher** into **Applications**.
2. Open it. macOS will say that it can't check the app, because it isn't registered with Apple. Click **Done**.
3. Go to **System Settings → Privacy & Security**, scroll down, and click **Open Anyway**. This is only needed once.

There are no automatic updates yet, so new versions have to be downloaded from the same page.

Instances, accounts and settings are stored in the same folder as those of Prism Launcher, so both can be used with the same data, but not at the same time.

Windows and Linux haven't been tested, so there are no downloads for them.

## Building

The [build instructions of Prism Launcher](https://prismlauncher.org/wiki/development/build-instructions) apply. To get an app that can be given to others on macOS, build it and run:

```
scripts/package-macos.sh <build folder> <Qt folder> <output folder>
```

The icon is a 3D model, see [program_info/icon-source](program_info/icon-source).

## Issues

Please report problems with this fork [here](https://github.com/Bisquit-Host/PyzhLauncher/issues), and not to Prism Launcher.

## License and credits

Available under the [GPL-3.0-only](LICENSE) license, see [COPYING.md](COPYING.md) for everything that's included. The logos of Prism Launcher in this repository are available under the CC BY-SA 4.0 license.

Almost all of this is the work of the contributors of Prism Launcher, PolyMC and MultiMC. Thank you!

Note that if you build this software without removing the provided API keys in [CMakeLists.txt](CMakeLists.txt) you are accepting the following terms and conditions:

- [Microsoft Identity Platform Terms of Use](https://docs.microsoft.com/en-us/legal/microsoft-identity-platform/terms-of-use)
- [CurseForge 3rd Party API Terms and Conditions](https://support.curseforge.com/en/support/solutions/articles/9000207405-curse-forge-3rd-party-api-terms-and-conditions)

If you do not agree with these terms and conditions, then remove the associated API keys from the [CMakeLists.txt](CMakeLists.txt) file by setting them to an empty string (`""`).
