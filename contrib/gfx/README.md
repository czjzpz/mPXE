# mPXE graphical firmware

The graphical build targets x86-64 UEFI and x86 PC BIOS. The mPXE changes
build on upstream iPXE commit `2a565762995e8c9267d9b883d257d79454b1adfa`.

## Build

Use the standard firmware build tools plus Python 3 with Pillow and FreeType
support. Run these commands from `src` to build the standard and graphical
configurations.

```sh
make bin-x86_64-efi/ipxe.efi bin-x86_64-efi/snponly.efi bin/undionly.kpxe
make CONFIG=graphical bin-x86_64-efi/ipxe.efi bin-x86_64-efi/snponly.efi bin/undionly.kpxe
```

Both configurations retain the same output names, including `ipxe.efi`. Keep
separate build trees if you need both variants. Use
`EMBED=../contrib/gfx/graphical.ipxe` or `EMBED=../contrib/gfx/stock.ipxe` to try
the corresponding bootstrap.

The font generator checks the SHA-256 of the bundled Inter 4.1 TTF files.
Use the same Pillow and FreeType versions when reproducing generated masks.
Keep the bundled font license with distributions. Secure Boot firmware
must trust the signature on a custom UEFI binary before it can start it.
[Upstream iPXE Secure Boot documentation](https://ipxe.org/secboot)

## Script interface

- `gfx init [--width W --height H]` tries a preferred mode and then the
  built-in fallback sequence. Use `gfx init ||` to proceed in text mode.
- `gfx theme --name NAME --accent 0xb4dbf2` sets branding. Other color
  options are `--background`, `--surface`, `--selection`, `--text`, and
  `--secondary`. Values are 24-bit RGB.
- `gfx splash --title TITLE` shows the startup view and `gfx status --text TEXT`
  updates its message. Ordinary `menu`, `item`, and `choose` commands use
  the graphical menu while graphics are enabled.
- `gfx asset logo URI`, `gfx asset background URI`, and
  `gfx asset icons URI ITEM [ITEM ...]` load optional PNGs. The icon atlas
  uses 32×32 tiles in row-major order. Each item name maps to the next tile.
  Downloads have a five-second deadline and a 512 KiB encoded limit.
  Dimensions are capped at 512×256 for logos, 960×540 for backgrounds,
  and 256×256 for atlases. Retained decoded assets share a 3 MiB budget.
  Use `||` after asset commands to keep booting if an optional image fails.
- `gfx off` restores the firmware text console and releases graphics assets.
  F2 toggles diagnostics from a graphical menu or foreground job. An
  existing menu shortcut bound to F2 retains priority. Serial logging
  follows the firmware's console configuration.

## Structured menus

The authoring guide covers menu syntax, themes, assets, and chaining from
the firmware shell. [Writing `.mpxe` files](../../docs/mpxe-files.md)

## Local checks

```sh
make CONFIG=graphical EXTRA_CFLAGS=-DGFX_UI bin-x86_64-linux/tests.linux
bin-x86_64-linux/tests.linux
python3 ../contrib/gfx/serve.py
```

The fixture binds to loopback on port 8000. The sample bootstraps reach it at
`10.0.2.2:8000` from QEMU user networking. Both bootstraps request the same
menu. The fixture also serves `/single.ipxe` and `/long.ipxe`, known-length
and chunked transfers, HTTP errors, and PNGs that exercise the asset limits.
Chain `http://10.0.2.2:8000/willow.mpxe` to try Willow with the GNS
design's wallpaper, or `http://10.0.2.2:8000/structured.mpxe` to try the row
menu.
