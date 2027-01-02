#!/usr/bin/env python3
"""Create one delivery archive per member and verify archive integrity."""
from __future__ import annotations

import hashlib
import json
import shutil
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / "dist"
STAGE = DIST / "stage"

MEMBERS = {
    1: ("player", "qa_player_tests", "member1-player-tests", "成员一：玩家操作与物品交互功能测试"),
    2: ("rendering", "qa_rendering_tests", "member2-rendering-tests", "成员二：拍照显灵与动态照明系统测试"),
    3: ("haunt_ai", "qa_haunt_ai_tests", "member3-haunt-ai-tests", "成员三：亡灵行为与 AI 智能对话系统测试"),
    4: ("basement", "qa_basement_tests", "member4-basement-tests", "成员四：地下室异常事件与解谜流程测试"),
    5: ("integration", "qa_integration_tests", "member5-integration-tests", "成员五：游戏整体流程、系统集成与性能测试"),
}


def copy_tree(source: Path, target: Path):
    shutil.copytree(source, target, dirs_exist_ok=True)


def readme(member_id: int, group: str, target: str, title: str) -> str:
    extra = ""
    if member_id == 5:
        extra = """
### 网页 UI 测试附加要求

- 需要本机 Microsoft Edge（默认 `C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe`），可通过
  `QA_EDGE_PATH` 覆盖。
- 需要 Node.js 18+；本包自带 `.tools/node_modules/playwright-core` 1.55.0，无需下载浏览器。
- `qa_ui_playwright` 实际启动 20 条真实页面用例；`qa_story_flow` 运行 25 条剧情状态机用例。
"""
    return f"""# {title} · 独立测试包

## 包内容

| 路径 | 说明 |
|---|---|
| `tests/{group}/` | 本成员的全部测试源码与 CMake 接入 |
| `tests/common/` | 其他成员也会复用的路径与测试夹具 |
| `third_party/googletest/` | GoogleTest 1.15.2（仅构建所需的 googletest 源码，不计入有效测试行） |
| `QA_INTEGRATION.patch` | 根 `CMakeLists.txt` 的 QA 接入补丁；已接入时可跳过 |
| `reports/member{member_id}/report.md` | 本成员实际结果报告与阻塞用例 |
| `reports/member{member_id}/logs/` | GoogleTest/Node/Playwright 原始日志（UTF-8） |
| `reports/DEFECTS.md` | 测试期间确认的 P2 风险/待确认缺陷 |
| `reports/QA_TEST_REPORT.md` | 五人总报告 |
{extra}
## 在完整游戏仓库中运行

本包不是独立游戏，需要在已获取游戏源码和原有第三方依赖的项目根目录中运行：

```powershell
# 1. 将本压缩包内容解压到仓库根目录（合并文件，不覆盖产品源码）
# 2. 如果根 CMakeLists.txt 还没有 VENDOR_QA_TESTS 块：
git apply QA_INTEGRATION.patch

# 3. 配置与构建。关闭自动再生成，避免非 ASCII Windows 路径下 CMake VerifyGlobs 的编码问题。
cmake --preset windows -DCMAKE_SUPPRESS_REGENERATION=ON
cmake --build build/windows --config Release --target {target}

# 4. 运行本成员 CTest 入口
ctest --test-dir build/windows -C Release -R "^{target}$" --output-on-failure
```

若项目已接入 QA，则跳过第 2 步；根 CMake 只会添加当前实际存在的测试目录，因此本包可单独使用，
也可与其余成员的包合并使用。

## 结果解读

- 用例以 GoogleTest 的 `TEST/TEST_F` 或 Node 的 `test(...)` 注册。
- `GTEST_SKIP` 的用例标识当前没有真实可自动化入口，报告将其计为“阻塞”，不计为通过。
- 本次交付的构建环境为 Windows x64、MSVC 14.51、CMake 4.3.1、Node 24.19.0、Edge 159。
- 所有产品源码保持未修改；仅新增测试、测试接线与报告。
"""


def zip_folder(folder: Path, archive: Path):
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for path in sorted(folder.rglob("*")):
            if path.is_file():
                zf.write(path, path.relative_to(folder).as_posix())


def main():
    if STAGE.exists():
        shutil.rmtree(STAGE)
    STAGE.mkdir(parents=True)
    DIST.mkdir(exist_ok=True)
    manifest = []
    for member_id, (group, target, archive_name, title) in MEMBERS.items():
        stage = STAGE / f"member{member_id}"
        stage.mkdir()
        copy_tree(ROOT / "tests" / group, stage / "tests" / group)
        copy_tree(ROOT / "tests" / "common", stage / "tests" / "common")
        gtest_target = stage / "third_party" / "googletest"
        gtest_target.mkdir(parents=True)
        shutil.copy2(ROOT / "third_party/googletest/CMakeLists.txt", gtest_target)
        shutil.copy2(ROOT / "third_party/googletest/LICENSE", gtest_target)
        copy_tree(ROOT / "third_party/googletest/googletest", gtest_target / "googletest")
        copy_tree(ROOT / "reports" / f"member{member_id}", stage / "reports" / f"member{member_id}")
        for name in ("QA_TEST_REPORT.md", "DEFECTS.md", "qa_metrics.json", "ctest-qa.log"):
            (stage / "reports").mkdir(exist_ok=True)
            shutil.copy2(ROOT / "reports" / name, stage / "reports" / name)
        shutil.copy2(ROOT / "QA_INTEGRATION.patch", stage / "QA_INTEGRATION.patch")
        (stage / "PACKAGE_README.md").write_text(readme(member_id, group, target, title), encoding="utf-8")
        if member_id == 5:
            copy_tree(ROOT / ".tools", stage / ".tools")
        archive = DIST / f"{archive_name}.zip"
        if archive.exists():
            archive.unlink()
        zip_folder(stage, archive)
        with zipfile.ZipFile(archive) as zf:
            bad = zf.testzip()
            names = zf.namelist()
        if bad:
            raise RuntimeError(f"corrupt entry in {archive}: {bad}")
        digest = hashlib.sha256(archive.read_bytes()).hexdigest()
        manifest.append((archive.name, archive.stat().st_size, digest, len(names)))
        print(archive.name, archive.stat().st_size, len(names), "entries")
    lines = ["# 压缩包清单", "", "| 压缩包 | 大小(byte) | 文件数 | SHA-256 |", "|---|---:|---:|---|"]
    for name, size, digest, count in manifest:
        lines.append(f"| {name} | {size} | {count} | `{digest}` |")
    lines += ["", "五个包均通过 `zipfile.testzip()` 完整性检查；成员五额外包含运行离线 Playwright 所需的 "
              "`playwright-core` 1.55.0，属于第三方运行时依赖，不计入测试有效代码行。", ""]
    (DIST / "PACKAGING_MANIFEST.md").write_text("\n".join(lines), encoding="utf-8")
    (DIST / "SHA256SUMS.txt").write_text(
        "".join(f"{digest}  {name}\n" for name, _, digest, _ in manifest), encoding="utf-8")


if __name__ == "__main__":
    main()
