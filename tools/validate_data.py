#!/usr/bin/env python3
"""Validate data/builtin/*.json and tests/golden/*.json. Standard library only.

Run from the project root:
    python3 tools/validate_data.py

Checks:
  1. Structure: format, category, unique ids, required fields, status values.
  2. Citations: known book, PDF sheet inside the book.
  3. Quantities: allowed unit, allowed key set, every number also appears in 'raw'.
  4. Cross-check with drafts: numbers of table-sourced values must occur in the
     reviewed CSV (data/draft/manual/<id>.csv, else data/draft/tables/<id>.csv).
  5. References: detonator ids in machine limits, source/wire ids in tests.
  6. Golden cases: recompute R, I, U and verdicts from the inputs with the
     formulas of evs_method.json and compare with 'expected'; list where the
     book itself differs.
Exit code 1 if any error. Book discrepancies and status counts are info only.
"""
import json
import math
import re
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILTIN = ROOT / "data" / "builtin"
DRAFT = ROOT / "data" / "draft"
GOLDEN = ROOT / "tests" / "golden"

STATUSES = {"verified", "checked", "transcribed", "conflict", "derived"}
KINDS = {"table", "text", "example", "figure"}
UNITS = {"Ом", "Ом/км", "А", "В", "м", "мм", "мм²", "кг", "кг/км", "мкФ", "мДж", "кВт", "Гц",
         "А·ч", "мес", "лет", "°C", "шт", "пар", "раз", "1", "см", "см²", "г", "кг/м", "кг/м³", "м³", "с", "мин", "г/см³"}
QKEYS = [{"v"}, {"min", "max"}, {"max"}, {"min"}, {"v", "tol"}]
SCHEMES = {"series", "parallel", "pairs"}

errors, infos = [], []


def err(where, msg):
    errors.append(f"ОШИБКА {where}: {msg}")


def numbers_in(text):
    """All numbers in a string, decimal comma or point; '20 000' also yields 20000."""
    t = text.replace(" ", " ")
    out = {float(x.replace(",", ".")) for x in re.findall(r"\d+(?:[.,]\d+)?", t)}
    for a, b in re.findall(r"(?<![\d.,])(\d{1,3}) (\d{3})(?![\d.,])", t):
        out.add(float(a + b))
    return out


def load(path):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except Exception as e:  # noqa: BLE001
        err(path.name, f"не читается JSON: {e}")
        return None


def draft_numbers(draft_id):
    for sub in ("manual", "tables"):
        p = DRAFT / sub / f"{draft_id}.csv"
        if p.exists():
            return numbers_in(p.read_text(encoding="utf-8-sig"))
    return None


def walk_quantities(obj, path=""):
    """Yield (path, dict) for every quantity-like dict (has 'unit')."""
    if isinstance(obj, dict):
        if "unit" in obj:
            yield path, obj
            return
        for k, v in obj.items():
            yield from walk_quantities(v, f"{path}.{k}" if path else k)
    elif isinstance(obj, list):
        for i, v in enumerate(obj):
            yield from walk_quantities(v, f"{path}[{i}]")


def check_quantity(where, q):
    if q.get("unit") not in UNITS:
        err(where, f"единица {q.get('unit')!r} не из списка")
    if "raw" not in q:
        err(where, "нет raw")
        return []
    keys = {k for k in q if k in ("v", "min", "max", "tol")}
    if keys not in QKEYS:
        err(where, f"недопустимый набор полей {sorted(keys)}")
    nums = [q[k] for k in keys]
    in_raw = numbers_in(q["raw"])
    for x in nums:
        if not isinstance(x, (int, float)):
            err(where, f"не число: {x!r}")
        elif float(x) not in in_raw:
            err(where, f"{x} нет в raw {q['raw']!r}")
    return nums


def check_source(where, s, books):
    if s.get("book") not in books:
        err(where, f"неизвестная книга {s.get('book')!r}")
        return
    if books[s["book"]] is None:  # web source: needs a locator instead of a sheet
        if not (s.get("locator") or s.get("table") or s.get("formula")):
            err(where, f"для веб-источника {s['book']} нужен locator")
        return
    if "sheet" not in s and s.get("locator"):
        return
    sheets = s.get("sheet")
    sheets = sheets if isinstance(sheets, list) else [sheets]
    for sh in sheets:
        if not isinstance(sh, int) or not 1 <= sh <= books[s["book"]]:
            err(where, f"лист {sh} вне книги {s['book']} (1..{books[s['book']]})")
    if "kind" in s and s["kind"] not in KINDS:
        err(where, f"kind {s['kind']!r}")
    if "draft" in s and draft_numbers(s["draft"]) is None:
        err(where, f"нет черновика {s['draft']}.csv")


def main():
    files = {p.stem: load(p) for p in sorted(BUILTIN.glob("*.json"))}
    if not files.get("books"):
        err("books.json", "нет файла")
        return report()
    books = {b["id"]: b.get("pdf_sheets") for b in files["books"]["items"]}
    for b in files["books"]["items"]:
        if not b.get("pdf_sheets") and not b.get("url") and not b.get("photos"):
            err(f"books:{b['id']}", "нужен pdf_sheets (PDF), url (веб-источник) или photos (фото страниц)")
        for ph in b.get("photos", []):
            if not (ROOT / ph).exists():
                # sources/ is git-ignored: a clean checkout (CI) has no photos at all.
                if (ROOT / "sources").exists():
                    err(f"books:{b['id']}", f"нет файла {ph}")
                else:
                    infos.append(f"книга {b['id']}: папки sources/ нет (чистая копия), фото {ph} не проверено")

    ids, by_cat, statuses = {}, {}, Counter()
    for name, doc in files.items():
        if doc is None:
            continue
        if doc.get("format") != "evs-catalog/1":
            err(name, "format должен быть evs-catalog/1")
        by_cat[doc.get("category")] = doc.get("items", [])
        for it in doc.get("items", []):
            w = f"{name}:{it.get('id')}"
            for f in ("id", "name", "sources", "status"):
                if f not in it:
                    err(w, f"нет поля {f}")
            if not re.fullmatch(r"[a-z0-9_]+", str(it.get("id", ""))):
                err(w, "id только a-z0-9_")
            if it.get("id") in ids:
                err(w, f"id повторяется (уже в {ids[it['id']]})")
            ids[it.get("id")] = name
            if it.get("status") not in STATUSES:
                err(w, f"статус {it.get('status')!r}")
            statuses[it.get("status")] += 1
            for s in it.get("sources", []):
                check_source(w, s, books)
            for p, q in walk_quantities(it):
                check_quantity(f"{w}.{p}", q)
            cross_check(w, it, books)

    det_ids = {d["id"] for d in by_cat.get("detonators", [])}
    for it in by_cat.get("sources", []):
        for i, row in enumerate(it.get("limits", [])):
            w = f"sources:{it['id']}.limits[{i}]"
            if row.get("scheme") not in SCHEMES:
                err(w, f"схема {row.get('scheme')!r}")
            if row.get("ed") is not None and row["ed"] not in det_ids:
                err(w, f"нет ЭД {row['ed']!r}")
            check_source(w, row.get("source", {}), books)

    method = {m["id"]: m for m in by_cat.get("method", [])}
    sources = {s["id"]: s for s in by_cat.get("sources", [])}
    wires = {w["id"]: w for w in by_cat.get("wires", [])}
    golden(method, sources, wires, books)
    tasks(sources, wires, books)
    source_sizing(books)
    structures_golden({s["id"]: s for s in by_cat.get("structures", [])}, books)
    soils_golden({s["id"]: s for s in by_cat.get("soils", [])}, books)
    infos.append("статусы записей: " + ", ".join(f"{k} {v}" for k, v in sorted(statuses.items())))
    import subprocess
    chk = subprocess.run([sys.executable, str(ROOT / "tools" / "digest.py"), "--check"], capture_output=True, text=True)
    if chk.returncode != 0:
        err("docs/data_digest.md", (chk.stdout or chk.stderr).strip())
    return report()


def cross_check(w, it, books):
    """Table-sourced numbers must appear in the reviewed draft CSV."""
    for i, row in enumerate(it.get("limits", [])):
        d = row.get("source", {}).get("draft")
        nums = draft_numbers(d) if d else None
        if nums is None:
            continue
        for p, q in walk_quantities(row):
            for k in ("v", "min", "max"):
                if k in q and float(q[k]) not in nums:
                    err(f"{w}.limits[{i}].{p}", f"{q[k]} нет в черновике {d}")
    drafts = [s["draft"] for s in it.get("sources", []) if s.get("draft")]
    if it.get("rows") and drafts:
        nums = set()
        for d in drafts:
            nums |= draft_numbers(d) or set()
        for i, row in enumerate(it["rows"]):
            if row.get("status") and row["status"] not in STATUSES:
                err(f"{w}.rows[{i}]", f"статус {row['status']!r}")
            for p, q in walk_quantities(row):
                if "(" in q.get("raw", ""):
                    continue  # value derived from the printed text, e.g. "R = 2/3 H (0,6667)"
                for k in ("v", "min", "max"):
                    if k in q and float(q[k]) not in nums:
                        err(f"{w}.rows[{i}].{p}", f"{q[k]} нет в черновиках {drafts}")
    srcs = it.get("sources", [])
    if not srcs or any("draft" not in s for s in srcs):
        return  # params partly from running text: no draft to compare with
    nums = set()
    for s in srcs:
        nums |= draft_numbers(s["draft"]) or set()
    for p, q in walk_quantities(it.get("params", {})):
        for k in ("v", "min", "max", "tol"):
            if k in q and float(q[k]) not in nums:
                err(f"{w}.params.{p}", f"{q[k]} нет в черновиках {[s['draft'] for s in srcs]}")


def wire_r(inp, part):
    if f"r_{part}" in inp:
        return inp[f"r_{part}"]
    length = inp.get(f"L_{part}_used", inp.get("L_v_used") if part == "uch" else None)
    return length * inp[f"r_pr_{part}"] / 1000


def golden(method, sources, wires, books):
    path = GOLDEN / "evs_cases.json"
    doc = load(path) if path.exists() else None
    if not doc:
        return
    cur = {k: method[k]["params"] for k in ("i_series", "i_pairs") if k in method}
    for c in doc["cases"]:
        w = f"golden:{c['id']}"
        check_source(w, c["source"], books)
        inp, sch, ac = c["input"], c["scheme"], c["current"]
        r_m, r_uch = wire_r(inp, "m"), wire_r(inp, "uch")
        if sch == "series":
            R, I = r_m + r_uch + inp["m"] * inp["r_d"], cur["i_series"][ac]["v"]
        elif sch == "series_gzu":
            R, I = r_m + r_uch + inp["m"] * (inp["r_d"] + inp["r_g"]), cur["i_series"][ac]["v"]
        elif sch == "pairs":
            R, I = r_m + r_uch + inp["m_p"] * inp["r_d"] / 2, cur["i_pairs"][ac]["v"]
        elif sch == "parallel":
            R, I = r_m + (r_uch + inp["r_d"]) / inp["n"], inp["n"] * inp["i_single"]
        elif sch == "mixed":
            R = r_m + (r_uch + inp["m"] * inp["r_d"]) / inp["n"]
            I = inp["n"] * cur["i_series"][ac]["v"]
        else:
            err(w, f"схема {sch}")
            continue
        got = {"r_m": r_m, "r_uch": r_uch, "R": R, "I": I, "U": I * R}
        tol = c.get("tol", 0.01)
        for k, v in c["expected"].items():
            if k in got and abs(got[k] - v) > tol:
                err(w, f"{k}: пересчёт {got[k]:.4g}, в expected {v}")
        for k, v in c.get("book", {}).items():
            if k in got and abs(got[k] - v) > max(tol, 0.051):
                infos.append(f"книга расходится {c['id']}: {k} в книге {v}, по методу {got[k]:.4g}")
        count = inp.get("m_p") if sch == "pairs" else inp.get("m", inp.get("n"))
        for v in c.get("verdicts", []):
            s = sources.get(v["source"])
            if not s:
                err(w, f"нет источника {v['source']}")
                continue
            rows = [r for r in s["limits"] if r["scheme"] == sch and r["ed"] in (None, "edp")]
            ok = bool(rows) and all(
                count <= lim_val(r["max_count"]) and R <= lim_val(r["max_r"]) for r in rows[:1])
            if ok != v["usable"]:
                err(w, f"вывод по {v['source']}: пересчёт {ok}, ожидалось {v['usable']}")


def source_sizing(books):
    """RPR-69 art. 117-120: number of current sources in series / parallel / mixed."""
    import math
    path = GOLDEN / "source_sizing_cases.json"
    doc = load(path) if path.exists() else None
    if not doc:
        return
    for c in doc["cases"]:
        w = f"sources_golden:{c['id']}"
        check_source(w, c["source"], books)
        i, k = c["input"], c["kind"]
        got = {}
        if k in ("series", "mixed"):
            got["m_raw"] = i["U"] / i["U_src"]
            got["m"] = math.ceil(got["m_raw"] - 1e-9)
        if k == "series":
            got["U_bat"] = got["m"] * i["U_src"]
        if k in ("parallel", "mixed"):
            got["n_raw"] = i["I"] / i["I_src"]
            got["n"] = math.ceil(got["n_raw"] - 1e-9)
        if k == "mixed":
            got["N"] = got["m"] * got["n"]
        if k == "mixed_e0r0":
            got["m_raw"] = 2 * i["I"] * i["R"] / i["E0"]
            got["n_raw"] = 2 * i["I"] * i["R0"] / i["E0"]
            got["m"], got["n"] = math.ceil(got["m_raw"]), math.ceil(got["n_raw"])
            got["N"] = got["m"] * got["n"]
            ibat = lambda n: got["m"] * i["E0"] / (i["R"] + got["m"] * i["R0"] / n)
            got["I_bat"], got["I_bat_n7"] = ibat(got["n"]), ibat(got["n"] - 1)
            got["N_reduced"] = got["m"] * (got["n"] - 1)
        for key, v in c["expected"].items():
            if key in got and abs(got[key] - v) > 0.01:
                err(w, f"{key}: пересчёт {got[key]:.4g}, в expected {v}")
        for key, v in c.get("book", {}).items():
            if key in got and abs(got[key] - v) > 0.051:
                infos.append(f"книга расходится {c['id']}: {key} в книге {v}, точно {got[key]:.4g}")


STRUCT_CALC = {
    "f19": lambda i: i["K"] * i["D"] ** 2 * (i["D"] / 30 if i["D"] > 30 else 1),
    "f20": lambda i: i["K"] * i["F"] * (i["h"] / 30 if i["h"] > 30 else 1),
    "f21": lambda i: 30 * i["K"] * i["D"] * i["r"] ** 2,
    "f22": lambda i: 20 * i["F"],
    "f23": lambda i: 10 * i["h"] * i["F"],
    "f25": lambda i: 200 if i["D"] <= 2 else 10 * i["D"] ** 3,
    "f26": lambda i: i["A"] * i["B"] * i["R"] ** 3,
    "f27": lambda i: 0.5 * i["A"] * i["B"] * i["R"] ** 2 * i["l"],
    "f28": lambda i: i["K"] * i["h"] ** 3,
    "f29": lambda i: 10 * i["A"] * i["h"] * i["r"] ** 2,
    "f29_r": lambda i: math.sqrt(i["C"] / (10 * i["A"] * i["h"] * i["factor"])),
    "pipe_F": lambda i: math.pi * i["D"] * i["a"],
    "r_geom": lambda i: math.hypot(i["B"] / 2, i["H"] / 2),
    "count": lambda i: math.ceil(i["L"] / i["a"] - 1e-9),
    "total": lambda i: i["C"] * i["N"] * i.get("N_r", 1),
}


def structures_golden(structs, books):
    """Tab 2 golden cases: recompute every step, check multipliers against the rules in konstruktsii.json."""
    path = GOLDEN / "konstruktsii_cases.json"
    doc = load(path) if path.exists() else None
    if not doc:
        return
    n = 0
    for c in doc["cases"]:
        w = f"konstruktsii:{c['id']}"
        check_source(w, c["source"], books)
        for stp in c["steps"]:
            ws = f"{w}.{stp['name']}"
            fn = STRUCT_CALC.get(stp["calc"])
            if not fn:
                err(ws, f"неизвестный calc {stp['calc']!r}")
                continue
            fm = re.match(r"f\d\d", stp["calc"])
            if fm:
                fid = next((k for k in structs if k.startswith(fm.group(0) + "_")), None)
                if fid is None:
                    err(ws, f"нет формулы {stp['calc']} в konstruktsii.json")
            v = fn(stp["in"])
            for m in stp.get("mult", []):
                rule = structs.get(m["rule"])
                q = (rule or {}).get("params", {}).get(m["param"])
                if not q:
                    err(ws, f"нет параметра {m['rule']}.{m['param']}")
                elif "v" in q and abs(q["v"] - m["v"]) > 1e-3:
                    err(ws, f"множитель {m['v']} не равен {m['rule']}.{m['param']} = {q['v']}")
                elif "min" in q and not (q["min"] - 1e-9 <= m["v"] <= q.get("max", m["v"]) + 1e-9):
                    err(ws, f"множитель {m['v']} вне {m['rule']}.{m['param']}")
                v *= m["v"]
            exp = stp["expected"]
            if abs(v - exp) > max(1e-3 * abs(exp), 1e-4):
                err(ws, f"пересчёт {v:.5g}, в expected {exp}")
            bk = stp.get("book")
            if bk is not None and abs(bk - v) > 0.01 * abs(v):
                infos.append(f"книга расходится {c['id']}.{stp['name']}: в книге {bk}, точно {v:.4g}")
            n += 1
    infos.append(f"эталоны вкладки «Конструкции»: задач {len(doc['cases'])}, шагов {n}")


SOIL_CALC = {
    "f30_n": lambda i: i["r"] / i["h"],
    "f30_r": lambda i: i["n"] * i["h"],
    "f30_h": lambda i: i["r"] / i["n"],
    "f31": lambda i: i["K"] * i["M"] * i["h"] ** 3,
    "f32": lambda i: i["K"] * i["My"] * i["h"] ** 2,
    "m_inv": lambda i: i["C"] / (i["K"] * i["h"] ** 3),
    "f33": lambda i: sum(K * z * (sum(i["z"][:k]) + z / 2) for k, (K, z) in enumerate(zip(i["K"], i["z"]))) / (i["h"] * i["h"] / 2),
    "f36_p": lambda i: i["a"] * i["r"],
    "f36_r": lambda i: i["p"] / i["a"],
    "f36_h": lambda i: i["p"] / (i["a"] * i["n"]),
    "f36_n": lambda i: i["p"] / (i["a"] * i["h"]),
    "f37": lambda i: 0.15 * i["r"],
    "f38": lambda i: i["k"] * i["r"],
    "f39": lambda i: 140 * i["n"] * math.sqrt(i["h"]),
    "f45": lambda i: 1.13 * (i["C"] / i["K"]) ** (1 / 3),
    "f49": lambda i: 0.7 * i["h"] * math.sqrt(i["n"] ** 2 + 1),
    "f31_h1": lambda i: (i["C"] / (i["K"] * i["M"])) ** (1 / 3),
    "count": lambda i: i["L"] / i["an"],
    "total": lambda i: i["C"] * i["N"],
    "sum": lambda i: sum(i["x"]),
    "mul": lambda i: i["x"] * i["k"],
    "diff": lambda i: i["a"] - i["b"],
    "half": lambda i: i["x"] / 2,
    "slope_top": lambda i: i["Bdn"] + 2 * i["p"] * i["k"],
}
# Formula record each calc id stands for (grunty.json); generic arithmetic has none.
SOIL_FORMULA = {"f30_n": "f30_n", "f30_r": "f30_n", "f30_h": "f30_n", "f31": "f31_concentrated", "f32": "f32_elongated",
                "m_inv": "crater_from_charge", "f33": "f33_layers", "f36_p": "f36_visible_depth", "f36_r": "f36_visible_depth",
                "f36_h": "f36_visible_depth", "f36_n": "f36_visible_depth", "f37": "f37_bank_height", "f38": "f38_bank_radius",
                "f39": "f39_throw", "f45": "f45_destruction_camouflet", "f49": "f49_normal_spacing", "f31_h1": "prakt_camouflet_cover"}


def soils_golden(soils, books):
    """Tab 3 golden cases: recompute every step; table lookups must match grunty.json."""
    path = GOLDEN / "grunty_cases.json"
    doc = load(path) if path.exists() else None
    if not doc:
        return
    n = 0
    for c in doc["cases"]:
        w = f"grunty:{c['id']}"
        check_source(w, c["source"], books)
        for stp in c["steps"]:
            ws = f"{w}.{stp['name']}"
            fn = SOIL_CALC.get(stp["calc"])
            if not fn:
                err(ws, f"неизвестный calc {stp['calc']!r}")
                continue
            rid = SOIL_FORMULA.get(stp["calc"])
            if rid and rid not in soils:
                err(ws, f"нет записи {rid} в grunty.json")
            v = fn(stp["in"])
            for m in stp.get("mult", []):
                q = soils.get(m["rule"], {}).get("params", {}).get(m["param"])
                if not q:
                    err(ws, f"нет параметра {m['rule']}.{m['param']}")
                elif "v" in q and abs(q["v"] - m["v"]) > 1e-3:
                    err(ws, f"множитель {m['v']} не равен {m['rule']}.{m['param']} = {q['v']}")
                v *= m["v"]
            for tid, key in stp.get("table", {}).items():
                row = next((r for r in soils.get(tid, {}).get("rows", []) if r["key"] == key), None)
                if row is None:
                    err(ws, f"нет строки {tid}.{key}")
                    continue
                for col in ("M", "My"):
                    if col in stp["in"] and abs(row[col]["v"] - stp["in"][col]) > 1e-9:
                        err(ws, f"{col} = {stp['in'][col]}, в {tid}.{key} {row[col]['v']}")
            exp = stp["expected"]
            if abs(v - exp) > max(1e-3 * abs(exp), 1e-4):
                err(ws, f"пересчёт {v:.5g}, в expected {exp}")
            bk = stp.get("book")
            if bk is not None and abs(bk - v) > 0.02 * abs(v):
                infos.append(f"книга расходится {c['id']}.{stp['name']}: в книге {bk}, точно {v:.4g}")
            n += 1
    infos.append(f"эталоны вкладки «Грунты»: задач {len(doc['cases'])}, шагов {n}")


def lim_val(q):
    return q.get("v", q.get("max"))


def tasks(sources, wires, books):
    path = GOLDEN / "prakt2023_tasks_1_4.json"
    doc = load(path) if path.exists() else None
    if not doc:
        return
    for t in doc["variants"]:
        w = f"tasks:{t['variant']}"
        check_source(w, t["source"], books)
        if t["wire"] != "choice" and t["wire"] not in wires:
            err(w, f"нет провода {t['wire']}")
        if t["current_source"] and t["current_source"] not in sources:
            err(w, f"нет источника {t['current_source']}")
        if t["scheme"] not in SCHEMES:
            err(w, f"схема {t['scheme']}")
    st = Counter(t["status"] for t in doc["variants"])
    infos.append("задания Практикума 1.4: " + ", ".join(f"{k} {v}" for k, v in sorted(st.items())))


def report():
    for line in infos:
        print("инфо:", line)
    for line in errors:
        print(line)
    print("ИТОГ:", "ошибок нет" if not errors else f"ошибок {len(errors)}")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
