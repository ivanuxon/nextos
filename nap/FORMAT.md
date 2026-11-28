# NAP — Next Application Package (draft 0.1)

NAP is the planned native application package format for NextOS.

## Current status

The kernel parses and validates the embedded demo manifest (required fields, duplicate/unknown/empty keys, value lengths, version syntax, architecture, and safe relative entry path). The built-in manifest is kept identical to `nap/examples/hello/manifest.nap`; a unit test enforces that. It still does **not** read `.nap` files from storage, install applications, load executable files, resolve dependencies, or enforce package signatures. `nap list` and `nap info hello` are informational shell commands only.

## Proposed package layout

A future `.nap` package is planned as a container with:

- `manifest.nap` — UTF-8 metadata
- `bin/` — application executable(s)
- `assets/` — icons and other resources
- `LICENSE` — license text

## Manifest draft

Key/value UTF-8 text, one `key=value` pair per line:

- `format=NAP1`
- `name` — package identifier, lowercase ASCII and hyphens
- `version` — semantic version
- `architecture` — initially `x86_64` or `any`
- `entry` — path to the future application entry point
- `description` — short description

Limits and rules enforced by the parser:

- Lines end with LF or CRLF; blank lines are ignored; a line is at most 127 characters.
- Every key must appear exactly once; unknown keys are rejected. Keys are case-sensitive. The value is everything after the first `=`.
- `name`: at most 31 characters of `a-z`, `0-9` and single `-` (not at the start or end).
- `version`: `MAJOR.MINOR.PATCH`, decimal, no leading zeros.
- `entry`: at most 63 characters; a relative path of `A-Z a-z 0-9 _ - .` segments separated by `/`, with no empty, `.` or `..` segment.
- `description`: at most 95 characters, non-empty.

The dependency model, permissions, signature scheme, and executable ABI are not specified yet and must be designed before real package installation is implemented. The current parser is intentionally limited to the manifest text and does not imply that the referenced entry file exists.
