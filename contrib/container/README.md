# mPXE container

The container provides graphical x86-64 UEFI and PC BIOS firmware via TFTP,
and serves your menu, scripts, and assets via HTTP. It does not run DHCP.

1. Copy `compose.yaml` and the `scripts` directory to your Linux PXE server.
   The published image is `ghcr.io/czjzpz/mpxe:latest`; if using a fork,
   change the image name to your repository's GHCR package. The package must
   be publicly visible or you must authenticate to GHCR before pulling it.
2. Edit `scripts/boot.mpxe` and add your `.ipxe` scripts and assets under
   `scripts/`. Set `BOOT_SCRIPT` in Compose to a path relative to that
   directory if you want a different entry file. Changes to mounted files are
   served immediately; restart the container after changing `BOOT_SCRIPT`.
3. Run `docker compose up -d`. The directory is mounted read-only and served
   at `http://<server-ip>:8080/`. The complete directory is visible to clients.
4. Configure your existing DHCP server to return this server's IPv4 address as
   the PXE next-server (DHCP option 66 / boot-server address) and choose the
   boot filename according to client architecture: `mpxe.efi` (x86-64 UEFI),
   `snponly.efi` (x86-64 UEFI using firmware network drivers), or
   `undionly.kpxe` (legacy BIOS). The embedded bootstrap repeats DHCP and
   uses its next-server address to fetch `/bootstrap.ipxe` on TCP port 8080.
   Make sure the same next-server is supplied to that second DHCP request.
   Existing DHCP configurations can still request `ipxe.efi`.

The host must allow UDP 69 and the TFTP transfer ports, plus TCP 8080, and
must not have another service using those ports. Host networking is intended
for Linux. For an existing iPXE installation, chain
`http://<server-ip>:8080/bootstrap.ipxe` directly. The firmware is unsigned;
Secure Boot needs a signature trusted by the client. Review and protect the
boot network and served files: HTTP and TFTP do not authenticate boot content.

To build locally, run `docker build -t mpxe:local .` from the repository root
and change the Compose image to `mpxe:local`. The GitHub workflow builds on
pull requests and publishes to GHCR on default-branch pushes, version tags,
and manual runs; `latest` follows the default branch. Repository package write
permissions must be enabled for publishing.
