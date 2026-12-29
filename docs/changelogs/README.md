# MonkeyWars Changelogs

Each release has one page here, newest first.

- [MonkeyWars 1.1](1.1.md)
- [MonkeyWars 1.0](1.0.md)

## Template

Every page follows the MoTech changelog standard.

- [Changelog standard](https://github.com/MoAttic/MoTech/blob/main/docs/ChangelogStandard.md)
- [Changelog template](https://github.com/MoAttic/MoTech/blob/main/docs/templates/CHANGELOG.template.md)

## Sections

Every page has these headings in this order. A section or subsection with no entry holds the one line `None in this release.`

1. Highlights
2. Engine and Rendering: Engine, Rendering
3. Gameplay and Modding: Gameplay, Modding
4. Bug Fixes
5. Decomp Backport Findings: True Game Bugs, N64 Hardware Masking Tricks, Port-Only Fixes
6. Clean-Code Audit
7. Breaking Changes
8. Verification

## Decomp Backport Findings

- True Game Bugs are faults of the original game code that show on the console too.
- N64 Hardware Masking Tricks are faults of the original game code that the console hid and a native build exposes.
- Port-Only Fixes are faults that the native port introduced. The original code is correct.

Each finding stands in one of the three subsections and names the evidence that placed it there.

## Adding a Page

1. Copy the template to `docs/changelogs/` and name the file after the release number.
2. Replace every text in braces.
3. Add the page at the top of the list above.
