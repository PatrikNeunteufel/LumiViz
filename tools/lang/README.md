# Checks for the conversion of the code to English

These scripts prove that a step of the conversion changed only what it was meant to change. The plan is
`projects/apps/LumiViz/docs/core-services/Englische_Codebasis_Plan.md`; its names (K1, V1 …) are used here.

| Check | Command | What must be the same |
|---|---|---|
| all of them | `python tools/lang/selftest.py` | the checks themselves: a good change passes, a bad one is found |
| K1 | `code_diff.py --base <commit> --mode comments` | every token outside of comments |
| K2, K3 | `code_diff.py --base <commit> --mode names --map <file>` | every token after renaming by the map, every literal |
| K2, K4, K5 | `bindings.py --take before.json.gz`, later `--compare before.json.gz after.json.gz --map <file>` | the declaration each name refers to, shadowing, hidden members; no macro of Windows |
| R1 | `audit.py`, `audit.py --check` | nothing German is left |
| V1, V2, V3 | `snapshot.py <folder>` twice, then `snapshot_diff.py <before> <after> [--map <file>]` | texts of the interface, written files, identifiers |
| V4 | `<test program> -r=xml -d -o=run.xml`, then `tests_diff.py --take`, `--compare` | cases, results, number of checks |
| V6 | `images.py --take before.json`, later `--compare before.json after.json` | pictures of the presets, drawn without a graphics card; with `--gpu NVIDIA` on a graphics card |
| V4, V5 | `local_run.py <folder> --programs <build>/exec` | all tests with the whole pieces, the checksum of every sample, on this machine |
| V7 | `writers.py --take before.json`, later `--compare before.json after.json` | files written by the scripts under `asset/` |

Each script explains its options in its head. Exit code 0 always means "as intended".

## Rules

- A reference is never taken again to make a difference disappear. A wanted difference goes into `expected_changes.txt` (snapshot),
  `expected_tests.txt` (V4) or `expected_writers.txt` (V7), line by line with a reason; a case whose number of checks varies goes into `tests_varying.txt`, a picture that differs from run to run into `images_varying.txt`.
- Take both sides on the same kind of machine. Do not build while `bindings.py` runs: it reads files of the build.
- The snapshot opens no window and no menu on the screen and takes no focus. The program has to hand its menus to
  `lumi::ui::zeigeMenue`; a popup that opens by itself fails the case.
- `writers.py` needs a Python with numpy, scipy and Pillow (`--python`).

- On Linux `tools/ci/cloud_setup.sh` prepares everything `bindings.py` needs; use it with `--build out/build/linux-clang-release`.
  Facts taken on Linux and on Windows do not compare.
- `tools/ci/result.py` waits for the run of a pushed commit and fetches its result.
- On GitHub `tools/ci/` runs V1 to V4, V6 and V7 on Windows; the references are in `baseline/`.

## Renaming

`rename.py` renames by the tables in `names/`, one per step of the plan (B1 to B9): `python tools/lang/rename.py --names
names/B1.txt … --names names/B9.txt --places names/places.txt --facts base.json.gz --area projects/libs/AudioCore`. It always
gets all tables; `--area` says which declarations are due. Afterwards `--base <commit> --write-map <file>` writes the map for
`code_diff.py` and `bindings.py`; it stops when something changed that no table says. `baseline/map.txt` leads from the
state of the reference to the present one.

## What the checks do not see

- Text that a widget paints itself, and message boxes that need a certain state. K3 compares their literals in the source.
- Names behind `#ifdef` of another platform and in macros: `bindings.py` cannot resolve them, `code_diff.py` checks them
  against the map.
- Scripts listed in `NOT_RUN` of `writers.py`: they need the reference renderers or recordings from outside.

## Files

`lexer.py` (tokens of C++, CMake, Python, PowerShell, batch), `germanwords.py`, `words_de.txt` (built by `build_words.py`
with `spell_words.ps1`), `windows_macros.txt` (built by `bindings.py --macros`). Taken over from UART and extended.
