<p align="center">
  <img src="./assets/custom/icon0.png" width="128" />
</p>
<h1 align="center">PS5 Linux Autoloader</h1>
&nbsp;
<p align="center">Automatically loads the WebKit exploit and your selected Linux payload.<br>Supports firmwares <b>5.00&ndash;13.60</b>.</p>

<p align="center">
  <b>Based on:</b>
  <a href="https://github.com/itsPLK/ps5-webkit-autoloader">itsPLK/ps5-webkit-autoloader</a>
</p>

## Why PS5 Linux Autoloader?

This fork builds on [PS5 WebKit Autoloader](https://github.com/itsPLK/ps5-webkit-autoloader) to provide a dedicated, zero-config homescreen shortcut for booting directly into Linux (or any other payload managed by Payload Manager):

- **Dedicated Linux homescreen app.** Installs a standalone autoloader shortcut on the PS5 homescreen with a custom Linux icon and title (`LNXAL0001`).
- **Fully offline, no third-party DNS.** After a one-time setup, the jailbreak page and exploit chain are cached directly on the console—no external server or active internet connection required.
- **Zero-config payload selection.** During installation, the same web page displaying setup progress automatically scans your Payload Manager payload directory (`/data/pldmgr/payloads/`, up to depth 2) and lets you choose your desired linux-loader payload interactively. No `autoload.txt` or manual file configuration is needed.
- **Effortless payload switching.** Want to boot a different Linux image or payload later? Simply re-run the installer ELF and pick a new payload from the list.

## Setup Instructions

1. Ensure you are already jailbroken and have your payloads organized in Payload Manager (`/data/pldmgr/payloads/`).
2. Send the installer ELF to your PS5 using `elfldr`, or launch it directly from **Payload Manager**.
3. The installer opens the browser, displays progress while caching the jailbreak exploit, and scans your Payload Manager payload list (up to depth 2).
4. Select the linux-loader payload you want the autoloader to launch directly on that page.**You must bring your own linux-loader payload, this does not ship with one**
5. The installer creates the dedicated **Linux Autoloader** app on your homescreen with its custom icon and exits.
6. **Reboot once**, then launch the Linux Autoloader app from the homescreen to run the exploit and automatically load your selected payload.

## Switching Payloads

Because there is no `autoload.txt` to edit, changing your target payload is completely self-contained:

1. Re-run the installer ELF via `elfldr` or **Payload Manager**.
2. When the cached page scans your Payload Manager directory (up to depth 2), choose the new payload you want to boot.
3. Wait for the installer to update the configuration and exit, then launch the homescreen shortcut as usual.

 ## Demo

https://github.com/user-attachments/assets/406ed8c7-3df0-4ec6-9db3-a95ebb777661

## For Developers

This fork is based on [itsPLK/ps5-webkit-autoloader](https://github.com/itsPLK/ps5-webkit-autoloader) and [ps5-webkit-remote-loader](https://github.com/itsPLK/ps5-webkit-remote-loader).

- Run `tools/build_autoloader.sh` to build the custom autoloader artifacts.
- The modular page uses remote-loader's vendored Wobkot userland with Relapse and Poops.
- `autoloader.js` remains the first payload and owns exploit selection; `autoload.js` executes last, after the selected exploit has started `elfldr`.
- Custom Linux branding assets are stored in `assets/custom/`.

## Credits

- **[itsPLK](https://github.com/itsPLK)** — Original [ps5-webkit-autoloader](https://github.com/itsPLK/ps5-webkit-autoloader) and [Payload Manager](https://github.com/itsPLK/ps5-payload-manager)
- [ps5-linux-autoloader](https://github.com/Wawapun/ps5-linux-autoloader) by [Wawapun](https://github.com/Wawapun)
- **[ufm42](https://github.com/ufm42)** — [Wobkot](https://github.com/ufm42/wobkot), the active userland, ROP, and Relapse base
- **[jordyidk](https://github.com/jordyidk)** & contributors — [slopkit (Poops)](https://github.com/jordyidk/slopkit)
- **[soniciso1](https://github.com/soniciso1)**, **[ntfargo](https://github.com/ntfargo)** & contributors — [Relapse](https://github.com/soniciso1/relapse)
- **[john-tornblom](https://github.com/john-tornblom)** — [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk/) and [elfldr](https://github.com/ps5-payload-dev/elfldr)
- **Claude** (Anthropic) — Contributor
- Everyone else contributing to the PS5 homebrew scene.
  
## Trademarks

- Tux (the Linux mascot) was originally created by Larry Ewing (`lewing@isc.tamu.edu`) using The GIMP. Flat vector artwork sourced from Wikimedia Commons / CC0 redraw.
- Linux® is the registered trademark of Linus Torvalds in the U.S. and other countries. This project is independent and not affiliated with or endorsed by Linus Torvalds or the Linux Foundation.


## Disclaimer

This tool is provided as-is for research and development purposes only. Use at your own risk. The developers are not responsible for any damage, data loss, or consequences resulting from the use of this software.

## License

This project is licensed under the GPL-3.0 License.
