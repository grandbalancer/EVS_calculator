# CLAUDE.md

Guidance for Claude (any model) continuing this project. State as of 2026-12-03: ЭВС data complete and verified; Qt-free C++ core built and tested on the Mac (102 tests green): data loader, ЭВС textbook solver, general circuit solver, `Network` graph, scheme recognition, «что исправить» advice, `.evs` files, reverse-mode layout, standard charges (17, with dimensions and effect tables) and their choice, tab 2 calculation (`pd/structures.h`, all 25 golden cases pass) and its charge layouts (`pd/drawing.h` model + SVG, `pd/structure_drawing.h`); tab 2 (structures) data prepared and its method passport approved 2026-12-10; tab 3 (soils) data, 15 golden cases and a draft passport prepared 2026-12-10 (`grunty.json`, `docs/methods/grunty.md`, open questions in `docs/questions.md`); tab 3 core part 1 done (`pd/soils.h`: formulas (30)-(56), Table 24, single throw charges, external charges, camouflet, safety zones, stone throwing, boulders, pot shots, boreholes, cavity boreholes; `pd/soil_drawing.h`), groups of charges, loosening and means of initiation wait for the answers; app layer without Qt: calculation reports (`pd/report.h`, HTML for a browser and QTextDocument), `.pdz` project files of tabs 2-3 (`pd/project.h`), choice lists for the forms (`pd/choices.h`), user elements layer (`pd/user_layer.h`); picture of an ЭВС network for reports (`pd/evs_drawing.h`, `drawEvs`) and the report of a drawn network (`reportNetwork`: recognised scheme → textbook verdict, any network → circuit shares, else "вне методики"); no Qt app yet (Qt not installed).

**Read order:** this file → `docs/data_digest.md` (all ЭВС data in one page, generated) → `docs/methods/evs.md` (method passport, approved) → `PLAN.md` (architecture, roadmap, proposals) only when needed. `README.md` describes the app for the user.

## Project

A standalone offline desktop app for Windows 7 SP1+ with a minimalist Russian UI. Three tabs: (1) electric blasting network (ЭВС) editor and calculator, with a reverse mode that draws a network from entered parameters; (2) charge calculation and 2D layout for structures; (3) the same for soils and rock. Everything comes from cited sources. **No game integration, no network access**; the user's future game project is unrelated, ignore it.

## Language

- Talk to the user in Russian. `README.md`, `PLAN.md`, `docs/*.md` are in Russian.
- Code, identifiers, comments, commit messages, this file: English. UI strings Russian, wrapped in `tr()`.
- The folder is `проект взрыное дело` (sic). Always quote paths.

## Content and safety rules

The domain is military demolition. Work at the software-engineering and reference-tool level.

- Only formulas, tables and values transcribed from a cited source. Primary: the three PDFs in the root and the original RPR-69 scan. Open sources (standards, textbooks, manuals) may fill gaps (user permission 2026-11-15): register in `data/builtin/books.json` with `url`/`accessed`, cite a `locator`, prefer two agreeing sources. Never write explosive-effect formulas, charge masses, material constants or explosive data from model memory.
- Book errors are fixed and the correct value is used; keep the printed value (`corrections` in data, `book` in golden cases) and log it in `docs/errata.md`.
- Every record has `sources` and a `status` (`verified` by the user, `checked`, `transcribed`, `conflict`, `derived`). The UI shows everything that is not `verified` as unverified, and `conflict` distinctly. Only the user's confirmation sets `verified`.
- Nothing beyond the sources (new weapons data, optimising effects): ask the user. Do not pass CAPTCHAs or bot checks, do not download from file-sharing aggregators; ask the user.
- Anything missing from the books or looking wrong: write a question to `docs/questions.md` with full context (where, what is printed, why it is a question, what other sources say, options, current default) and search open textbooks online (user request 2026-12-10). Nuclear charges (RPR art. 158, Table 25) are out of scope.
- An earlier session's first answer was cut off by a safety classifier. If it happens, continue with the non-sensitive layers (architecture, UI, data pipeline), keep outputs short and source-traceable.

## Decisions (do not re-ask)

- C++17, Qt 5.15.2 (last Qt for Win7), Qt Widgets + QGraphicsView, CMake, MinGW 8.1 32-bit, `_WIN32_WINNT=0x0601`, no OpenGL, Inno Setup + `windeployqt`.
- Develop on macOS; Windows build and UI check on the user's Win10/11. Real Win7 smoke test is a release blocker (no Win7 machine yet).
- `core/` is Qt-free C++17, testable on the Mac. Pure functions return `Result + CalcTrace` (formula, substitution, result, source).
- ЭВС editor: free canvas, grid snapping, length and resistance above each wire. Reverse mode draws only with complete data. Charge layouts: 2D plan and section with dimensions.
- v1 extras: save/open network files, PNG/PDF export, print, user-defined elements.
- Order: ЭВС, then structures, then soils. Specs for tabs 2-3 received 2026-12-03: `docs/specs/konstruktsii.md`, `docs/specs/grunty.md` (originals in `docs/original/specs/`). Scope: RPR-69 printed pp. 120-155 and 156-197, Практикум sheets 18-43 and 61-83; buildings and bridges are out of scope.
- Only Claude maintains the code: simple code, data in files, many tests. Light theme, Russian only. No mines.
- Both source-machine sets are included (RPR-69 legacy and 2019 textbook), confirmed 2026-12-10.
- Git: GitHub repository `grandbalancer/EVS_calculator` (public since the user switched it, confirmed 2026-12-10), remote `origin` over SSH, branch `main` (2026-11-15). Commit and push only when the user asks. Never commit `tmp/`, `sources/` or the book PDFs (`.gitignore`).

User decisions 2026-12-10 (answers to the question list):
- Tab 2: holes by contact charges always ×3; Table 22 thickness between rows → nearest smaller row; Table 22 row 0,90 kept as printed, flagged "спорное"; exact π; water-filled pipe ×4; stumps (art. 138) excluded; standard factory charges next, with their dimensions for the 2D layout and cumulative penetration vs stand-off.
- Charges are calculated in TNT only, tabs 2 and 3: no ×0,75 / ×1,20 explosive power factors, and plastite charges are calculated as TNT too (plastite-only rules of RPR ch. IV are reference only; golden steps using them carry `not_in_program`).
- Tab 3: all kinds of work in scope; safety zones may come from anywhere in RPR-69 and the Практикум (tell the user the page); spec formulas only after checking the book page.
- Project: cloud Windows build via GitHub Actions (`.github/workflows/build.yml`: core + tests with MinGW 8.1 32-bit from aqtinstall, macOS clang, data validator; first run 2026-12-10: Windows MinGW 8.1 and macOS green, the data job failed only on the git-ignored photos, fixed: a missing `sources/` is an info); install Qt 5.15.2 with aqtinstall on the Mac; ЭД-8-Ж cold resistance shows both values flagged.
- Mines are NOT in the program: only charges used for demolition work. If data on such charges is insufficient, the user will send a handbook.
- Win7 check: left to Claude. Plan: a Windows 7 SP1 VM in UTM on the Mac at stage 8 (the user provides the installation image); not needed before then.

User decisions on the ЭВС method (2026-11-15):
- СПП-2 75 Ом/км is the loop of both cores (RPR Table 5 confirms 37,5 per core).
- Wire margin (default ×1,125, RPR art. 121/123: 10-15 %) only when the user switches it on, separately for main and section wires.
- Accumulators: I_src is the 10-hour current as in RPR art. 117 (alkaline: 8-hour; 6СТ-75/190: C10/10). Starter current is reference only.
- Machine tables without a detonator type (vzd2019 3.1, 3.2, ПМ-4 text) apply to ЭДП, as in the Практикум.
- Mixed network: RPR art. 113 formula (8).

## Architecture (details in PLAN.md section 3)

UI (Qt Widgets) → application (projects, undo/redo, export, user elements) → core (domain, calc, drawing) + data (built-in JSON, user layer in `%APPDATA%`). Two ЭВС solvers: the textbook-method solver gives the verdict; a general circuit solver gives per-detonator currents and handles topologies outside the method, labelled "вне методики". One `Network` graph for editor and reverse mode; one `Drawing` model for tabs 2-3.

## Repository map

```
data/builtin/   books, detonators, wires, sources, evs_method, konstruktsii, charges, grunty (.json): SOURCE OF TRUTH, loaded by the app
data/schema/    catalog.schema.json
data/draft/     manual/*.csv (hand transcriptions), tables/*.csv (extracted): cross-check input for the validator
tests/golden/   evs_cases.json (8), source_sizing_cases.json (4), prakt2023_tasks_1_4.json (20 variants), konstruktsii_cases.json (25 cases, 52 steps), grunty_cases.json (15 cases, 69 steps)
docs/           data_digest.md (generated), methods/{evs,konstruktsii,grunty}.md, specs/ (tab 2-3 specs), errata.md, questions.md (open questions with context), original/ (never edit)
tools/          extract.py, manifest.py, pdfq.py, validate_data.py, digest.py, fix_reference_xlsx.py
CMakeLists.txt  top level: core + tests (PD_BUILD_APP=OFF until Qt is installed)
core/           Qt-free C++17 library pd_core: include/pd/{json,catalog,trace,source_sizing,evs,network,circuit,recognize,advise,evs_document,evs_drawing,charges,structures,drawing,structure_drawing,soils,soil_drawing,report,project,choices,user_layer,io}.h, src/
tests/core/     C++ tests (own tiny harness test.h, no third-party code): JSON, catalog, golden ЭВС and source sizing, Практикум 1.4 smoke, circuit vs textbook cross-check
sources/        web/RPR-69_sappers_org.pdf (original scan), photos/ (user's photos p. 84-85)   [git-ignored]
tmp/            page renders, review.html, cut PDFs, raw text, one-off scripts                 [git-ignored]
*.pdf (root)    the three source books                                                         [git-ignored]
planned: app/ installer/   (build/ is the git-ignored CMake tree)
```

## Commands

- `cmake -S . -B build && cmake --build build -j 8 && ./build/tests/core/pd_core_tests [filter]` (or `ctest --test-dir build`): build and run the core tests. Must pass before any commit touching `core/`, `tests/` or data.
- `python3 tools/validate_data.py`: schema, citations, raw-vs-number, cross-check with drafts, recompute golden cases, digest freshness. Must pass before any commit touching data.
- `python3 tools/digest.py`: regenerate `docs/data_digest.md` after any JSON change.
- `tools/.venv/bin/python tools/extract.py all|tables|sections`: CSVs to `data/draft/tables/`, everything else to `tmp/` (`tmp/review.html` is the user's side-by-side check page).
- `tools/.venv/bin/python tools/pdfq.py info|find|text|cut|gaps <pdf> ...` (sheets start at 1).
- Setup: `python3 -m venv tools/.venv && tools/.venv/bin/pip install -r tools/requirements.txt` (PyMuPDF pinned to 1.24.14; 2.x pulls onnxruntime). macOS has no `timeout`.

## Sources

| id | File | Notes |
|---|---|---|
| `rpr69` | `RPR-69.pdf` (403 sheets) | Partly retyped edition, garbled OCR digits, empty sheets 23, 59, 99…, pages 82-83 and 102-113 missing. Retyping errors exist (Table 11, Table 15 unit) |
| `rpr69s` | `sources/web/RPR-69_sappers_org.pdf` (233 sheets) | Original 1969 scan, image-only, **two printed pages per sheet**: cite sheet + locator with the printed page. Renders `tmp/pages/rpr69s_sheet<N>_<L|R>.png`. Wins over `rpr69`. Missing p. 84-85 |
| `rpr69p` | `sources/photos/*.webp` | User's photos of p. 84-85 (Tables 14, 15) |
| `vzd2019` | `Uchebnik_po_VZD_3__2019_polny.pdf` (459) | Born-digital, printed page = sheet; read formulas from images |
| `prakt2023` | `Praktikum_Vzryvnoe_delo_2023.pdf` (121) | Excerpt; worked problems contain arithmetic errors |
| `konspekt2021` | `pdfcoffee.com_-69-3-pdf-free.pdf` | Anonymous lecture notes, not RPR-69. Secondary only; do not use its charge or mine chapters |
| web | see `books.json` | ГОСТ 2190-77, ИР 3012165-0302-94, БГТУ battery textbook, Лукьянов «Взрывные работы», ПГУПС slide |

Cite PDF sheets, never printed pages (except `rpr69s`/`rpr69p` locators). The mines handbook is not provided.

Locations for tabs 2-3: see the source tables in `docs/specs/*.md`. RPR original scan: printed page p is on `rpr69s` sheet p/2 (even = left half, odd = right) in this range; sheets 72, 89, 96 have no page numbers (inserts or full-page figures). The retyped `rpr69` lacks printed pp. 159-163 and 174-175 (Tables 24, 25, 28). Standard charges are in `charges.json` (textbook tables 1.5-1.15 on sheets 62-101, RPR-69 Tables 1-2 on `rpr69s` sheet 13 left, printed p. 24, printed sideways); hand transcriptions in `data/draft/manual/` override the OCR drafts in `data/draft/tables/vzd2019_t1_*.csv`. Tables 1.16-1.17 (ЗЗ-1, ВЗЗ-2) are incendiary and left out. Spec formulas in `docs/original/specs/Grunty.md` are unverified until checked against the book page.

Working economically: never read whole books; `pdfq.py find` to locate, read single page images; transcribe scans by hand into `data/draft/manual/*.csv`; do not trust RPR text-layer digits.

## Traps

Full list in `docs/errata.md`. Wire resistance basis (per core vs per wire, single-core lines count both ways) is the main 2× error source; it is handled by `cores` + `r_basis`. Table 3.2 is titled КПМ-3 but is КПМ-1А. ЭД-8Э/ЭД-8Ж share one column; ЭД-8-Ж cold resistance is a `conflict` (unused in the calculation). ЭДЗД/ЭДКЗ have no electrical data. Decimal comma and point are mixed. For tab 2: Table 1.6 has "2,5…2,5" (kept, `conflict`; the choice takes the next row).

## Open items (waiting for the user)

1. User check of the standard charges transcribed from the RPR scan only (СЗ-1, СЗ-3, СЗ-6м, КЗ-2: status `transcribed`); `docs/methods/konstruktsii.md` section 10.
2. Answers to `docs/questions.md` Г-1…Г-13 (tab 3) and approval of `docs/methods/grunty.md`.
3. A Windows 7 SP1 installation image for the UTM VM at stage 8.

## Next steps

Done (2026-12-03): CMake skeleton, `pd_core` (JSON reader, catalog loader with SI conversion, `CalcTrace`, ЭВС textbook solver `solveEvs`, source sizing), tests reading `tests/golden/*.json` (assert `expected`, not `book`). Golden ЭВС cases carry a `solver` block with the C++ input.

Also done: `Network` (a drawn wire = ONE conductor), `buildStandardNetwork` (EvsInput → graph, reverse mode without layout), `solveCircuit` (dense nodal analysis, per-element current per 1 А, dead/short/open detection, no verdict), `recognizeScheme` (series-parallel reduction → EvsInput with resistances, or the reason it is outside the method). `adviseEvs` (other sources, schemes for the same detonator count, wires; each variant re-checked by `solveEvs`). `json::Value` builder + `dump()`; `EvsDocument` with `saveEvs`/`loadEvs` (format `evs-network/1`, grid coordinates) and `buildEvsDocument` (reverse mode with auto-layout). Interpretations are listed in `docs/methods/evs.md` section 9.

1. Qt app (needs Qt 5.15: open item 1): 3-tab window, `app/` with `PD_BUILD_APP=ON`, ЭВС editor on `EvsDocument` (QGraphicsView, parallel elements between the same nodes drawn offset), result panel from `solveEvs`/`solveCircuit`/`adviseEvs`, Windows build with `windeployqt`, Inno Setup installer.
2. Without Qt: tab 3 part 2 after the answers (rows of charges and their count, loosening methods, boreholes, means of initiation, ramps); interpretations of part 1 in `docs/methods/grunty.md` section 10. Tab 2 is done in the core: calculation (`solveWood`/`solveSteel`/`solveMasonry`, interpretations in `docs/methods/konstruktsii.md` section 11) and layouts (`drawWood`/`drawSteel`/`drawMasonry`/`drawStandardCharge`, placement rules and conventions in section 12; `PD_SVG_DIR=tmp/svg ./build/tests/core/pd_core_tests drawing` writes every test drawing as SVG). The Qt app renders a `Drawing` on a QGraphicsScene (annulus polygons need `Qt::WindingFill`).

## Conventions

- SI internally; display units as in the books; parse decimal comma and point.
- C++: no `M_PI` (MinGW strict C++17 lacks it), use a local constant. Namespace `pd`, no exceptions across the solver API (errors go to `EvsResult::errors`; the loader throws `CatalogError`). Method constants come from `evs_method.json` via `Catalog::ruleValue`; every `CalcStep` with a `rule` cites that rule's sources. Locale-independent number parsing/formatting (Qt may set a decimal-comma locale). No `std::filesystem`, no floating `std::from_chars` (MinGW 8.1). The Qt app reads files with QFile and calls `Catalog::addFile`.
- Record: `id`, `name`, quantities `{v|min,max|max|min|v,tol, unit, raw}` or `{text}`, `sources[{book, sheet|locator, table?, article?, formula?, kind, draft?}]`, `status`, `notes`, optional `corrections`. Built-in data read-only; user overlay uses the same schema.
- New data: page image → `data/draft/manual/*.csv` (+ manifest entry) → `extract.py tables` → user check in `tmp/review.html` → `data/builtin/*.json` → `digest.py` → `validate_data.py`.
- Temporary files only in `tmp/` (renders `tmp/pages/`, scripts `tmp/scripts/`, downloads `tmp/web/`).
- Ask before destructive actions. Do not touch `docs/original/`. Keep `README.md` and `PLAN.md` in sync when decisions change.
