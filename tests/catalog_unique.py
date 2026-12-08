"""Check provider catalogs for duplicate model and allowance names.

Run from the repository root with `python3 tests/catalog_unique.py`, or pass a
different checkout as the first argument.
"""

import pathlib
import re
import sys


CATALOGS = ("deepseek.hpp", "openai.hpp", "opencode_go.hpp")


def entries(text, opening, field, path):
    marker = f"{opening} {{"
    start = text.find(marker)
    if start < 0:
        raise ValueError(f"{path}: missing {opening} section")
    end = text.find("\n        };", start + len(marker))
    if end < 0:
        raise ValueError(f"{path}: unterminated {opening} section")
    found = re.findall(rf'\.{field} = "([^"]+)"', text[start + len(marker):end])
    if not found:
        raise ValueError(f"{path}: no entries in {opening}")
    return found


def repeated(values):
    seen = set()
    duplicates = []
    for value in values:
        if value in seen and value not in duplicates:
            duplicates.append(value)
        seen.add(value)
    return duplicates


def check(path):
    text = path.read_text()
    catalog = entries(text, "Model model_catalog[]", "name", path)
    failures = [f"{path.name}: duplicate model {name}" for name in repeated(catalog)]
    if path.name == "opencode_go.hpp":
        allowances = entries(text, "GoAllowance go_allowances[]", "model", path)
        failures += [f"{path.name}: duplicate allowance {name}" for name in repeated(allowances)]
        failures += [f"{path.name}: allowance without model {name}"
                     for name in sorted(set(allowances) - set(catalog))]
        failures += [f"{path.name}: model without allowance {name}"
                     for name in sorted(set(catalog) - set(allowances))]
    return failures


def main():
    root = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[1]
    failures = []
    for name in CATALOGS:
        try:
            failures += check(root / "providers" / name)
        except (OSError, ValueError) as error:
            failures.append(str(error))
    for failure in failures:
        print(f"FAIL: {failure}")
    if failures:
        return 1
    print("PASS: provider catalogs have unique model names and matching Go allowances.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
