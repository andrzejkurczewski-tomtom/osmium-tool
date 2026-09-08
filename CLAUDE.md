# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

`osmium` is a single C++14 binary with subcommands (`osmium cat`, `osmium extract`, …) for working
with OpenStreetMap data, built on the header-only libosmium library. This repo is a TomTom fork of
[osmcode/osmium-tool](https://github.com/osmcode/osmium-tool) v1.15.0. The fork's changes (see
"Fork changes" below) are all in `extract`: two additional strategies selecting ways by their
**first node** plus per-extract tag filters, and a dependency on a **patched libosmium** that removes
the OSM string length limit (`max_osm_string_length`, 1024 bytes in stock libosmium). Branches are
named after Jira tickets (`NDSENG-*`, `OM2NDS-*`);
commit subjects carry the ticket as `[OM2NDS-2892] …`. Keep code C++14-compatible.

## Build

### Reference build: Singularity container

The binary that is actually used is built from `osmium_container_definition.sif`:

```sh
sudo singularity build osmium.img osmium_container_definition.sif
singularity exec osmium.img osmium extract --config extracts.json input.osm.pbf
```

What the definition does: Ubuntu, apt build deps, protozero v1.6.3, and libosmium from
`alexeisolodovnicov-tomtom/libosmium` pinned to commit `630fadee` ("Remove OSM string limit", a
one-commit patch on top of libosmium 2.20.0 that deletes the `max_osm_string_length` checks in the
object builder and PBF decoder), then a plain `cmake` + `make` (RelWithDebInfo) into
`/work/osmium-tool-build`, which is on the container's `PATH`. The source tree is deleted from the
image after the build, pandoc is not installed (no man pages, so `osmium help <cmd>` does not work
inside the container), and tests are compiled but not run. When the libosmium pin changes, this
file is the only place to update it.

Commit `630fadee` is not reachable from any branch or tag of that libosmium fork (its parent is on
`master`, the commit itself is dangling), which is why the definition runs `git fetch --depth 1
origin <sha>` before `git checkout <sha>`. This relies on GitHub still serving the dangling object;
a branch or tag in the libosmium fork pointing at the commit would make it durable.

### Local build (development loop)

Dependencies: libosmium ≥ 2.17.0 and protozero (both header-only, looked up first in sibling dirs
`../libosmium` and `../protozero`, see `cmake/FindOsmium.cmake`), Boost program_options, bz2, zlib,
expat, optionally LZ4 (`-DWITH_LZ4=OFF` to skip) and pandoc (man pages). RapidJSON is vendored in
`include/`. For parity with the container, check out the TomTom libosmium fork at the pinned commit
as `../libosmium` (fetch it by SHA, see above). Stock libosmium compiles too, but at runtime its
object builder throws `std::length_error` and its PBF decoder throws `osmium::pbf_error` on any
tag key/value, member role or user name longer than 1024 bytes.

```sh
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Dev   # Dev = -O3 -g plus strict warnings turned into errors (upstream CI setting)
make                              # default build type is RelWithDebInfo (what the container uses)
```

A Dev build currently fails on the fork's `extract_bbox.cpp` (unused `tags` parameters); add
`-DCMAKE_CXX_FLAGS=-Wno-error=unused-parameter` to keep `-Werror` for everything else. libosmium and
protozero can live anywhere if passed as `-DOSMIUM_INCLUDE_DIR=… -DPROTOZERO_INCLUDE_DIR=…`.

Run the built tool via the wrapper `build/osmium` (not `build/src/osmium`) — it sets `MANPATH` so
`osmium help <cmd>` finds the freshly built man pages.

Optional CMake targets, only present if the tool was found at configure time: `make clang-tidy`
(config in `.clang-tidy`, with rationale for each disabled check), `make cppcheck`, `make iwyu`
(mapping in `iwyu.imp`). `-DWITH_EXTRA_TESTS=ON` adds an install-file-list check.

## Tests

```sh
cd build && ctest --output-on-failure      # everything
ctest -R '^extract-'                        # all golden-file tests of one command (names are <dir>-<name>)
ctest -R extract-simple                     # one golden-file test
ctest -R unit_tests                         # the Catch2 binary
build/test/unit_tests "cat"                 # one Catch2 TEST_CASE; run from the repo root (fixtures are relative paths)
build/test/unit_tests -l                    # list test cases
```

Two test kinds:

- **Golden-file tests** (`test/<cmd>/CMakeLists.txt`): `check_output(<dir> <name> "<osmium args>" <reference> [return_code])`
  runs `osmium` with CWD `test/`, requires an **empty stderr** (set env `osmium_cmake_stderr=ignore`
  on the test to allow it), the given exit code (default 0), and a byte-identical stdout vs the
  reference file. On failure the actual output is at `build/test/<dir>/cmd-output-<name>`. Use
  `--generator=test`, `--no-progress` and `--output-header=xml_josm_upload=false` in test commands
  so output is deterministic. `check_output2` runs two commands sharing a scratch dir (see
  `test/renumber`). `check_output_file` compares a file the command created inside a wiped scratch
  dir instead of stdout (see the `--write-counts` tests in `test/extract`). `do_test` regex-matches
  stdout (used for help/version).
- **Catch2 v2 unit tests** (`test/*/test_setup.cpp`, `test/*/test_unit.cpp`) compiled into one
  `unit_tests` binary together with all command sources. `test_setup.cpp` files construct a command
  and exercise `setup()` argument parsing only; `test_unit.cpp` files test helpers directly.
  Register new files in `ALL_UNIT_TESTS` in `test/CMakeLists.txt`.

Every command automatically gets a `help_cmd_<cmd>` test checking `osmium <cmd> -h` prints
`Usage: osmium <cmd> … OPTIONS:`. Fixture files (`.osm`, `.opl`, `*-result.txt`, …) have CRLF
conversion disabled via `.gitattributes`; add new fixture extensions there if needed.

The fork's two strategies have **no tests yet**. When adding golden-file tests for them, note that
`parse_tags_filters()` in `command_extract.cpp` prints one `Added rule: …` line per configured tag
filter to **stdout**, so a config with `include_tags`/`exclude_tags` cannot be tested with output
to stdout unless that print is moved to `m_vout` or stderr.

More extensive libosmium I/O round-trip tests: `make -f build/test/io/Makefile` (see header of
`test/io/Makefile.in`).

## Formatting and style

- `./fix-formatting.sh` runs astyle (`--style=java --indent-namespaces --indent-switches --pad-header`)
  over top-level `src/*pp` only. Upstream used an older astyle; version 3.6 reformats nearly every
  file, so run astyle on the files you changed and drop any hunks outside your own. 4-space indent,
  `m_` prefix on members, `override final` on virtuals, `// IWYU pragma:` comments where needed.
- Include order in every file: own header, other project headers, `<osmium/…>`, `<boost/…>`,
  standard headers — each group alphabetized and blank-line separated.
- Every `.cpp`/`.hpp` starts with the GPL header block (copy from any existing file).
- Argument problems are reported by throwing `argument_error` (`src/exception.hpp`) from `setup()`;
  `main.cpp` catches, prints and maps to exit codes 0 = ok, 1 = run error, 2 = usage/fatal.
- Document user-facing behavior in the command's man page (`man/osmium-<cmd>.md`); the fork's
  strategies and config keys are documented there. `CHANGELOG.md` is upstream's and the fork has not
  been adding to it.

## Architecture

### Command framework (`src/cmd.hpp`, `src/main.cpp`, `src/commands.cpp`)

`main.cpp` derives the command name from the first argument (or from `argv[0]` when invoked as
`osmium-<cmd>`), asks `CommandFactory` (populated by `register_commands()` in `commands.cpp`) for a
`Command`, then calls `setup(args)` and, if it returns true, `run()`.

`Command` (abstract) contract:

- `setup(args)` parses options with boost::program_options and **must not open files or do work**.
  Returns false when the work is already done (e.g. `--help`).
- `show_arguments()` prints the parsed configuration in `--verbose` mode via `m_vout`.
- `run()` does the work; returns false on error.
- `name()` / `synopsis()` feed `-h` output and the `help_cmd_*` tests.

Reusable pieces mixed into concrete commands: `with_single_osm_input` / `with_multiple_osm_inputs`
(input file(s) + `-F`), `with_osm_output` (`-o`, `-f`, `-O`, `--generator`, `--output-header`,
`--fsync`), and the convenience bases `CommandWithSingleOSMInput` / `CommandWithMultipleOSMInputs`
which add TTY-aware `display_progress()`. Common option groups come from `add_common_options()`,
`add_single_input_options()`, `add_multiple_inputs_options()`, `add_output_options()`; object-type
filtering from `setup_object_type_nwr[c]()`; `--clean` from `OptionClean`. `command_cat.cpp` is
the minimal reference implementation of all of this.

### Adding a command

1. `src/command_<name>.hpp/.cpp` (class `Command<Name>`).
2. Add `<name>` to `OSMIUM_COMMANDS` in the root `CMakeLists.txt` — the source file name is derived
   from it (dashes → underscores, `command_` prefix), and `test/<name>/CMakeLists.txt` is picked up
   automatically if present.
3. Register in `src/commands.cpp` with its one-line description (shown by `osmium help`).
4. `man/osmium-<name>.md` plus an `add_man_page(1 osmium-<name>)` line in `man/CMakeLists.txt`, and
   the entry in `man/osmium.md`. Man pages are pandoc Markdown; shared option sections are pulled
   in with `@MAN_COMMON_OPTIONS@`, `@MAN_INPUT_OPTIONS@`, `@MAN_OUTPUT_OPTIONS@`,
   `@MAN_PROGRESS_OPTIONS@`. `osmium help <cmd>` just execs `man osmium-<cmd>`.
5. `zsh_completion/_osmium`.

### `extract` (`src/extract/`)

`CommandExtract` builds a list of `Extract` objects (`ExtractBBox` / `ExtractPolygon`, each owning
its output writer and answering `contains(location)`), from `--bbox`, `--polygon` or a JSON config
file (`parse_config_file()`). Polygon sources are parsed by `geojson_file_parser`,
`poly_file_parser`, `osm_file_parser`. The actual work is delegated to an `ExtractStrategy` chosen
by `make_strategy()` in `command_extract.cpp`: upstream `simple`, `complete_ways`,
`complete_ways_with_history`, `smart`, plus the fork's `complete_ways_by_first_node_and_tags` and
`smart_by_first_node_and_tags`. New strategy `.cpp` files must be added to `OSMIUM_SOURCE_FILES` in
the root `CMakeLists.txt`.

Each strategy lives in its own namespace with a per-extract `Data` struct (ID sets) and one class
per input pass (`Pass1`, `Pass2`, …) deriving from the CRTP template `Pass<TStrategy, TChild>` in
`strategy.hpp`. `Pass` streams the input and calls the child's `node/way/relation` hooks once per
object and `enode/eway/erelation` once per (object, extract) pair; a child overrides only the hooks
it needs. `ExtractData<Data>` wraps `Data` and forwards `contains()`, `has_matching_tags()`,
`has_conflicting_tags()`, `write()` to the owning `Extract`. Strategy-specific options arrive via
`-S key=value` as an `osmium::Options`. Strategies read the input file 2–3 times and therefore
refuse STDIN.

### Fork changes

- **`*_by_first_node_and_tags` strategies** are copies of `complete_ways` (2 passes) and `smart`
  (3 passes) with a different way-selection rule in `Pass1::eway`: a way is selected when its
  **first node** is inside the extract *and* it has no conflicting tags, **or** when it has matching
  tags — versus upstream, which selects a way when *any* node is inside. Everything else
  (relation handling, `-S relations=false`, `-S types=…`, `-S complete-partial-relations=…`) is as in
  the upstream counterpart.
- **Tag filters on `Extract`.** Two virtuals were added: `has_matching_tags(tags)` (all
  `include_tags` rules must match) and `has_conflicting_tags(tags)` (any `exclude_tags` rule
  matches). Only `ExtractPolygon` carries filters; `ExtractBBox` returns false for both, and the
  `--polygon` command-line path passes empty filter lists. Filters are configured **only** through
  the JSON config file, per extract, as `"include_tags": [...]` / `"exclude_tags": [...]` with rule
  forms `key`, `key=value`, `key!=value` (parsed by `get_tag_matcher()` in `util.cpp`). Note the
  vacuous case: with no `include_tags`, `ExtractPolygon::has_matching_tags()` returns true for every
  way, so the `*_by_first_node_and_tags` strategies select **all** ways of a polygon extract
  unless at least one `include_tags` rule is configured.
- **Polygon band rounding** in `ExtractPolygon`'s constructor uses ceiling division for `m_dy`
  (fixes an assertion on some GeoJSON inputs).
- **`--write-counts`** (NDSENG-8765): `Extract` counts every item passing through `write()` in an
  `ObjectCounts`. `CommandExtract::run()` removes a stale counts file when each output is opened and
  writes `<output>.counts.json` for every extract once all output files are closed. STDOUT outputs
  are rejected with the option set.
- **Patched libosmium** (see Singularity section): required for input with strings longer than
  libosmium's 1024-byte limit; nothing in this repo references the patch, so it is purely a build
  dependency.

### `export` (`src/export/`)

`CommandExport` reads the input (with an area assembler for multipolygons), and `ExportHandler`
decides per object, using the linear/area `Ruleset`s from the JSON config, whether to emit a point,
linestring or polygon. Output formats implement the `ExportFormat` interface (`node/way/area/close`)
— currently `json` (GeoJSON / GeoJSON-seq), `pg` (PostgreSQL COPY text), `spaten`, `text`. Shared
attribute/tag options are in `options.hpp`; `ExportFormat::add_tags()` applies the tag filter and
drops tags colliding with configured attribute names. Default config is
`export-example-config/default-config.json` (also embedded into the man page).

### Version

`src/version.cpp.in` is configured by CMake with `PROJECT_VERSION` (root `CMakeLists.txt`) and
`git describe`; the fork has kept upstream's 1.15.0.
