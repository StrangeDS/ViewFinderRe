# AGENTS.md

## 1. Project Overview

- **Composition**: An Unreal Engine 5 plugin `ViewFinderRe`, plus a nearly empty host project `ViewFinder`.
  Except for `Source/ViewFinder` (used only for `IMPLEMENT_PRIMARY_GAME_MODULE`), **all code and resources live in `Plugins/ViewFinderRe`**.
- **Engine**: `.uproject` targets UE 5.3; the code is kept compatible across 5.3 ~ 5.7 via version macros.
- **Platform**: Win64 only. Every module in the plugin declares `PlatformAllowList: ["Win64"]`.
- **Purpose**: Reproduce the three core mechanics of the game *ViewFinder* — photo ⇄ object, projection ⇄ object, and time rewind.
- **License**: MPL 2.0 ([LICENSE](LICENSE)). A learning project with no commercial intent.
- **Content management**: `.uasset` / `.umap` and similar assets are tracked by Git LFS.

### Terminology

Code identifiers are universal, but the READMEs name things differently — some Chinese renderings defy intuition, so searching the obvious term finds nothing. Use this table to look them up:

| Code identifier | Meaning | Chinese README term | English README term |
| --- | --- | --- | --- |
| `PhotoCatcher` | Camera Actor that takes photos; yields `Photo2D` + `Photo3D` | `相机` | `PhotoCatcher` |
| `Photo2D` | The holdable photo; holds a reference to `Photo3D` | `相片` | `Photo2D` |
| `Photo3D` | Non-physical; holds the view frustum and manages the entities inside the photo | `Photo3D` | `Photo3D` |
| `PhotoDecal` | Renders the projection through a decal; manages entity replacement | `贴花` | `Decal` |
| `Projection` | The image shown by the decal | `图案` / `投影` | `Projection` |
| `ViewFrustum` | The frustum volume, or its geometric shape | `视锥` | `View Frustum` |
| `PlaneActor` | A plane dedicated to showing the background (skybox, clouds) | `背景面` | `PlaneActor` / `Background Plane` |
| `StandIn` | A substitute that temporarily replaces the original Actor during photo-taking | `替身` | `Stand-In` |
| `Filter` | The camera's post-process filter (built on Custom Stencil) | `滤镜` | `Filter` |
| `Prefabricate` | Turning a scene into a reusable photo level | `预制` | `Prefabricate` |
| `Rewind` | Time rewind | `回溯` | `Rewind` |

### Decal Perspective Projection

The decal draws the captured image onto scene surfaces along the view frustum: the cross-section width at distance `d` is `2·d·tan(FOV/2)`, **growing linearly with distance**; but the decal projects with a **constant cross-section** along its own axis. Those two expansion rates disagree, so drawing directly yields perspective misalignment.

Hence the decal must be scaled inversely with distance: **small when near, large when far**, with the ratio set by FOV. The second correction keeps only the first hit surface — capture a separate SceneDepth and zero the opacity of pixels that are not on the first surface, otherwise the image bleeds through onto objects behind. This is also why the depth from `SCS_SceneColorSceneDepth` cannot be used directly and a separate capture is required.

Code: `AVFPhotoDecal::DrawDecal()`; material: `Content/Materials/Decal/M_Decal_Photolize`.

---

## 2. Consulting the README

Both READMEs run to about a thousand lines. Do not read them whole; locate what you need in two steps.

### 2.1 Step 1: Read only the table of contents

Both READMEs open with a collapsed TOC listing every section and anchor:

- Chinese ([README.zh.md](README.zh.md)): under `## :clipboard:目录`, up to `## 效果展示`.
- English ([README.md](README.md)): under `<details>` + `Table of Contents`, up to `## Showcase`.

Reading just that block gives you the overall structure.

### 2.2 Step 2: Locate the line number

Search for the heading text to get its line number, then read only that range. Match lines beginning with two to four `#` characters to enumerate every title at once.

Line numbers shift whenever the README gains or loses content, **so look them up every time and never memorize them**.

---

## 3. Directory Map

```
ViewFinder.uproject            # Enables the ViewFinderRe + ModelingToolsEditorMode plugins
Config/                        # Project-level config (rendering, collision channels, input, plugin settings)
Source/ViewFinder/             # Empty shell game module; do not add gameplay code here
docs/
  AGENTS.zh.md                 # Chinese working copy of this file (not read by tooling)
  ISSUE_2_SCOPE.md             # In-scope / out-of-scope items for one contribution
  VALIDATION.md                # A macOS + UE5.7 validation record (not an official support claim)
Plugins/ViewFinderRe/
  ViewFinderRe.uplugin         # Module list, platforms, plugin dependencies, localization targets
  Config/FilterPlugin.ini      # Extra files to package (currently an empty template)
  Resources/Icon128.png
  Content/
    Blueprints/  Inputs/  Maps/  Materials/  StaticMeshes/  Textures/
    Localization/ViewFinderRe/{en,zh}/ + ViewFinderRe.csv|manifest|locmeta
  Source/                      # Module sources; see the layering section below
```

`Content/` is listed in `.ignore`, but not every tool honours it. Search only `Source/`, `Config/`, and the READMEs — `Content/` holds generated localization data and LFS binaries that flood text searches.

---

## 4. Module Layers and Ownership

The plugin is organized in four layers. Before editing, decide which layer and which module the change belongs to. Touching base classes, interfaces, or several modules is not forbidden — but you must be able to explain the blast radius.

```
Layer 1  Shared utilities    VFCommon(PreDefault) / VFUObjsPool / VFUObjsRegistrar / VFStepsRecorder
Layer 2  Geometry + photo    VFGeometryBase → VFGSGeometryScript / VFGSGeometryScriptNative → VFGeometry
                             VFPhotoCommon → VFPhotoCatcher / VFPhotoDecal
Layer 3  Core integration    ViewFinderCore (the minimal usable set of photo + decal + rewind)
Layer 4  Demo + interaction  VFInteract / ViewFinderRe
Editor extension             VFPhotoCatcherEditor (depends on Layer 2's VFPhotoCatcher; editor builds only)
```

### 4.1 Where the Module Diagram and Module Notes Live

Both are in the README's `其它 > 模块图` section (English: `Others > Module Diagram`):

- **Dependency graph**: the mermaid block at the top of that section, showing group membership and dependency arrows.
- **Module breakdown**: the subsection immediately after it (English: `Module Breakdown`), with one `####` heading per module — **the heading is the module name** — describing its interfaces, subsystems, components, and settings classes.

### 4.2 A Few Structural Facts

- **`VFCommon` is the bottom layer**: the `VF_LOG` macro, the `UVFDeveloperSettingsCommon` base class, and the property-panel section registration all live here, and every module may depend on it.
- **The geometry strategy is a module-level Strategy pattern**: `VFGeometryBase` defines `IVFGeometryStrategyInterface`. Both implementation modules sit at `LoadingPhase: "None"` and are loaded explicitly by `FVFGeometryBaseModule::StartupModule()`. `VFGSGeometryScript` is loaded only when `GeometryScriptingCore` is already present, because it compiles against that plugin; keep it manual — making it auto-load breaks the build when the plugin is absent. `VFGSGeometryScriptNative` has no such dependency and is loaded unconditionally.
- **`VFGSNone`** is the no-op fallback, used when `GeometryStrategyClass` is invalid.
- **Plugin dependencies**: `GeometryProcessing` / `MeshModelingToolset` / `EnhancedInput` are required; `GeometryScripting` is `Optional: true` and off by default. Adding a required external plugin dependency would break "the plugin works standalone" — prefer porting the capability locally (see `VFGSGeometryScriptNative`).
- **Integrating a Pawn that is not `AVFCharacter`**: prefer the ready-made components in `ViewFinderRe` (`UVFEquipmentManagerComponent` / `UVFPhotoContainerManagerComponent` / `UVFTimeRewindComponent`) over editing the base class. Editing `AVFCharacter` is allowed, but every Blueprint that inherits it (`BP_VF_Character` and friends) is affected.

---

## 5. Code Conventions

The following are established conventions **inside the plugin**, kept for consistency with upstream code.

### 5.1 File Headers and Encoding

- Every `.h` / `.cpp` must start with a copyright notice. This is mandatory.
- The name field holds **the code contributor of that file**. Omit it when there is no clear contributor. Two forms:
  ```cpp
  // Copyright 2026, StrangeDS. All Rights Reserved.
  ```
  ```cpp
  // Copyright 2026. All Rights Reserved.
  ```
  Keep existing files' current line as-is — do not rewrite it or append names. For new files use the actual contributor; if it is AI-generated or has no clear contributor, use the unsigned form.
- UTF-8 without BOM, CRLF line endings.
- **No Chinese text in sources**; comments and log messages are English only. Chinese appears only in [README.zh.md](README.zh.md), [docs/](docs/), and in-game localization text stored in assets.
- Headers use `#pragma once`.

### 5.2 Formatting

What the code should look like:

- **Allman braces**: the opening brace goes **on its own line**, never at the end of a statement.
  ```cpp
  void Foo()          // ← like this
  {
      if (Bar)
      {
          ...
      }
  }
  ```
  The K&R style (`void Foo() {`) appears nowhere in this repository; do not introduce it.
- **Indentation**: the codebase mixes tabs and spaces, and it is not consistent even within a module. In `ViewFinderRe` / `ViewFinderCore`, `VFCharacter` and `VFPhotoContainer` use tabs, while the newer `VFEquipmentManagerComponent`, `VFPhotoContainerManagerComponent`, `VFTimeRewindComponent`, and `VFGenericIntegrationTests` use 4 spaces. **Follow the style of the file you are editing**; do not reindent whole files.
- **East const**: `const` goes on the **left** of the type — write `const T &Value`, not `T const &Value`. The two are equivalent in C++, differing only in where you place the keyword; the repository uses the former throughout.
- **Line width**: about 120 columns.
- **Formatter config files**: none have been introduced yet (neither `.clang-format` nor `.editorconfig`), and formatting is not strictly enforced. This is planned to be addressed later. Until then convention is maintained by hand — just follow the style of the file you are in.

### 5.3 Reflection and Naming (Plugin Conventions)

- Class prefixes follow UE convention: `UVF` (UObject/component), `AVF` (Actor), `IVF` (interface), `FVF` (struct/delegate), `EVF` (enum).
- Actor and component classes: `UCLASS(Blueprintable, ClassGroup = (ViewFinder))`, plus `meta = (BlueprintSpawnableComponent)` for components. Subsystems and internal-only components may omit `Blueprintable`.
- **`UPROPERTY` should be Blueprint-accessible by default.** Choose by purpose: `BlueprintReadWrite` (Blueprint read/write), `BlueprintReadOnly` (read-only), `BlueprintAssignable` (delegates). Only purely internal state (cached pointers, pool-internal arrays) or editor-only configuration may use a bare `UPROPERTY()`.
- Likewise, expose `UFUNCTION` to Blueprint where it makes sense: `BlueprintCallable` / `BlueprintPure` / `BlueprintNativeEvent`.
- Functions meant to be overridden in Blueprint use `BlueprintNativeEvent` plus the `_Implementation` suffix (interfaces work the same way; see `IVFStepsRecordInterface`).
- **Property categories** are `Category = "ViewFinder"`; sub-categories are functional groupings within the plugin — group them by feature. Existing ones include `ViewFinder|ClassSetting`, `ViewFinder|DMCompPool`, and `ViewFinder|UObjsRegistrar`; new features may add their own.
- **DeveloperSettings are the exception.** `UVFDeveloperSettingsCommon` overrides `GetCategoryName()` to return `ViewFinderRe`, so every settings entry already sits under that top-level category. Their property categories are therefore `Settings|...` (such as `Settings|GeometryStrategy`, `Settings|CompsPool`, `Settings|PhotoDecal`), never `ViewFinder|...`. `UVFInfoDeveloperSettings` declares no `Config` properties at all; it reads from the plugin descriptor.
- Editor-only logic is wrapped in `#if WITH_EDITOR`, and `CallInEditor` functions likewise appear only in the editor branch.
- Object pointer members are always `TObjectPtr<T>` + `UPROPERTY()`; never raw pointer members.

### 5.4 Logging and Assertions

- Log through `VF_LOG(Verbosity, Format, ...)` (defined in `VFLog.h`, category `LogViewFinderRe`), and identify the call site with `ANSI_TO_TCHAR(__FUNCTION__)` — portable, unlike the MSVC-only `__FUNCTIONW__`.
- **Assertions declare states that "logically cannot exist"**, i.e. invariants — such as "the parent must be a PrimitiveComponent" or "this pointer cannot be null here". They are neither input validation nor error handling:
  - Conditions the engine already guarantees (such as a non-null pointer after construction) use `check` / `checkf`;
  - Situations where content or configuration may be wrong but the user can fix it themselves (such as `bAllowCPUAccess` not enabled) use `ensureMsgf` / `ensureAlwaysMsgf` with a readable fix hint;
  - Failures triggered by external data (network, files, user input) are handled with return values or logs, never assertions.
- If an assertion fires during normal use, the design is wrong: turn it into an explicit error branch rather than loosening the assertion.

### 5.5 Settings

- Every configurable value lives in a `UCLASS(Config = ViewFinderReSettings, defaultconfig)` subclass of `UVFDeveloperSettingsCommon`. Only add a `[/Script/<Module>.<Class>]` section to [Config/DefaultViewFinderReSettings.ini](Config/DefaultViewFinderReSettings.ini) when overriding a default; a settings class that keeps its code defaults writes no ini section.
- To enumerate the existing settings classes, search for `UVFDeveloperSettingsCommon` under `Plugins/ViewFinderRe/Source` rather than trusting a list.

---

## 6. Engine Version Compatibility

**The target range is UE 5.3 ~ 5.7**, and one codebase must compile on all of them. The approach is to branch on the macros provided by `Runtime/Launch/Resources/Version.h`, for example:

```cpp
#include "Runtime/Launch/Resources/Version.h"

#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 6
    // Signatures that exist only in newer versions
#else
    // The older form
#endif
```

The `>= 6` above is only an example; the actual threshold depends on which version the API changed in. `ENGINE_PATCH_VERSION` is available too. Rules:

- When touching any engine API that differs across versions (`UDynamicMesh`, GeometryScript structs, `Array::Pop`, `UpdateTexture2D`, etc.), you must add a version-macro branch and state the covered version range in the commit message.
- `VFGeometryHeaders.h` mirrors intermediate structs taken from the GeometryScript plugin and exists specifically to isolate version differences. New fields must carry version macros.
- Do the minimal fix that compiles; do not refactor the compatibility layer along the way.
- If an engine version is unavailable and a change cannot be verified on it, say so plainly rather than claiming it passes.

---

## 7. Automated Tests

### 7.1 Current State

Test file: [VFGenericIntegrationTests.cpp](Plugins/ViewFinderRe/Source/ViewFinderRe/Private/Tests/VFGenericIntegrationTests.cpp), built on UE's native **Automation Test** framework (`IMPLEMENT_SIMPLE_AUTOMATION_TEST`). Test names all start with `ViewFinderRe.` and fall into two groups:

- `ViewFinderRe.Core.*` and `ViewFinderRe.Components.*` — pure logic and lifecycle, flagged `EditorContext | EngineFilter`;
- `ViewFinderRe.Integration.CapturePlaceWithoutManager` — the photo-and-place flow against a real RHI, additionally flagged `NonNullRHI`.

To get the current list, read the test names out of the file rather than trusting this summary.

**Automated tests are supported only on UE 5.6 and above.** The whole test file is guarded by `#if WITH_DEV_AUTOMATION_TESTS && ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 6`, so it is not compiled at all on 5.3 ~ 5.5.

### 7.2 How to Run Them

Automation tests register when the editor starts. Two entry points:

**Option A: inside the editor** (shows per-test results)
`Window > Developer Tools > Session Frontend` → `Automation` tab → type `ViewFinderRe` in the filter → tick the tests → `Start Tests`.

**Option B: command line** (good for regressions and scripting)
Two prerequisites: the tests must actually compile in (see the version limits under "Current State" above), and the build configuration must define `WITH_DEV_AUTOMATION_TESTS` (on by default in Development editor builds).

```powershell
# Point these at your own engine install and project path
$UE   = "<engine root>"
$Proj = "<project root>\ViewFinder.uproject"

& "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $Proj `
  -ExecCmds="Automation RunTests ViewFinderRe" `
  -unattended -nopause -nullrhi `
  -testexit="Automation Test Queue Empty"
```

- `-nullrhi` skips rendering; drop it when running `ViewFinderRe.Integration.CapturePlaceWithoutManager`, which needs a real RHI.
- Results go to the project's `Saved/` by default; use `-ReportExportPath=<dir>` to redirect them.
- To run a single test, give the full filter after `RunTests`, e.g. `Automation RunTests ViewFinderRe.Components.CameraFallback`.

### 7.3 Adding a Test

- Put it in the `Tests/` directory and name it `ViewFinderRe.<area>.<testname>` (areas such as `Core`, `Components`, `Integration`).
- Build the test world with `FTestWorldWrapper` (see `VFTests::FWorld` in the file); it creates the world, runs `BeginPlay`, advances frames, and collects errors (`Context.ForwardErrorMessages(this)`).
- Always call `ForwardErrorMessages` before the test ends, or engine-side errors will not count toward the result.
- Meshes used in Boolean-operation fixtures must have `bAllowCPUAccess = true`. The existing tests set it in memory and restore it with `ON_SCOPE_EXIT` — follow that pattern and never modify the asset persistently.
- Use `TestTrue` / `TestEqual` / `TestNotNull` to produce readable assertion messages rather than relying on return values.

### 7.4 Manual Testing Floor

For what automation does not cover (editor workflows, prefabricated photos, visual quality), at minimum run through: pick up camera → take photo → place → rewind → place again.

---

## 8. Assets and Localization

- **`.uasset` / `.umap` go through Git LFS** (see [.gitattributes](.gitattributes)); `png/jpg/fbx/wav` and similar are in LFS as well. **Never hand-edit binary assets** — always change them through the editor.
- **Localization**: the plugin ships a Localization Target `ViewFinderRe` (loaded `Always`). Everything under `Content/Localization/ViewFinderRe/` is generated output:

  | File | Purpose |
  | --- | --- |
  | `ViewFinderRe.manifest` | All collected translatable entries |
  | `ViewFinderRe.csv` | Running word-count export |
  | `ViewFinderRe.locmeta` | Native language and compiled languages |
  | `ViewFinderRe_Conflicts.txt` | Conflict report between exported and existing translations |
  | `{en,zh}/ViewFinderRe.archive` | Per-language translation source |
  | `{en,zh}/ViewFinderRe.locres` | Compiled runtime resources |

  After changing UMG text, work through: export → translate → compile, keeping manifest / archive / locres in sync. Chinese is the native language; English is the translation.
- **Chinese is the authoritative documentation language for the READMEs**: [README.zh.md](README.zh.md) is primary and [README.md](README.md) is its English translation. Both must be updated together.
- **This file works the other way round**: [AGENTS.md](AGENTS.md) at the repository root is the official version and the only one tooling reads. [docs/AGENTS.zh.md](docs/AGENTS.zh.md) is a Chinese working copy for the maintainer to review and edit; tooling never reads it and it carries no authority. When revising these instructions, edit the Chinese copy first, then regenerate the English from it so the two stay in step.
- **After editing either copy, verify they still match.** Compare the top two heading levels; both files should have 11 `##` and 15 `###`, in the same order.

---

## 9. Commit Conventions

- Commit messages may be in Chinese or English.
- **Format: a summary line first, then per-module details on following lines.** The summary uses a Conventional Commits prefix to convey the intent; the body carries one detail per line, written as `tag: summary`.

  ```
  fix: correct the decal's relative position

  module PhotoDecal: rework the update logic
  blueprint BP_PhotoDecalSteppable_Hide: bring the related functions in line
  ```

- Summary prefixes: `fix:` defect, `feat:` feature, `refactor:` restructuring with no behavior change, `docs:` documentation, `test:` tests, `chore:` chores/dependencies/build.
- Details can be as fine-grained as a module, sub-feature, or file — one per line. For a small single-module change the body may be a single line or omitted entirely.
- One commit does one thing. Pure formatting or reordering goes in its own commit, never mixed into behavior changes.
- If behavior changes, update the docs in the same effort: [README.zh.md](README.zh.md) + [README.md](README.md) (plus [docs/](docs/) when warranted).

---

## 10. Pitfall List

| Pitfall | Symptom | Handling |
| --- | --- | --- |
| `bAllowCPUAccess` | Fine in the editor, but Boolean operations fail in a packaged build; an `ensure` fires at runtime | Static meshes involved in Boolean operations must have Allow CPU Access enabled |
| VSM vs SceneCapture conflict | Captured shadows are blocky or missing | Use ShadowMaps, `r.Shadow.Virtual.Enable=0` (already configured) |
| CustomDepth without Stencil | Filters stop working entirely | `r.CustomDepth=3` (already configured) |
| Missing collision channel / preset | The frustum detects nothing | The `ViewFrustum` channel and preset live in [Config/DefaultEngine.ini](Config/DefaultEngine.ini); copy them over when migrating |
| DMComp set as the root component | Crash when copying the Actor | `UVFDynamicMeshComponent::Init` carries an `ensureAlwaysMsgf`; detach and reattach around copying |
| Deletion order for prefabricated photos | Deleting the `_Photo` level first crashes the editor | Delete the generated Texture / MIC assets first, then the level |
| Frustum overlap detection intermittently fails | Some objects cannot be photographed | A known defect, hard to diagnose; changing angle or position, or retrying, works around it |
| Cross-version API differences | An engine upgrade breaks compilation across the board | See "Engine Version Compatibility"; add version macros |
| GeometryScript modules auto-loaded | Compilation fails when the plugin is absent | `VFGSGeometryScript` must stay `LoadingPhase: None`; it builds against `GeometryScriptingCore` |

---

## 11. Workflow Conventions

1. **Locate before editing**: first decide which layer and module the change belongs to (see "Module Layers and Ownership"), then look up the matching README section using the steps in "Consulting the README". Cross-layer changes are not forbidden, but think the blast radius through first.
2. **Read the neighbouring files in the same module before editing**: indentation, comment density, and delegate naming are usually already established there.
3. **Things not to do**:
   - Do not add third-party dependencies or submodules;
   - Do not introduce formatter config files or CI (continuous integration, e.g. GitHub Actions) pipelines on your own — formatting will be handled uniformly by the maintainers later, and introducing it early would cause a repository-wide reindentation;
   - Do not hand-edit `.uasset` / `.umap` / `.locres`;
   - Do not delete `#if` version guards or `WITH_EDITOR` guards just to make something compile;
   - Do not reindent in bulk or rename public APIs;
   - Do not change the engine association in `ViewFinder.uproject`; it breaks other collaborators' environments.
4. **When local verification is impossible** (missing engine version, tests cannot run, etc.), say plainly that it is unverified rather than claiming it passes.
