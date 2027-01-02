#!/usr/bin/env python3
"""Count effective QA source lines and test cases without third-party code."""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GROUPS = {
    "member1": ("tests/player", "C++"),
    "member2": ("tests/rendering", "C++"),
    "member3": ("tests/haunt_ai", "C++"),
    "member4": ("tests/basement", "C++"),
    "member5": ("tests/integration", "C++ + Node + Playwright"),
}


def effective(path: Path) -> int:
    """Count nonblank, noncomment lines for C-family and JS test sources."""
    if path.suffix.lower() not in {".cpp", ".cc", ".h", ".hpp", ".js", ".cjs"}:
        return 0
    if path.name.endswith(".min.js") or "vendor" in path.parts or "node_modules" in path.parts:
        return 0
    text = path.read_text(encoding="utf-8", errors="replace")
    count = 0
    block = False
    for line in text.splitlines():
        code = ""
        i = 0
        quote = None
        escaped = False
        while i < len(line):
            ch = line[i]
            nxt = line[i + 1] if i + 1 < len(line) else ""
            if block:
                if ch == "*" and nxt == "/":
                    block = False
                    i += 2
                else:
                    i += 1
                continue
            if quote:
                code += ch
                if escaped:
                    escaped = False
                elif ch == "\\":
                    escaped = True
                elif quote == "`" and ch == "$" and nxt == "{":
                    pass
                elif ch == quote:
                    quote = None
                i += 1
                continue
            if ch in {'"', "'", "`"}:
                quote = ch
                code += ch
                i += 1
                continue
            if ch == "/" and nxt == "/":
                break
            if ch == "/" and nxt == "*":
                block = True
                i += 2
                continue
            code += ch
            i += 1
        if code.strip():
            count += 1
    return count


def main() -> int:
    report = {"groups": {}, "common": {}, "totals": {}}
    total_effective = 0
    total_cases = 0
    for name, (relative, stack) in GROUPS.items():
        folder = ROOT / relative
        files = sorted(
            p for p in folder.rglob("*")
            if p.is_file() and p.suffix.lower() in {".cpp", ".cc", ".h", ".hpp", ".js", ".cjs"}
            and "node_modules" not in p.parts and "test-results" not in p.parts
        )
        cpp = js = cases = cpp_cases = js_cases = 0
        file_rows = []
        for path in files:
            loc = effective(path)
            cpp_here = path.suffix.lower() in {".cpp", ".cc"}
            file_cases = 0
            if cpp_here:
                cpp += loc
            else:
                js += loc
            text = path.read_text(encoding="utf-8", errors="replace")
            if cpp_here:
                n = len(re.findall(r"(?m)^\s*TEST(?:_F|_P)?\s*\(", text))
                cpp_cases += n
                cases += n
                file_cases = n
            elif path.suffix.lower() in {".js", ".cjs"}:
                n = len(re.findall(r"(?m)^\s*(?:test|it)\s*\(", text))
                js_cases += n
                cases += n
                file_cases = n
            if not path.name.endswith(".min.js"):
                file_rows.append({"path": str(path.relative_to(ROOT)).replace("\\", "/"),
                                  "effective_lines": loc, "cases": file_cases})
        entry = {
            "stack": stack, "directory": relative, "effective_lines": cpp + js,
            "cpp_lines": cpp, "js_lines": js, "cases": cases,
            "cpp_cases": cpp_cases, "js_cases": js_cases, "files": file_rows,
        }
        report["groups"][name] = entry
        total_effective += cpp + js
        total_cases += cases
    common = []
    common_cpp = common_js = 0
    for path in sorted((ROOT / "tests/common").rglob("*")):
        if path.suffix.lower() in {".cpp", ".cc", ".h", ".hpp", ".js", ".cjs"}:
            loc = effective(path)
            if path.suffix.lower() in {".cpp", ".cc"}:
                common_cpp += loc
            else:
                common_js += loc
            common.append({"path": str(path.relative_to(ROOT)).replace("\\", "/"),
                           "effective_lines": loc})
    report["common"] = {"files": common, "effective_lines": common_cpp + common_js,
                        "cpp_lines": common_cpp, "js_lines": common_js}
    report["totals"] = {
        "member_effective_lines": total_effective,
        "shared_common_effective_lines": common_cpp + common_js,
        "all_effective_lines": total_effective + common_cpp + common_js,
        "cases": total_cases,
        "excludes": ["blank lines", "comment-only lines", "third_party/googletest",
                     "third-party libraries", "generated build outputs", "node_modules"],
    }
    out = ROOT / "reports" / "qa_metrics.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps(report["totals"], ensure_ascii=False, indent=2))
    for name, entry in report["groups"].items():
        print(f"{name}: {entry['effective_lines']} effective lines, {entry['cases']} cases "
              f"(C++ {entry['cpp_cases']}, JS {entry['js_cases']})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
