#!/usr/bin/env python3
# CR20261128001：Release/Binding PropertyNames.h 键集一致性检查。
# 默认检查引擎仓库 include/tools/release；subModules 通过 --submodule-root 可选，
# 不在脚本内硬编码设计器路径。--fix 只写 release/，不写子模块。
import argparse
import pathlib
import re
import shutil
import sys

KEY_RE = re.compile(r"PROP_CONSTEXPR\s+const\s+char\*\s+(k\w+)")


def parse_keys(path):
    try:
        text = path.read_text(encoding="utf-8-sig")
    except FileNotFoundError:
        return None
    except OSError as exc:
        print(f"[ERROR] read {path}: {exc}")
        return None
    return set(KEY_RE.findall(text))


def compare(label, base, path):
    if not path.exists():
        print(f"[ERROR] {label}: missing file {path}")
        return 2, 0
    keys = parse_keys(path)
    if keys is None:
        return 2, 0
    missing = sorted(base - keys)
    extra = sorted(keys - base)
    if missing or extra:
        print(f"[FAIL] {label}: {path} count={len(keys)} missing={len(missing)} extra={len(extra)}")
        if missing:
            print("       missing: " + ", ".join(missing))
        if extra:
            print("       extra:   " + ", ".join(extra))
        return 1, len(keys)
    print(f"[OK]   {label}: {path} count={len(keys)}")
    return 0, len(keys)


def main():
    parser = argparse.ArgumentParser(description="Check PropertyNames.h key sets in release artifacts")
    parser.add_argument("--repo-root", default=str(pathlib.Path(__file__).resolve().parents[1]),
                        help="engine repository root (default: parent of testing_scripts)")
    parser.add_argument("--submodule-root", default=None,
                        help="optional delivered submodule root (checked only when provided)")
    parser.add_argument("--fix", action="store_true",
                        help="copy core include/PropertyNames.h to release/binding/include, release/tools and release/include")
    args = parser.parse_args()

    root = pathlib.Path(args.repo_root).resolve()
    core = root / "include" / "PropertyNames.h"
    base = parse_keys(core)
    if base is None:
        print(f"[ERROR] cannot read core header: {core}")
        return 2

    release_binding = root / "release" / "binding" / "include" / "PropertyNames.h"
    release_tools = root / "release" / "tools" / "PropertyNames.h"
    release_include = root / "release" / "include" / "PropertyNames.h"

    if args.fix:
        for dst in (release_binding, release_tools, release_include):
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(core, dst)
            print(f"[FIX]  {core} -> {dst}")

    rc = 0
    # tools 不保存第二份源文件：构建产物在 build/tools/generated；若尚未构建则跳过。
    optional_tools = root / "build" / "tools" / "generated" / "PropertyNames.h"
    if optional_tools.exists():
        code, _ = compare("tools-generated", base, optional_tools)
        rc = max(rc, code)
    else:
        print(f"[SKIP] tools-generated: {optional_tools} (not built)")
    for label, path in (
        ("release/binding", release_binding),
        ("release/tools", release_tools),
        ("release/include", release_include),
    ):
        code, _ = compare(label, base, path)
        rc = max(rc, code)

    if args.submodule_root:
        sub = pathlib.Path(args.submodule_root).resolve()
        for label, path in (
            ("submodule/binding", sub / "binding" / "include" / "PropertyNames.h"),
            ("submodule/tools", sub / "tools" / "PropertyNames.h"),
            ("submodule/include", sub / "include" / "PropertyNames.h"),
        ):
            code, _ = compare(label, base, path)
            rc = max(rc, code)

    print(f"[summary] core constants={len(base)}; result={'PASS' if rc == 0 else 'FAIL'}")
    return rc


if __name__ == "__main__":
    sys.exit(main())
