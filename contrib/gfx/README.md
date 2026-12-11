# Graphical iPXE

This configuration targets x86-64 UEFI and x86 PC BIOS. It is based on
upstream commit `2a565762995e8c9267d9b883d257d79454b1adfa`.

## Build

Use the normal iPXE toolchain and install Python 3 with Pillow and FreeType
support. Run these commands from `src`.

```sh
make bin-x86_64-efi/ipxe.efi bin-x86_64-efi/snponly.efi bin/undionly.kpxe
make CONFIG=graphical bin-x86_64-efi/ipxe.efi bin-x86_64-efi/snponly.efi bin/undionly.kpxe
```

Both invocations use the same output names. Keep separate build trees if
you need both variants. Use `EMBED=../contrib/gfx/graphical.ipxe` or
`EMBED=../contrib/gfx/stock.ipxe` to try the corresponding bootstrap.

The font generator checks the SHA-256 of the bundled Inter 4.1 TTF files.
Use the same Pillow and FreeType versions when reproducing generated masks.
Keep the bundled font license with distributions. Secure Boot firmware
must trust the signature on a custom UEFI binary before it can start it.
[iPXE Secure Boot documentation](https://ipxe.org/secboot)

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
  follows the usual iPXE console configuration.

## Structured menus

Graphical builds can chain a menu file beginning with `#!mpxe` after
network setup. See [willow.mpxe](willow.mpxe) and
[structured.mpxe](structured.mpxe) for examples.
Use one `menu` block with a quoted `title` and up to 32 `item` blocks.
Each item has a quoted label and a required `boot` URI. An item can also
have a `description` and an `icon` URI. Fields take nonempty double-quoted
strings. Use \\" and \\\\ to include a quote or a backslash in a string.
Outside strings, `#` starts a comment through the end of the line.

Set `theme "willow"` for square icon tiles in a pine palette. The grid
starts directly after network setup and adjusts to the display width.
Arrows move focus, Enter boots the selected entry, and Esc exits the menu.
An acknowledged boot error returns to the selected tile. F2 shows diagnostics.
The built-in `test` theme uses rows and remains the default when `theme`
is omitted.

An optional `background "path/to/image.png"` inside the `menu` block
sets a menu-local wallpaper. PNG backgrounds can be at most 960×540 and
512 KiB. Willow center-crops the image and uses its solid pine background
when the image is omitted or unavailable. The sample wallpaper is the
landscape from the GNS design.

Relative URIs resolve against the menu file. Icons are optional PNGs up to
64×64 and 64 KiB each. Wallpaper and icons share a five-second download
window. Willow displays a computer glyph for entries without an icon.
The menu falls back to the text console if graphics cannot start. Boot
URIs use normal iPXE image execution, including existing `.ipxe` scripts.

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
wallpaper, or `http://10.0.2.2:8000/structured.mpxe` to try the row menu.
