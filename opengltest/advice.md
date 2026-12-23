# gameEngine 顶层开发 API 建议（最小改动版）

## 1. 项目目标

当前项目不是要立刻变成通用工具引擎，而是要尽快让上层可以开始写游戏逻辑。

因此建议遵循以下原则：

- 保留现有 Loader、Jolt、Renderer、Shader 等实现，不重写底层。
- 不追求完整 ECS、资产系统、脚本系统或通用资源管理器。
- 优先提供少量稳定、好调用的顶层接口。
- 可以先在内部保留节点名和字符串，避免一次性搬迁整个场景。
- 暂时不处理的绝对路径、txt 配置等问题另行处理，不阻塞 API 设计。

这次只需要解决一个问题：**让顶层代码不直接操作 GLFW、GL、Jolt 和节点实现细节。**

---

## 2. 最小可用 API

建议先把现有 `gameEngine` 改成唯一的公开入口，并在内部继续组合已有 Loader、Physics 和 Renderer。

### 2.1 初始化

不要求游戏入口自己创建窗口、FBO、Shader 和相机。

```cpp
Engine game;

game.initialize({
    "free_abandoned_apartment.glb",
    "MainWindow",
    2000,
    1200
});

game.run();
```

项目规模较小时，沿用 `gameEngine` 类名即可。

```cpp
gameEngine engine;
engine.run();
```

后续开发者只需要关心：

- 场景加载
- 玩家相机
- 输入
- 当前可交互物体
- 设置物体状态
- 注册或监听少量游戏事件

---

## 3. 建议保留的公开接口

不建议一次迁移所有内容。第一版只暴露以下接口：

```cpp
class gameEngine
{
public:
    void run();

    float deltaTime() const;
    float elapsedTime() const;

    bool keyPressed(int glfwKey) const;
    bool keyDown(int glfwKey) const;
    bool keyReleased(int glfwKey) const;

    glm::vec3 playerPosition() const;
    glm::vec3 cameraPosition() const;
    glm::vec3 cameraForward() const;

    std::optional<std::string> focusedObject() const;
    std::optional<std::string> raycastObject() const;

    bool setObjectEnabled(const std::string& name, bool enabled);
    bool setObjectVisible(const std::string& name, bool visible);

    void toggleFlashlight();
    void setFlashlight(bool enabled);
};
```

接口不要求先统一成动作系统或组件系统。这里明确暴露 GLFW 键码的原因是：短期目标是快速可用，重写输入系统的收益目前低于门槛。

但顶层不应该继续直接修改：

- `loader->interacts`
- `playercam->movdir`
- `flash_open`
- `doormode`
- `light_open`
- `photo_get`
- `is_red`

这些字段逐步由 `gameEngine` 方法统一封装。

---

## 4. 推荐顶层调用方式

最小改动不是让应用注册几十个回调，而是保留一个顶层帧循环钩子。

```cpp
class MyGame
{
public:
    void onStart(gameEngine& engine)
    {
    }

    void onUpdate(gameEngine& engine)
    {
        if (engine.keyPressed(GLFW_KEY_F))
        {
            if (engine.focusedObject() == "ARCH_Door_Bath_36")
                engine.setObjectEnabled("ARCH_Door_Bath_36", true);
        }

        if (engine.keyPressed(GLFW_KEY_E))
            engine.toggleFlashlight();

        if (engine.keyPressed(GLFW_KEY_Q))
        {
            auto target = engine.raycastObject();
            if (target == "ARCH_SwitchesSockets_65")
                engine.toggleLight("ARCH_SwitchesSockets_65");
        }
    }
};

int main()
{
    gameEngine engine;
    MyGame game;

    engine.run(game);
}
```

为了避免引入虚函数和复杂回调，初版允许：

- `run()` 内置调用由一个应用对象提供的钩子
- 或在 `active()` 中调用一个顶层函数指针
- 或直接保留用户继承一个小的 `Application` 基类

只要实现方式短小可用即可，不需要先设计通用框架。

---

## 5. 不需要立刻做完整 ECS

现有场景已经是一棵节点树，短期没有必要重写为 ECS。

建议保留：

- `Node` 负责场景层次和渲染
- `Loader` 负责加载节点和物理、交互标记
- `gameEngine` 负责帧、输入和顶层状态
- 一个轻量名称到对象映射负责顶层查询

可以先增加一个简单接口：

```cpp
const Node* findObject(const std::string& name) const;
```

但不建议在这个阶段公开完整节点树给顶层。

更好的折中：

```cpp
struct ObjectHandle
{
    const void* id;
};

struct ObjectInfo
{
    std::string name;
    glm::vec3 position;
    bool visible;
};
```

但如果时间极限，直接保留节点名字符串作为首版也是可接受的。重点是减少主循环中的底层细节。

---

## 6. 将帧逻辑封装成一个最小生命周期

`active()` 应只负责调用少量阶段，不再放大量场景逻辑。

```cpp
void gameEngine::run()
{
    while (!windowShouldClose())
    {
        beginFrame();
        updateInput();

        updatePhysics(deltaTime());
        updateScene();
        updateInteractions();
        render();

        endFrame();
    }
}
```

内部迁移顺序：

1. `processInput_p()` 从全局模式变量改成调用引擎成员状态。
2. `Loader::update()` 和 `getGlobalMatrix()` 放入 `updateScene()`。
3. `phymachine.update()` 放入 `updatePhysics()`。
4. `getRay()` 在交互更新阶段刷新一次。
5. `Loader::draw()` 和天空盒放入 `render()`。
6. 文本和准星保留在现有渲染模块内。

顶层不需要知道这个顺序。

---

## 7. 输入状态最先封装

现有项目中最容易出问题的是按键边沿状态分散在全局变量和多个 `processInput` 里。

第一版只在 `gameEngine` 内增加一个输入快照：

```cpp
struct InputFrame
{
    bool keyDown[512];
    bool keyPressed[512];
    bool keyReleased[512];
};
```

每帧：

1. 根据 GLFW 更新按键状态。
2. 计算按下和释放边沿。
3. 清除上一帧瞬时状态。
4. 顶层只读取 `keyPressed/keyDown/keyReleased`。

不需要立刻处理手柄、重映射或通用动作系统。

---

## 8. 模式变量只做最小替代

现有 `IntMODE::KEEP/ON/OFF` 可保留，但不要再让顶层直接碰。

建议内部转换为普通成员方法：

```cpp
void setDoorOpen(const std::string& name, bool open);
void toggleDoor(const std::string& name);
void setLightOn(const std::string& name, bool on);
void toggleLight(const std::string& name);
void setCollected(const std::string& name, bool collected);
```

内部仍可继续写：

```cpp
loader->interacts[name] = open;
```

这样至少上层不需要知道 `IntMODE`、模式清理和具体节点名如何被组合。

---

## 9. 交互接口只处理“当前目标”和“交互动作”

第一版不需要事件总线。

建议由 `gameEngine` 暴露：

```cpp
std::optional<std::string> getFocusedObject() const;
std::optional<std::string> getRaycastObject() const;
bool interactWith(const std::string& name);
```

内部通过现有逻辑实现：

- `Renderer` 提供可视准心目标
- `Physics::ray_cast()` 提供射线目标
- `gameEngine` 合并成当前目标

`interactWith()` 可以先实现最常用的几种目标：

- 门：切换开关
- 灯：切换开关
- 照片：标记收集
- 管道：切换状态

第一次只把判断集中到一个 `dispatchInteraction(name, action)` 中，后续再拆成模块。

```cpp
bool gameEngine::interactWith(const std::string& name)
{
    if (name.starts_with("ARCH_Door_"))
    {
        toggleDoor(name);
        return true;
    }

    if (name == "ARCH_SwitchesSockets_65")
    {
        toggleLight(name);
        return true;
    }

    // 继续增加已有的特殊物体
    return false;
}
```

这个实现不会非常优雅，但能立即让顶层摆脱节点名分支和底层状态。

---

## 10. 摄像机只封装成位置/动作接口

不需要合并 `Camera` 和 `playerCamera`，但可以在 `gameEngine` 里统一暴露：

```cpp
glm::vec3 getCameraPosition() const;
glm::vec3 getCameraForward() const;

void setMoveInput(const glm::vec2& movement);
void addLookInput(float x, float y);
```

内部：

- 原型相机模式继续调用 `Camera`
- 玩家相机继续调用 `playerCamera`
- 顶层不直接访问这两个类

短期只需要保证顶层能读取相机位置、方向和玩家移动状态。

---

## 11. 渲染和 UI 不必暴露底层句柄

顶层不需要知道：

- FBO
- VAO
- shader uniform
- 纹理 ID
- 模板缓冲

第一版只加少量便捷接口：

```cpp
void setCameraMode(CameraMode mode);
void drawText(const std::string& text, float x, float y,
              float scale = 1.0f,
              glm::vec3 color = glm::vec3(1.0f));

void setCrosshair(bool enabled);
```

内部继续使用现有 `textRender`、`crossShader` 和 `sceneFBO`。

不建议顶层直接保存或传递 GL 对象。

---

## 12. 最先落地的改动顺序

### 第一批：能立刻让上层开发

1. 在 `gameEngine` 增加顶层公共方法：
   - `deltaTime`
   - `elapsedTime`
   - `keyPressed/keyDown/keyReleased`
   - `playerPosition/cameraPosition/cameraForward`
   - `focusedObject/raycastObject`
   - `setDoorOpen/toggleDoor`
   - `toggleFlashlight`

2. 将 `active()` 保持但拆成：
   - `beginFrame`
   - `updateInput`
   - `updatePhysics`
   - `updateScene`
   - `updateInteractions`
   - `render`
   - `endFrame`

3. 将全局模式变量迁移为 `gameEngine` 成员或由方法封装。

4. 删除重复入口 `render1()`，只保留 `gameEngine::run()`。

### 第二批：能持续扩展

1. 增加一个小型对象句柄表。
2. 增加常用交互动作：门、灯、照片、管道、物品。
3. 将硬编码交互分支集中到一个方法中。
4. 增加少量渲染配置：相机模式、文本、准星。

### 暂时不做

- 完整 ECS
- 通用资产管理器
- 异步加载
- 脚本系统
- 可视化编辑器
- 通用事件总线
- 手柄与重映射系统
- 底层重新实现或大规模重命名

---

## 13. 推荐的最小文件结构

不建议为了接口增加大量目录和抽象类。

建议只拆成：

```text
include/
  gameEngine.h       公共顶层接口
  input.h             可选的轻量输入快照

src/
  gameEngine.cpp      输入、帧流程和公共接口实现
  main.cpp            小型游戏入口
```

现有 Loader、Renderer、Physics、Shader 等继续保留原位置。

---

## 14. 最低实现验收标准

顶层示例应能写成：

```cpp
int main()
{
    gameEngine engine;

    engine.run([](gameEngine& game, float dt)
    {
        if (game.keyPressed(GLFW_KEY_F))
        {
            auto target = game.focusedObject();
            if (target)
                game.toggleDoor(*target);
        }

        if (game.keyPressed(GLFW_KEY_E))
            game.toggleFlashlight();
    });

    return 0;
}
```

这一版完成后应满足：

- 顶层不需要直接调用 `glfwPollEvents` 或 `glfwSwapBuffers`
- 顶层不需要直接修改 `flash_open`、`doormode` 等全局变量
- 顶层不需要访问 Jolt 类型
- 顶层不需要操作 GL VAO、FBO 和 Shader uniform
- 顶层可以读取相机、目标和按键状态
- 顶层可以开关门、灯和闪光灯
- Loader、Renderer、Physics 等底层可以继续存在，暂时不重写

---

## 15. 不要过度设计的边界

短期内不应该把精力放在：

- 为所有第三方库建立接口适配层
- 自动推断节点类型
- 完整场景序列化
- 通用组件反射
- 跨平台物理和渲染抽象
- UI 编辑器
- 多窗口和多世界

最重要的交付是：

> 顶层能在不理解现有底层实现的情况下，尽快写出门、灯、物品、玩家和相机逻辑。
