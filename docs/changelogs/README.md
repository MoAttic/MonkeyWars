# MonkeyWars Changelogs

The changelog of a release tells players what is new and what is fixed. The audit beside it holds the technical record. The newest release comes first.

- MonkeyWars 1.1: [changelog](1.1.md), [audit](1.1-audit.md)
- MonkeyWars 1.0: [changelog](1.0.md), [audit](1.0-audit.md)

## Templates

Both files follow the MoTech changelog standard.

- [Changelog standard](https://github.com/MoAttic/MoTech/blob/main/docs/ChangelogStandard.md)
- [Changelog template](https://github.com/MoAttic/MoTech/blob/main/docs/templates/ChangelogTemplate.md)
- [Audit template](https://github.com/MoAttic/MoTech/blob/main/docs/templates/ChangelogAuditTemplate.md)

## Changelog Sections

1. Highlights
2. Features
3. Performance, when a player notices a change
4. Balance, when a weapon, character or mode plays differently
5. Bug Fixes
6. Breaking Changes, when something no longer works

The text above the horizontal rule can be pasted into a public release post as it is.

## Audit Sections

1. Decomp Backport Ledger: True Game Bugs, Console Hardware Masking Tricks, Port-Only Fixes
2. Holistic Clean-Code Audit
3. Verification

## Adding a Release

1. Copy both templates to `docs/changelogs/` and name the files after the release number.
2. Replace every text in braces.
3. Point the link of each file at the other file of the release.
4. Add the release at the top of the list above.
