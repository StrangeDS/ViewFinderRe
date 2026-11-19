# AGENTS.md（中文副本）

> 本文件是供审阅与修改的中文副本，工具不读取。正式版为仓库根目录的 [AGENTS.md](../AGENTS.md)。

## 1. 项目概览

- **构成**：一个 Unreal Engine 5 插件 `ViewFinderRe`，外加一个几乎为空的宿主项目 `ViewFinder`。
  除 `Source/ViewFinder`（仅用于 `IMPLEMENT_PRIMARY_GAME_MODULE`）外，**所有代码与资源都在 `Plugins/ViewFinderRe` 内**。
- **引擎**：`.uproject` 关联 UE 5.3，代码通过版本宏兼容 5.3 ~ 5.7。
- **平台**：仅 Win64，插件内所有模块都声明 `PlatformAllowList: ["Win64"]`。
- **定位**：复刻游戏《ViewFinder》的三套核心机制——照片⇄物体、投影⇄物体、时间回溯。
- **许可**：MPL 2.0（[LICENSE](../LICENSE)）。学习项目，无商业目的。
- **内容管理**：`.uasset` / `.umap` 等资产由 Git LFS 管理。

### 术语

代码标识符是通用的，但 README 里的叫法不同——中文版部分译名与直觉有出入，按直觉搜索会一无所获。下表用于定位：

| 代码标识 | 含义 | 中文版叫法 | 英文版叫法 |
| --- | --- | --- | --- |
| `PhotoCatcher` | 拍照相机 Actor，产出 `Photo2D` + `Photo3D` | `相机` | `PhotoCatcher` |
| `Photo2D` | 可持有的相片，持有 `Photo3D` 引用 | `相片` | `Photo2D` |
| `Photo3D` | 无实体，持有视锥，管理相片内实体 | `Photo3D` | `Photo3D` |
| `PhotoDecal` | 用贴花表现投影，管理实体替换 | `贴花` | `Decal` |
| `Projection` | 贴花显示的图案 | `图案` / `投影` | `Projection` |
| `ViewFrustum` | 视锥体，或其几何形状 | `视锥` | `View Frustum` |
| `PlaneActor` | 专用于显示背景（天空盒、云层）的面 | `背景面` | `PlaneActor` / `Background Plane` |
| `StandIn` | 拍照时临时替换原 Actor 的替身 | `替身` | `Stand-In` |
| `Filter` | 相机后处理滤镜（基于 Custom Stencil） | `滤镜` | `Filter` |
| `Prefabricate` | 把场景处理成可复用的照片关卡 | `预制` | `Prefabricate` |
| `Rewind` | 时间回溯 | `回溯` | `Rewind` |

### 贴花透视投影

贴花把捕获的图像按视锥绘到场景表面：距离 `d` 处的截面宽度为 `2·d·tan(FOV/2)`，**随距离线性变宽**；但贴花沿自身轴向是**等截面**投射的。两者扩张率不一致，直接绘会透视错位。

所以贴花须按距离反向缩放：**近小远大**，比例由 FOV 决定。第二条修正是只保留第一个命中面——另捕一张 SceneDepth，把非首个面的像素不透明度置 0，否则图案会穿透到后方物体。也正因如此不能直接用 `SCS_SceneColorSceneDepth` 的深度，必须单独捕获。

代码见 `AVFPhotoDecal::DrawDecal()`；材质 `Content/Materials/Decal/M_Decal_Photolize`。

---

## 2. 查阅 README

两份 README 都很长（千行量级），不要整份读，按两步定位。

### 2.1 第一步：只读目录

两份 README 开头都有折叠目录块，列出全部章节与锚点：

- 中文版（[README.zh.md](../README.zh.md)）：`## :clipboard:目录` 之下，到 `## 效果展示` 为止。
- 英文版（[README.md](../README.md)）：`<details>` + `Table of Contents` 之下，到 `## Showcase` 为止。

只读该目录块即可掌握整体结构。

### 2.2 第二步：定位行号

搜索标题文本拿到行号，再只读那一段。匹配以两到四个 `#` 开头的行，可一次列出全部标题。

README 增删内容后行号会偏移，**每次都重新查，不要记行号**。

---

## 3. 目录地图

```
ViewFinder.uproject            # 启用插件 ViewFinderRe + ModelingToolsEditorMode
Config/                        # 项目级配置（渲染、碰撞通道、输入、插件设置）
Source/ViewFinder/             # 空壳游戏模块，不要往里加业务代码
docs/
  AGENTS.zh.md                 # 本文档的中文副本，工具不读取
  ISSUE_2_SCOPE.md             # 某次贡献的收录/排除范围
  VALIDATION.md                # 一次 macOS + UE5.7 的验证记录（非官方支持结论）
Plugins/ViewFinderRe/
  ViewFinderRe.uplugin         # 模块清单、平台、插件依赖、本地化目标
  Config/FilterPlugin.ini      # 打包附加文件（当前为空模板）
  Resources/Icon128.png
  Content/
    Blueprints/  Inputs/  Maps/  Materials/  StaticMeshes/  Textures/
    Localization/ViewFinderRe/{en,zh}/ + ViewFinderRe.csv|manifest|locmeta
  Source/                      # 模块源码，见下节分层
```

`Content/` 已列入 [.ignore](../.ignore)，但并非所有工具都尊重它。搜索只限 `Source/`、`Config/` 和两份 README——`Content/` 里是生成的本地化数据与 LFS 二进制，会淹没文本搜索。

---

## 4. 模块分层与归属

插件按四层组织，动手前先判断改动属于哪一层、哪个模块。改基类、改接口、改多个模块都不是禁区，但要能说清影响面。

```
第 1 层 公共工具      VFCommon(PreDefault) / VFUObjsPool / VFUObjsRegistrar / VFStepsRecorder
第 2 层 几何与拍照    VFGeometryBase → VFGSGeometryScript / VFGSGeometryScriptNative → VFGeometry
                      VFPhotoCommon → VFPhotoCatcher / VFPhotoDecal
第 3 层 核心整合      ViewFinderCore（照片 + 贴花 + 回溯的最小可用集合）
第 4 层 演示与交互    VFInteract / ViewFinderRe
编辑器扩展            VFPhotoCatcherEditor（依赖第 2 层的 VFPhotoCatcher，仅编辑器构建）
```

### 4.1 模块图与各模块说明的位置

都在 README 的 `其它 > 模块图` 章节（英文版 `Others > Module Diagram`）：

- **依赖图**：该章节开头的 mermaid 代码块，含各模块的分组与依赖箭头。
- **模块拆解**：紧随其后的子章节（英文版 `Module Breakdown`），每个模块一个 `####` 小标题，**标题即模块名**，说明其接口、子系统、组件与设置类。

### 4.2 几条结构性事实

- **`VFCommon` 是最底层**：`VF_LOG` 宏、`UVFDeveloperSettingsCommon` 基类、属性面板分区注册都在这里，任何模块都可依赖。
- **几何策略是模块级策略模式**：`VFGeometryBase` 定义 `IVFGeometryStrategyInterface`。两个实现模块都在 `LoadingPhase: "None"`，由 `FVFGeometryBaseModule::StartupModule()` 显式加载：`VFGSGeometryScript` 仅在 `GeometryScriptingCore` 已存在时才加载，因为它要针对该插件编译——保持手动加载，改成自动加载后缺插件就会编译失败；`VFGSGeometryScriptNative` 无此依赖，无条件加载。
- **`VFGSNone`** 是空实现兜底，`GeometryStrategyClass` 非法时回退到它。
- **插件依赖**：`GeometryProcessing` / `MeshModelingToolset` / `EnhancedInput` 必需；`GeometryScripting` 为 `Optional: true` 且默认关闭。新增必需的外部插件依赖会破坏"插件可独立使用"，需要的能力优先本地移植（见 `VFGSGeometryScriptNative`）。
- **非 `AVFCharacter` 的 Pawn 集成**：优先用 `ViewFinderRe` 里现成的组件（`UVFEquipmentManagerComponent` / `UVFPhotoContainerManagerComponent` / `UVFTimeRewindComponent`），而非改基类。改 `AVFCharacter` 也可以，但所有继承它的蓝图（`BP_VF_Character` 等）都会受影响。

---

## 5. 代码约定

以下均为**插件内**的既定风格，用于保持与上游代码一致。

### 5.1 文件头与编码

- 每个 `.h` / `.cpp` 首行都要有版权声明，这一条是硬性的。
- 署名栏填**该文件的代码贡献者**，没有明确贡献者则省略，两种形式：
  ```cpp
  // Copyright 2026, StrangeDS. All Rights Reserved.
  ```
  ```cpp
  // Copyright 2026. All Rights Reserved.
  ```
  已有文件沿用原行，不改写、不追加名字；新建文件按实际贡献者填写，AI 生成或无明确贡献者时用无署名形式。
- UTF-8 无 BOM，CRLF 行尾。
- **源码里不出现中文**，注释与日志一律英文。中文只出现在 [README.zh.md](../README.zh.md)、[docs/](.) 和资产内的本地化文本里。
- 头文件用 `#pragma once`。

### 5.2 格式

本节讲"长什么样"：

- **Allman 大括号**：左大括号**另起一行**，不跟语句末尾。
  ```cpp
  void Foo()          // ← 这样
  {
      if (Bar)
      {
          ...
      }
  }
  ```
  与之相对的 K&R 风格（`void Foo() {`）仓库内一处都没有，不要引入。
- **缩进**：整仓 Tab 与空格混用，模块内部也不统一。`ViewFinderRe` / `ViewFinderCore` 中 `VFCharacter`、`VFPhotoContainer` 等用 Tab，较新的 `VFEquipmentManagerComponent`、`VFPhotoContainerManagerComponent`、`VFTimeRewindComponent`、`VFGenericIntegrationTests` 用 4 空格。**跟随所在文件的风格**，不要整文件重排。
- **east const**：`const` 写类型**左侧**——`const T &Value`，不写 `T const &Value`。两者 C++ 里等价，仅书写位置不同，仓库统一前者。
- **行宽**：约 120 列。
- **格式化配置文件**：暂时没有引入（`.clang-format` / `.editorconfig` 均无），代码没有严格规范格式，未来将会进行处理。因此现状靠惯例维持，改动时跟随所在文件的风格即可。

### 5.3 反射与命名（插件内规范）

- 类名前缀遵循 UE 规范：`UVF`（UObject/组件）、`AVF`（Actor）、`IVF`（接口）、`FVF`（结构/委托）、`EVF`（枚举）。
- Actor / 组件类：`UCLASS(Blueprintable, ClassGroup = (ViewFinder))`，组件追加 `meta = (BlueprintSpawnableComponent)`。子系统与仅内部使用的组件可省略 `Blueprintable`。
- **`UPROPERTY` 默认要能被蓝图访问**。按用途选择：`BlueprintReadWrite`（蓝图可读写）、`BlueprintReadOnly`（只读）、`BlueprintAssignable`（委托）。只有纯内部状态（缓存指针、池内部数组）或仅编辑器使用的配置才允许裸 `UPROPERTY()`。
- 同理，`UFUNCTION` 能暴露给蓝图就暴露：`BlueprintCallable` / `BlueprintPure` / `BlueprintNativeEvent`。
- 蓝图可覆写的函数用 `BlueprintNativeEvent` + `_Implementation` 后缀（接口同理，见 `IVFStepsRecordInterface`）。
- **属性分类** `Category = "ViewFinder"`；子分类是插件下的功能分组，按功能划分即可，已有 `ViewFinder|ClassSetting`、`ViewFinder|DMCompPool`、`ViewFinder|UObjsRegistrar`，新增功能可另开。
- **DeveloperSettings 是例外。** `UVFDeveloperSettingsCommon` 重写了 `GetCategoryName()`，返回 `ViewFinderRe`，所以每个设置项本身已挂在该顶级分类下。它们的属性分类因此是 `Settings|...`（如 `Settings|GeometryStrategy`、`Settings|CompsPool`、`Settings|PhotoDecal`），不会是 `ViewFinder|...`。`UVFInfoDeveloperSettings` 不声明任何 `Config` 属性，值来自插件描述符。
- 仅编辑器的逻辑用 `#if WITH_EDITOR` 包裹，`CallInEditor` 函数同样只出现在编辑器分支。
- 对象指针成员一律 `TObjectPtr<T>` + `UPROPERTY()`，不要裸指针成员。

### 5.4 日志与断言

- 日志统一用 `VF_LOG(Verbosity, Format, ...)`（定义在 `VFLog.h`，分类 `LogViewFinderRe`），消息里用 `ANSI_TO_TCHAR(__FUNCTION__)` 标识位置——可移植，而 `__FUNCTIONW__` 是 MSVC 专有扩展。
- **断言声明"逻辑上不应该存在"的状态**，即不变量——如"父级一定是 PrimitiveComponent""这里指针不可能为空"。它不是输入校验，也不是错误处理：
  - 引擎已保证的条件（如构造后的非空指针）用 `check` / `checkf`；
  - 内容或配置可能出错、但用户能自行修复的（如未开启 `bAllowCPUAccess`）用 `ensureMsgf` / `ensureAlwaysMsgf`，并给出修复提示；
  - 由外部数据触发的失败（网络、文件、用户输入）用返回值或日志处理，不要断言。
- 断言若在正常使用中被触发，说明设计有问题，应改为显式错误分支，而不是放宽断言。

### 5.5 配置项

- 可配置项都是 `UCLASS(Config = ViewFinderReSettings, defaultconfig)` 的 `UVFDeveloperSettingsCommon` 子类。只有在需要覆盖默认值时，才在 [Config/DefaultViewFinderReSettings.ini](../Config/DefaultViewFinderReSettings.ini) 加 `[/Script/<Module>.<Class>]` 段；沿用代码默认值的设置类不写 ini 段。
- 要枚举现有设置类，在 `Plugins/ViewFinderRe/Source` 下搜索 `UVFDeveloperSettingsCommon`，不要背清单。

---

## 6. 引擎版本兼容

**目标范围是 UE 5.3 ~ 5.7**，同一份代码要在这些版本上都能编译。做法是用 `Runtime/Launch/Resources/Version.h` 提供的宏做分支，例如：

```cpp
#include "Runtime/Launch/Resources/Version.h"

#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 6
    // 只在新版本存在的签名
#else
    // 旧版本的写法
#endif
```

上面的 `>= 6` 只是举例，实际阈值按具体 API 变化的版本而定；`ENGINE_PATCH_VERSION` 也可用。规则：

- 改动任何跨版本有差异的引擎 API（`UDynamicMesh`、GeometryScript 的结构体、`Array::Pop`、`UpdateTexture2D` 等）时，必须加版本宏分支，并在提交信息里写明覆盖的版本范围。
- `VFGeometryHeaders.h` 是从 GeometryScript 插件镜像过来的中间结构体集合，专门用来隔离版本差异。新增字段要带版本宏。
- 只做"能编译的最小修复"，不要顺手重构兼容层。
- 没有对应引擎版本就无法验证的改动，交付时如实说明未验证。

---

## 7. 自动化测试

### 7.1 现状

测试文件：[VFGenericIntegrationTests.cpp](../Plugins/ViewFinderRe/Source/ViewFinderRe/Private/Tests/VFGenericIntegrationTests.cpp)，用的是 UE 原生的 **Automation Test** 框架（`IMPLEMENT_SIMPLE_AUTOMATION_TEST`）。测试名统一以 `ViewFinderRe.` 开头，分两组：

- `ViewFinderRe.Core.*`、`ViewFinderRe.Components.*` —— 纯逻辑与生命周期，flags 为 `EditorContext | EngineFilter`；
- `ViewFinderRe.Integration.CapturePlaceWithoutManager` —— 真实 RHI 的拍照+放置流程，额外带 `NonNullRHI`。

要拿到当前清单，直接从文件里读测试名，不要信任这段概述。

**自动化测试仅在 UE 5.6 及以上版本支持。** 整个测试文件由 `#if WITH_DEV_AUTOMATION_TESTS && ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 6` 守卫，在 5.3 ~ 5.5 下不参与编译。

### 7.2 怎么跑

自动化测试在编辑器启动时注册，两种入口：

**方式 A：编辑器内**（能看到逐项结果）
`Window > Developer Tools > Session Frontend` → `Automation` 标签 → 过滤器输入 `ViewFinderRe` → 勾选用例 → `Start Tests`。

**方式 B：命令行**（适合回归、可脚本化）
前置两条：用例能编译进去（见上面"现状"的版本限制），构建配置带 `WITH_DEV_AUTOMATION_TESTS`（Development 编辑器构建默认开启）。

```powershell
# 指向你自己的引擎安装目录与工程路径
$UE   = "<引擎根目录>"
$Proj = "<工程根目录>\ViewFinder.uproject"

& "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $Proj `
  -ExecCmds="Automation RunTests ViewFinderRe" `
  -unattended -nopause -nullrhi `
  -testexit="Automation Test Queue Empty"
```

- `-nullrhi` 跳过渲染；跑 `ViewFinderRe.Integration.CapturePlaceWithoutManager` 时去掉它，该用例需要真实 RHI。
- 结果默认输出到工程 `Saved/`，可用 `-ReportExportPath=<目录>` 指定。
- 只跑单个用例，把过滤器写全即可，如 `Automation RunTests ViewFinderRe.Components.CameraFallback`。

### 7.3 加新用例

- 放在 `Tests/` 目录，命名沿用 `ViewFinderRe.<区域>.<用例名>`（区域如 `Core`、`Components`、`Integration`）。
- 用 `FTestWorldWrapper` 建测试世界（见文件内 `VFTests::FWorld`），它负责创建世界、`BeginPlay`、逐帧推进与错误汇总（`Context.ForwardErrorMessages(this)`）。
- 用例结束前必须调用 `ForwardErrorMessages`，否则引擎侧错误不计入结果。
- 布尔运算夹具的网格须 `bAllowCPUAccess = true`。现有用例在内存中临时置位、用 `ON_SCOPE_EXIT` 还原——沿用此法，不要持久改资产。
- 用 `TestTrue` / `TestEqual` / `TestFailed` / `TestNotNull` 给出可读断言文本，不要只靠返回值。

### 7.4 手测底线

自动化覆盖不到的部分（编辑器工作流、预制照片、视觉效果），至少走一遍：取相机 → 拍照 → 放置 → 回溯 → 再放置。

---

## 8. 资产与本地化

- **`.uasset` / `.umap` 走 Git LFS**（见 [.gitattributes](../.gitattributes)），`png/jpg/fbx/wav` 等同样在 LFS 中。**不要手工编辑二进制资产**，一律通过编辑器修改。
- **本地化**：插件自带 Localization Target `ViewFinderRe`（`Always` 加载）。`Content/Localization/ViewFinderRe/` 下全是导出产物：

  | 文件 | 作用 |
  | --- | --- |
  | `ViewFinderRe.manifest` | 收集到的全部可翻译条目 |
  | `ViewFinderRe.csv` | 逐次导出的字数统计表 |
  | `ViewFinderRe.locmeta` | 原生语言与已编译语言列表 |
  | `ViewFinderRe_Conflicts.txt` | 导出译文与既有译文的冲突报告 |
  | `{en,zh}/ViewFinderRe.archive` | 各语言的译文源 |
  | `{en,zh}/ViewFinderRe.locres` | 编译后的运行时资源 |

  改 UMG 文案后依次做：导出 → 翻译 → 编译，并保持 manifest / archive / locres 同步。中文为原生语言，英文为翻译语言。
- **README 以中文为主维护版本**：[README.zh.md](../README.zh.md) 为主，[README.md](../README.md) 为其英文翻译，两份须同步修改。
- **本文档的关系相反**：[AGENTS.md](../AGENTS.md) 是正式版，也是工具唯一读取的版本；中文副本是供维护者审阅与修改的工作版本，工具不会读取，也不具权威性。修订规则时先改中文副本，再据此重新生成英文版，使两份保持一致。
- **改完任一份都要核对是否仍然对应。** 没有机制自动保证这一点。比对前两级标题；两份文件都应有 11 个 `##` 和 15 个 `###`，顺序一致。

---

## 9. 提交规范

- 提交信息可用中文或英文。
- **格式：第一行大标题，换行后按模块列细项。** 大标题用 Conventional Commits 前缀概括主旨；正文一行一个细项，写成 `标签: 简述`。

  ```
  fix: 修正贴花相对位置

  模块PhotoDecal: 重构更新逻辑
  蓝图BP_PhotoDecalSteppable_Hide: 相关函数同步
  ```

- 大标题前缀：`fix:` 缺陷、`feat:` 功能、`refactor:` 重构（行为不变）、`docs:` 文档、`test:` 测试、`chore:` 杂项/依赖/构建。
- 细项粒度可细到模块、子功能或文件，一行一条；单模块小改可只写一行，甚至省略正文。
- 一次提交只做一件事；纯格式化或重排单独提交，不混进功能改动。
- 改了行为就同步改文档：[README.zh.md](../README.zh.md) + [README.md](../README.md)（必要时补 [docs/](.)）。

---

## 10. 踩坑清单

| 坑 | 表现 | 处理 |
| --- | --- | --- |
| `bAllowCPUAccess` | 编辑器正常，打包后布尔运算失败；运行时 `ensure` 报错 | 参与布尔运算的静态网格须开启 Allow CPU Access |
| VSM 与 SceneCapture 冲突 | 捕获的阴影块状或缺失 | 用 ShadowMaps，`r.Shadow.Virtual.Enable=0`（已配置） |
| CustomDepth 未开 Stencil | 滤镜完全失效 | `r.CustomDepth=3`（已配置） |
| 缺少碰撞通道/预设 | 视锥检测不到物体 | `ViewFrustum` 通道与预设在 [Config/DefaultEngine.ini](../Config/DefaultEngine.ini)，迁移时一并复制 |
| DMComp 被设为根组件 | 复制 Actor 时崩溃 | `UVFDynamicMeshComponent::Init` 有 `ensureAlwaysMsgf`；复制前后需 detach/reattach |
| 预制照片删除顺序 | 先删 `_Photo` 关卡导致编辑器崩溃 | 先删生成的 Texture / MIC 资产，再删关卡 |
| 视锥重叠检测偶发失效 | 拍不到某些物体 | 已知缺陷，排查难度较大；改角度/位置或重试可绕过 |
| 跨版本 API 差异 | 升级引擎后整片编译失败 | 见"引擎版本兼容"一节，加版本宏 |
| GeometryScript 模块被自动加载 | 未装插件时编译不过 | `VFGSGeometryScript` 必须保持 `LoadingPhase: None`，它依赖 `GeometryScriptingCore` |

---

## 11. 工作流约定

1. **先定位再改**：先判断改动属于哪一层、哪个模块（见"模块分层与归属"），再按"查阅 README"的步骤查对应章节。跨层改动不是禁区，但要先想清影响面。
2. **改之前读同模块的邻居文件**：缩进、注释密度、委托命名通常已由它们确立。
3. **不要做的事**：
   - 不要新增第三方依赖或子模块；
   - 不要自行引入格式化配置文件或 CI（持续集成，如 GitHub Actions）流水线——格式规范由维护者后续统一处理，提前引入会造成全仓重排；
   - 不要手工编辑 `.uasset` / `.umap` / `.locres`；
   - 不要为"让编译通过"而删掉 `#if` 版本守卫或 `WITH_EDITOR` 守卫；
   - 不要批量重排缩进、重命名公共 API；
   - 不要改 `ViewFinder.uproject` 的引擎关联版本，会打断其他协作者环境。
4. **无法在本机验证时**（缺引擎版本、跑不了测试等），如实说明未验证，不要宣称通过。
