> [!WARNING]
> **Vibecoding warning.** mPXE is an experimental, AI-assisted fork that runs before the operating system, with firmware-level privileges. Review and test the firmware, boot scripts, and payloads in a VM or on an isolated PXE network before deploying. Keep a known-good boot path for recovery.

<div align="center">
  <h1>mPXE</h1>
  <p><strong>Graphical network boot, built on iPXE.</strong></p>
  <p>Give installers, recovery tools, and diagnostics a menu with tiles, icons, and progress feedback.</p>

  <a href="https://github.com/czjzpz/mPXE/actions/workflows/build.yml"><img src="https://github.com/czjzpz/mPXE/actions/workflows/build.yml/badge.svg" alt="Firmware build workflow"></a>
  <a href="https://github.com/czjzpz/mPXE/actions/workflows/container.yml"><img src="https://github.com/czjzpz/mPXE/actions/workflows/container.yml/badge.svg" alt="Container image workflow"></a>
</div>

[Quick start](#quick-start) · [Write a menu](#write-a-menu) · [Build firmware](#build-firmware) · [Deployment](#deployment) · [Troubleshooting](#troubleshooting) · [Development](#development)

## What mPXE does

mPXE extends iPXE with a graphical boot interface for **x86-64 UEFI** and **x86 PC BIOS**. The **Willow** theme shows icon tiles and an optional wallpaper. The default **`test`** theme shows a list with optional descriptions. If graphics cannot initialize, the menu falls back to the text console. [iPXE project](https://ipxe.org/)

A `.mpxe` file defines which entries to show and what to boot. Each entry can hand off to an existing iPXE script or a bootable image supported by the firmware. Keep network setup, kernel arguments, initrds, and conditional logic in iPXE scripts. Graphical builds also expose `gfx` commands for adding a splash, status messages, and branding to existing iPXE menus.

## Quick start

Use the included Compose service to serve firmware over **TFTP** and menus, scripts, and assets over **HTTP**. You need a Linux host with Docker Compose and an existing DHCP server that you can configure for PXE.

1. Clone the repository and build the boot server image.

   ```sh
   git clone https://github.com/czjzpz/mPXE.git
   cd mPXE
   docker build -t mpxe:local .
   ```

   Set `image: mpxe:local` in `compose.yaml`, then start the service.

   ```sh
   docker compose up -d
   ```

   If you have access to `ghcr.io/czjzpz/mpxe:latest`, you can use the image already listed in `compose.yaml`. Sign in to GHCR if the package requires authentication. [Container setup](contrib/container/README.md)

2. Check the HTTP service on the boot host.

   ```sh
   curl -fsS http://127.0.0.1:8080/bootstrap.ipxe
   curl -fsS http://127.0.0.1:8080/boot.mpxe
   ```

   The first response should be an iPXE script that chains `/boot.mpxe`. The second should be the bundled Willow menu. From a client, use the server's reachable IP address.

3. Configure your DHCP server to provide the boot host's IPv4 address as the PXE **next-server** and select a boot filename for each client.

   | Client firmware | TFTP boot file | Network driver |
   | --- | --- | --- |
   | x86-64 UEFI | `mpxe.efi` | Standard mPXE driver set |
   | x86-64 UEFI | `snponly.efi` | Uses the firmware's SNP driver for the chainloaded interface |
   | Legacy x86 BIOS | `undionly.kpxe` | Uses the existing PXE firmware's UNDI driver |

   `ipxe.efi` is an alias for `mpxe.efi` in the container. Return the same next-server during the DHCP request made by the loaded firmware, since its embedded script uses that address to find the HTTP bootstrap.

4. Network-boot a test client. Select **Test script**. It should print `mPXE script volume is working` and open the interactive shell.

```mermaid
flowchart LR
    A["Client firmware"] -->|"DHCP: server and boot file"| B["Load mPXE over TFTP"]
    B -->|"HTTP"| C["bootstrap.ipxe"]
    C --> D["boot.mpxe"]
    D -->|"Selected entry"| E["Boot script or image"]
```

## Write a menu

Save this as `scripts/boot.mpxe` to try a minimal custom menu with the sample boot target.

```mpxe
#!mpxe
theme "willow"

menu {
  title "Network Boot"

  item "Test script" {
    boot "test.ipxe"
  }
}
```

Use `background` inside the menu for a PNG wallpaper and `icon` inside an item for a PNG icon. The `test` theme also displays an item's optional `description`. Relative paths resolve from the menu's URL, so a menu at `/menus/boot.mpxe` resolves `test.ipxe` to `/menus/test.ipxe`.

Use the arrow keys to navigate, Enter to boot, Esc to cancel, and F2 for diagnostics in graphical mode. Willow returns you to the same entry after you dismiss a boot error.

To load a menu manually from a graphical mPXE shell, substitute your boot server's URL.

```ipxe
dhcp
chain --autofree http://boot.example.org:8080/boot.mpxe
```

[File format, PNG limits, and examples](docs/mpxe-files.md) · [Willow example](contrib/gfx/willow.mpxe) · [Row menu example](contrib/gfx/structured.mpxe)

## Build firmware

On a Debian or Ubuntu x86-64 build host, install the toolchain and Pillow with FreeType support. From the repository root, run the following.

```sh
sudo apt-get update
sudo apt-get install build-essential binutils liblzma-dev perl python3 python3-pil
make -C src -j"$(nproc)" \
  bin-x86_64-efi/mpxe.efi bin-x86_64-efi/snponly.efi \
  bin/mpxe.pxe bin/undionly.kpxe
```

| Output under `src/` | Use |
| --- | --- |
| `bin-x86_64-efi/mpxe.efi` | x86-64 UEFI with the standard driver set |
| `bin-x86_64-efi/snponly.efi` | x86-64 UEFI chainloading through the firmware network driver |
| `bin/mpxe.pxe` | Legacy BIOS with the standard driver set |
| `bin/undionly.kpxe` | Legacy BIOS chainloading through the firmware network driver |

Graphics are enabled by default for these targets. Pass `CONFIG=` for a text-only build. Use `EMBED=../path/to/bootstrap.ipxe` to embed a script, with the path relative to `src/`. The container's embedded script is a ready example of configuring the network and chaining to a server. [Graphical build and command reference](contrib/gfx/README.md) · [Container bootstrap](contrib/container/bootstrap.ipxe)

GitHub Actions builds firmware for additional architectures and can prepare a draft release from a matching version tag. Check published releases for packaged ISO, USB, and netboot images. [Actions artifacts](https://github.com/czjzpz/mPXE/actions/workflows/build.yml) · [Releases](https://github.com/czjzpz/mPXE/releases) · [Release process](RELEASE.md)

## Deployment

| Setting | What to configure |
| --- | --- |
| Network | Compose uses Linux host networking. Keep UDP 69 and TFTP transfer ports reachable from the PXE clients, along with TCP 8080 for HTTP. The container relies on your existing DHCP service. |
| Menu files | Compose mounts `./scripts` read-only at `/srv/scripts`. The entire directory is served over HTTP. Keep credentials and private files outside it. |
| Entry point | `BOOT_SCRIPT` defaults to `boot.mpxe` and is relative to `/srv/scripts`. Edits to mounted files are served immediately. After changing `BOOT_SCRIPT`, run `docker compose up -d` to apply the configuration. |
| Versioning | Pin the image to a tested tag or digest for rollout. |
| Boot trust | The container's UEFI firmware is unsigned. Secure Boot requires a signature the client trusts. HTTP and TFTP in the sample setup do not authenticate boot content. Serve only reviewed payloads on a controlled network and remove the sample shell entry before rollout. |

Test a complete boot on each firmware type you intend to support before switching DHCP for a wider group. [Container configuration](contrib/container/README.md) · [Threat model](src/doc/threat_model.dox) · [Upstream Secure Boot guide](https://ipxe.org/secboot)

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Client never downloads the firmware | Check the DHCP next-server, the boot filename for the client's architecture, and TFTP reachability. |
| Firmware loads but the bootstrap fails | Check the next-server in the second DHCP response, client access to TCP 8080, and `docker compose logs mpxe`. |
| `.mpxe` is unrecognized or reports a line error | Confirm the graphical firmware build and a first line of `#!mpxe`. For a line error, inspect the braces, quotes, and field names near the reported line. |
| Menu falls back to text | The requested graphics mode or display backend may be unavailable. You can still select entries from the text console. |
| Wallpaper or icon is missing | Check the resolved asset URL, PNG dimensions, and size limits. The menu skips assets it cannot load. |
| Menu opens but an entry fails | Check the resolved `boot` URI, companion script, and image format. Press F2 in graphics mode to inspect diagnostics. |

[Menu troubleshooting](docs/mpxe-files.md#troubleshooting) · [iPXE error reference](https://ipxe.org/err)

## Development

| Path | Contents |
| --- | --- |
| [`src/`](src/) | Firmware source, drivers, build system, and self-tests |
| [`src/config/graphical/`](src/config/graphical/) | Configuration for graphical builds |
| [`src/image/mpxe_menu.c`](src/image/mpxe_menu.c) | Structured menu loading, asset loading, and boot handoff |
| [`src/hci/tui/gfx_ui.c`](src/hci/tui/gfx_ui.c) | Graphical rows, Willow tiles, and boot feedback |
| [`contrib/gfx/`](contrib/gfx/) | Graphical commands, example menus and assets, and the local HTTP test fixture |
| [`contrib/container/`](contrib/container/) | Boot server and embedded bootstrap |
| [`scripts/`](scripts/) | Example menu, boot script, and Compose content mount |
| [`docs/`](docs/) | Menu authoring guide |
| [`.github/workflows/`](.github/workflows/) | Firmware builds, test jobs, release packaging, and container publishing |

Build and run the graphical Linux self-tests from the repository root.

```sh
make -C src CONFIG=graphical EXTRA_CFLAGS=-DGFX_UI bin-x86_64-linux/tests.linux
./src/bin-x86_64-linux/tests.linux
```

For an interactive VM check, run `python3 contrib/gfx/serve.py` on the QEMU host. With QEMU user networking, chain `http://10.0.2.2:8000/willow.mpxe` from a graphical build, or use `structured.mpxe` at the same address for the row menu. [Fixture and local checks](contrib/gfx/README.md#local-checks) · [Build system](src/doc/build_sys.dox)

Report ordinary bugs with the revision, build target, firmware mode, and exact console output. Keep vulnerability reports private and follow the security reporting guide. Contributions need a human owner who can explain and verify the change. [Contributing](CONTRIBUTING.md) · [Security reporting](SECURITY.md) · [Changelog](CHANGELOG.md)

## Upstream and licensing

mPXE builds on upstream iPXE at commit `2a565762995e`. [Upstream repository](https://github.com/ipxe/ipxe) · [Base commit](https://github.com/ipxe/ipxe/commit/2a565762995e8c9267d9b883d257d79454b1adfa)

The source is generally GPL-licensed, with individual files carrying their own terms. The firmware's applicable licenses depend on the build target. For example, run `make -C src bin-x86_64-efi/mpxe.efi.licence`. Bundled Inter fonts have their own license. [Licensing overview](COPYING) · [GPLv2](COPYING.GPLv2) · [UBDL](COPYING.UBDL) · [Inter license](src/fonts/inter/LICENSE.txt)
