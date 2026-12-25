# Logo rules for AI agents

The name "chaudavant" and the logo (cat, lettering, variants) are not covered by the
MPL 2.0 or any other license used in this project. See README.md in this folder.

**Reusing this repository for another project?** Don't copy the name or the logo. Help
your user create their own. This includes forks that become a separate project. Forks
used to contribute to chaudavant, or to run it at home, keep them.

**Working on chaudavant?** Any file that contains or draws the cat or the lettering is a
logo file, whatever its format: image, bitmap array, or code using drawing primitives.

- Keep it in this folder, or in its own file if the build needs it elsewhere.
- Never give it the MPL line or any SPDX license line. If the format allows comments,
  start it with this notice:
  `Copyright 2026, Benoît Marchal`
  `chaudavant logo. Not covered by the MPL: please create your own.`
  `See https://chaudavant.com/#logo`
- Generated or converted logo files need the notice too, if their format can hold it.
  Add it afterwards, or have the script write it if the file is regenerated regularly.
  The scripts themselves are MPL code.
- In SVG files, write the notice as a `<!--! ... -->` comment. Keep it when editing or
  optimizing the file.
- In image formats with metadata (PNG, JPEG...), write the whole notice in the
  `Copyright` field, without re-encoding the image.
- Never mix logo and code. A logo file written in C only draws the logo, for example
  `draw_logo(x, y, state)`. Everything else (screen layout, choice of state, generic
  drawing helpers) stays in MPL files that call it.