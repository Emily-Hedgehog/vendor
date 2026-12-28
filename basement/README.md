# 地下室异常事件与解谜模块（任务四）

分支：`feat/basement-anomaly-puzzle`（从任务一完成后的 `feat/exploration-interaction`
创建，因此保留任务一与声音线索配置）。只新增 `basement/` 少量测试文件及为任务四在
任务一目录追加的“停摆的挂钟”线索；不修改任何底层引擎文件或根 CMake。

| 路径 | 作用 |
|---|---|
| `include/basement/anomaly_system.h` | 全部公共类型与接口 |
| `src/anomaly_system.cpp` | 配置校验、状态机、解谜动作、依赖激活、奖励回收、逃离 |
| `config/anomalies.json` | 11 个异常事件、步骤 DAG、前置依赖、奖励线索配置 |
| `docs/详细设计.md` | 配置表、解谜流程图、依赖关系图、声音资源方案、防卡死说明 |
| `tests/anomaly_tests.cpp` | 171 项断言，覆盖全流程和失败恢复 |
| `CMakeLists.txt` | 独立构建（自动编译任务一探索模块） |

## 快速验证

```powershell
cd basement
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
ctest --test-dir build --output-on-failure
```

不使用 CMake：

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror `
    -I ..\exploration\include -I include `
    tests\anomaly_tests.cpp src\anomaly_system.cpp ..\exploration\src\exploration_system.cpp `
    -o anomaly_tests.exe
.\anomaly_tests.exe config\anomalies.json ..\exploration\config\collectibles.json
# checks=171 failures=0 / ALL_PASS
```

主设计见 [详细设计](docs/详细设计.md)。
