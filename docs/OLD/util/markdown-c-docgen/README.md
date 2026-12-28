# Markdown C documentation generator

The handwritten source is ordinary Markdown with optional `--` directives. libclang extracts C function signatures, parameter names/types, return types and source locations using a Bear compilation database. Python combines the two, checks them, generates reference pages, and creates VitePress navigation automatically.

Written in a deliberately procedural style: small modules, direct loops and conditionals, simple data classes with explicit constructors, PascalCase helper functions, no plugin framework or unnecessary inheritance.

## Get started

Use Python 3.10+ and a recent Node.js version (22+ recommended). In this directory:

```sh
python3 -m venv .venv
source .venv/bin/activate
pip install libclang
python build.py --strict
npm install
npm run docs:dev
```

`build.py` defaults to the tiny C example in `example/`, so you can test without your own project. `npm run docs:build` builds the previously generated pages into `docs/.vitepress/dist/`. Node.js is only required for the VitePress build/development server. The VitePress package is pinned to 1.6.4; commit your npm lockfile after installation. Run the Python generator again whenever definitions or the underlying C signatures change.

### Offline demonstration

```sh
python3 build.py --symbols example/symbols.json --strict
```

This uses a **manually prepared example symbol index**, not a live Clang scan. It demonstrates the complete pipeline downstream of the scanner with no external Python packages. The archive includes the resulting Markdown and sidebar. The sample functions are not the real current window-manager implementation.

## Use with your own project

From the project root, generate the compilation database with your normal build:

```sh
make clean
bear -- make debug
```

Put this generator in a subdirectory of that project. From the generator directory, run e.g.:

```sh
python build.py --compile-db ../compile_commands.json --root .. --source ../src --content content --output docs --strict
```

Adjust `--source` to match your source layout. Repeat it to include multiple source directories or explicit header files; omit it to accept declarations anywhere under the project root. The scanner parses the entire compilation database in sequence with its recorded include paths, defines and working directories, so generate the database for **one selected build configuration**. GCC-specific compiler flags that Clang rejects may require a Clang-compatible compile database. The scanner deliberately stops on Clang errors instead of trusting incomplete ASTs.

A successful live scan may be cached for authoring without loading Clang each time:

```sh
python build.py --compile-db ../compile_commands.json --root .. --save-symbols symbols.json
python build.py --symbols symbols.json
```

Regenerate the cache after code changes; stale caches defeat declaration validation.

## Handwritten syntax

Place `.md` files in `content/`. Each H1 introduces a symbol; H2 and deeper headings are ordinary Markdown. The directory (or filename for top-level files) supplies the section automatically. Do not put general guide pages in `content/`: put them directly under `docs/`, outside `reference/`.

````markdown
# focus

-- c?: Preferred client, or NULL for automatic selection.
-- see: focusrealize
-- modifies: Internal focus ordering.

Describe the behavior here. See [[focusrealize]].

## Example

```c
focus(c);
```
````

See `content/client.md` for a working example.

No return types, signatures or parameter types need to be authored. Use one H1 per documented function, or break different functions into different files.

| Directive | Meaning |
| --- | --- |
| `-- c: text` | Parameter description; nullability unspecified |
| `-- c?: text` | Explicitly permits NULL |
| `-- c!: text` | Explicitly forbids NULL |
| `-- returns: text` | Return value semantics |
| `-- requires: text` | Preconditions |
| `-- ensures: text` | Postconditions |
| `-- modifies: text` | Side effects |
| `-- frees: text` | Released resources |
| `-- ownership: text` | Ownership guarantees |
| `-- complexity: text` | Computational complexity |
| `-- warning: text` | Warning container |
| `-- note: text` | Additional notes |
| `-- see: focus, resize` | Related documented symbols |
| `-- since: 5.0.0` | Version introduced |
| `-- section: Internals/Clients` | Override inferred category |
| `-- internal` | Internal API |
| `-- deprecated` | Deprecated status |
| `-- experimental` | Experimental status |
| `-- thread-safe` | Explicit thread-safety claim |

Directives occupy one line. Long prose belongs in Markdown paragraphs. Use `-- param: requires: description` if a parameter is named `requires` (or another reserved directive name). `?` and `!` express a handwritten semantic guarantee, not something Clang can determine. Compiler extraction never infers memory ownership, side effects, nullability, complexity, or thread safety.

For static functions with a duplicate name use `# src/file.c::function`, and `[[src/file.c::function]]` in text. Source paths are relative to `--root`. `[[symbol]]` is an explicit reference: a nonexistent, ambiguous or undocumented target fails generation. Known `function()` mentions are linked automatically when uniquely documented; unresolved automatic mentions are left alone. The linker deliberately leaves existing ordinary Markdown links, inline code, and fenced code blocks alone. It is conservative and is not a full Markdown syntax parser.

## Files

- `model.py`: explicit `Parameter`, `Function`, `Doc` objects.
- `scanner.py`: Clang compilation database extraction. Includes function source-range extraction, preserving complex source declarators as written where supported by libclang.
- `parser.py`: grouped Markdown pages, custom directive parsing, fenced-code awareness.
- `registry.py`: deduplicate declarations, resolve ambiguous static names, bind docs to symbols.
- `validator.py`: directives and parameter validation. Unknown directives and invalid parameter names fail; missing descriptions and non-void return semantics warn (or fail with `--strict`).
- `renderer.py`: signatures, argument tables, warnings, links, semantic sections and sidebar JSON. Add new rendered fields here and register their names in `validator.py`.
- `build.py`: CLI and pipeline orchestration.
- `example/`: small independent C example and manually prepared offline symbol index.
- `docs/`: generated reference plus editable landing page, guides and VitePress configuration.

This initial implementation intentionally supports **functions only**, not structs, unions, enums or macros. The model/scanner/registry can be extended as needed. Only manually documented functions receive pages. Unknown symbols don't get autogenerated placeholder pages.

Generated reference pages have a marker. The renderer refuses to overwrite unmarked files, removes obsolete marked pages, and rewrites marked generated pages on every run. Do not edit the generated pages directly. Keep VitePress config and authored guides separate. Generation errors are checked before modifying reference pages. This is a simple local build tool, not a transactional editor for concurrent writers.

## Verification

```sh
python3 -m unittest discover -s tests -v
```

Includes eight passing dependency-free tests for parsing, symbol merging/ambiguity, invalid parameters and links, output protection, compile-command filtering, and example generation. The ninth test exercises a real Clang scan when libclang is installed. It was skipped in the provided environment because neither Clang nor its Python bindings were installed. The sample C code was syntax-checked using GCC. VitePress was not installed in the execution environment, so the frontend build was not verified. Use the supplied setup steps to run those checks locally.
