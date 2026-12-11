# Contributing to mPXE

## Report a bug

Describe what you were trying to boot, what happened, and what you expected.
Include the mPXE revision, build target, whether you used BIOS or UEFI, and the
exact error or console output. For menu problems, include a small `.mpxe` file
and any relevant boot script or asset paths. Remove credentials before sharing
files or logs. [mPXE issues][issues]

For vulnerability reports, follow the [security reporting guide](SECURITY.md).

## Send a change

Keep pull requests focused. Describe the change and how you verified it. For
firmware changes, include the targets you tested. Update the file format guide
if your change affects menu authors. Each submission needs a human owner who
has reviewed it and can explain the change. [mPXE pull requests][pulls] · [Writing `.mpxe` files](docs/mpxe-files.md)

For changes intended for upstream iPXE, follow its contribution and AI
submission policies. [Upstream contribution guide][upstream]

[issues]: https://github.com/czjzpz/mPXE/issues
[pulls]: https://github.com/czjzpz/mPXE/pulls
[upstream]: https://github.com/ipxe/ipxe/blob/master/CONTRIBUTING.md
