# Releasing mPXE

The Build workflow can prepare a draft GitHub release for a `v*` tag. The tag
must match the version in `src/Makefile`, and the changelog must contain a
section for that version. [Build workflow][workflow]

1. Set `VERSION_MAJOR`, `VERSION_MINOR`, and `VERSION_PATCH` in `src/Makefile`.
   Clear `EXTRAVERSION` for the release build.
2. Add a version section such as `## [v1.2.3] YYYY-MM-DD` and a matching
   release link in the [changelog][changelog]. Commit the changes.
3. Tag the commit with the matching version and push it to the mPXE remote.
   These commands assume the remote is named `mpxe`.

   ```sh
   git tag v1.2.3
   git push mpxe v1.2.3
   ```

4. Review the draft's notes and artifacts when CI succeeds, then publish it.
   [mPXE releases][releases]
5. Set `EXTRAVERSION` back to `+` for development builds.

The workflow packages standard firmware builds under the inherited filenames
listed in the [release notes template][template]. Build the graphical firmware
locally using the [graphical build instructions][graphical]. The signing job
uses a test certificate unless a signing configuration is supplied. UEFI
Secure Boot requires the system to trust the signer.

[changelog]: CHANGELOG.md
[graphical]: contrib/gfx/README.md#build
[releases]: https://github.com/czjzpz/mPXE/releases
[template]: RELNOTES.tmpl.md
[workflow]: .github/workflows/build.yml
