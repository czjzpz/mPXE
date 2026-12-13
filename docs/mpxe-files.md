# Writing `.mpxe` files

To serve a menu and graphical firmware from a Compose host, see the
[mPXE container guide](../contrib/container/README.md).

A `.mpxe` file defines a boot menu. Each entry has a label and a URI to run
when selected. Use a companion `#!ipxe` script to configure networking, pass
kernel arguments, load an initrd, or run conditional logic. Existing iPXE
scripts can be used as boot targets.

## Write and run a menu

Save this as `boot.mpxe`.

```mpxe
#!mpxe
theme "willow"

menu {
  title "Network Boot"

  item "Diagnostics" {
    boot "tools/diagnostics.ipxe"
  }
}
```

Create `tools/diagnostics.ipxe` relative to `boot.mpxe`. This test target
prints a message and returns. You can replace it with your own boot script
once the menu works.

```ipxe
#!ipxe
echo Diagnostics entry reached
```

Serve both files over HTTP, keeping the `tools/` directory in place. From the
mPXE shell, configure the network and chain the menu. Substitute the URL of
your own server.

```ipxe
dhcp
chain --autofree http://boot.example.org/boot.mpxe
```

Default mPXE builds for x86-64 UEFI and x86 PC BIOS support this format. The
firmware starts graphics when it opens the menu and uses the text console if
graphics cannot start. You can also put the `chain` command in a bootstrap
script after network setup. [Firmware build instructions](../contrib/gfx/README.md#build)

Use the arrow keys to move, Enter to run the selected entry, and Esc to cancel.
In graphics mode, F2 opens diagnostics. If a boot attempt fails in Willow's
graphical menu, dismiss the error to return to the same entry.

## File format

- Start the file with `#!mpxe` on its own line, with no leading whitespace or
  byte-order mark. Both LF and CRLF line endings work. The file limit is 64 KiB.
- Use one `menu { ... }` block containing one `title` and 1–32 `item` blocks.
  Each item needs a label and one `boot` field. Entries appear in file order.
- Use nonempty double-quoted strings on a single line. Escape a quote as `\"`
  and a backslash as `\\`.
- Keywords and theme names are case-sensitive. Indentation is optional.
  Outside a quoted string, `#` starts a comment that runs to the end of the line.
- Put `theme`, if used, before `menu`. Fields inside a block can appear in any
  order. Each field may appear once in its block.

| Where | Syntax | What it does |
| --- | --- | --- |
| Before `menu` | `theme "willow"` | Optional. `willow` lays out icon tiles. `test` uses rows and is the default. |
| Inside `menu` | `title "Network Boot"` | Required. Sets the heading. |
| Inside `menu` | `background "images/wallpaper.png"` | Optional. Sets the wallpaper for this menu. |
| Inside `menu` | `item "Diagnostics" { ... }` | Required at least once. The quoted value is the entry's label. |
| Inside `item` | `boot "tools/diagnostics.ipxe"` | Required. Downloads and runs the target when selected. |
| Inside `item` | `description "Run hardware checks"` | Optional. Adds a second line in the graphical row theme. |
| Inside `item` | `icon "images/tools.png"` | Optional. Sets a PNG icon for the entry. |

## Boot targets and images

`boot`, `background`, and `icon` accept absolute or relative URIs. Relative
paths resolve from the menu's own URL. For example, if the menu is served at
`http://boot.example.org/menus/boot.mpxe`, `tools/diagnostics.ipxe` resolves to
`http://boot.example.org/menus/tools/diagnostics.ipxe`.

`boot` takes one URI. Use a bootable image supported by your firmware or a
script starting with `#!ipxe`. Put command-line arguments and any additional
downloads in that script.

| PNG asset | Maximum dimensions | Maximum file size |
| --- | --- | --- |
| Background | 960 × 540 pixels | 512 KiB |
| Icon | 128 × 128 pixels | 192 KiB |

PNG icons can have fully transparent or partially transparent pixels. Willow
scales icons to fit their tiles and preserves the image's aspect ratio.

The wallpaper loads first, followed by the icons in entry order. All assets
share a five-second download window. Missing, oversized, or unreadable images
are skipped. Willow center-crops the wallpaper to fill the screen. It uses a
solid background and a built-in computer icon when those images are unavailable.

## Troubleshooting

- If `chain` cannot recognize the file, check the `#!mpxe` line and confirm
  that you are running the graphical build.
- If you see `mPXE menu line …`, check the nearby braces, quotes, fields, and
  theme name.
- If the menu opens but a selection fails to boot, check that the target is
  served at the URI resolved from `boot` and that the firmware can run it.

The repository includes two menus with sample assets and boot targets served
by the local fixture. [Willow tiles](../contrib/gfx/willow.mpxe) · [Row menu](../contrib/gfx/structured.mpxe) · [Run the fixture](../contrib/gfx/README.md#local-checks)
