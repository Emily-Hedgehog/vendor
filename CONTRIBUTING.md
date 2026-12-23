# 小组贡献指南

## 开始一个任务

在 Issues 中写明目标和验收方式，标注要改的目录。若其他人也在改同一个模型、场景配置或物体编号，先协调分工。每个分支集中处理一个功能或修复。

```powershell
git switch main
git pull --ff-only
git switch -c feat/door-prompt
```

分支名称可用 `feat/主题`、`fix/主题` 或 `docs/主题`。示例中的名称和文件路径请换成你的实际任务。

## 本地验证并提交

```powershell
python tools/check_assets.py
.\build.cmd release test
git status --short
git add opengltest/src/main.cpp
git diff --cached
git commit -m "feat: show a prompt when aiming at a door"
git push -u origin HEAD
```

如果只修改文档，可检查链接和排版，在 PR 中注明未运行程序。涉及渲染、操作或 UI 时，请在有 OpenGL 3.3 的电脑上验证，并附截图或复现步骤。涉及启动视角和场景布局时，同步检查自检使用的入口门和客厅电视。

## 提交 Pull Request

1. 选择自己的分支，目标设为 `main`。填写改动、测试结果和关联 Issue，例如 `Closes #12`。
2. 请一位熟悉该模块的组员评审。等待 Windows 构建通过，并处理反馈。若分支落后，在自己的分支上执行 `git fetch origin` 和 `git merge origin/main`，解决冲突后重新验证。
3. 建议使用 **Squash and merge**。合并后更新本地 main。请勿强推共享分支。

## 文件约定

- C++ 使用项目现有的四空格缩进，JSON 和 YAML 使用两空格。保留 UTF-8 编码。不要顺带重排无关文件。
- 两个应用的着色器、配置和加载逻辑有差异。若改动需要在两边生效，请分别验证。调试器保存的矩阵需手动应用到引擎代码或配置。
- 保留模型中的节点名，或同步更新引用它们的 JSON、调试器配置、交互逻辑及检测脚本。二进制模型无法按行合并，请约定一人负责一次替换。
- 不提交生成目录、可执行文件、result.txt、机器路径、令牌或私钥。升级依赖时单独提交，维护 `third_party/SOURCES.md` 及原许可证。新增素材请记录来源、作者和许可。
