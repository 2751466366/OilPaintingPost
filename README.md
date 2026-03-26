# OilPaintingPost（油画风后处理插件）

本插件通过 **`ISceneViewExtension` + RDG ScreenPass + Global Shader** 的方式，在引擎后处理链路中插入一个全屏像素着色器 Pass，实现“油画风”屏幕特效。

## 效果截图

![OilPaintingPost 效果截图](./ScreenShot/screen_shot.png)

---

## 概述

- **C++**：使用 `ISceneViewExtension` 在后处理阶段订阅 `Tonemap`，并在 **Tonemap 之后**插入一个 RDG 全屏 Pass（ScreenPass）。
- **Shader**：用 **Global Shader**（像素着色器）实现油画算法，并通过插件的 Shader 目录映射让引擎编译/加载对应 `.usf`。
- **加载时机**：模块选择较早的加载阶段（`PostConfigInit`），避免 Global Shader 类型注册过晚导致引擎断言/无法编译的问题。

---

## 效果算法

1. **块面化平滑**：采用 Kuwahara 思路（局部窗口分区统计，选择“变化最小”的区域代表色）生成油画式色块效果，并尽量保留边缘结构。
2. **颜色分层（Posterize）**：对 Kuwahara 输出做颜色分层量化。
3. **深度描边（Depth Outline）**：基于 SceneDepth 的 DeviceZ 差分检测边缘，压低边缘的颜色。
4. **颗粒感**：叠加高频噪声，模拟画布/颜料颗粒。
5. **强度控制**：将风格化结果与原始画面按可调强度混合，便于从“轻微风格化”到“强油画”过渡。

> 编译条件：`FOilPaintingPS::ShouldCompilePermutation()` 仅在 **SM5**（`ERHIFeatureLevel::SM5`）下编译。

---

## 使用方法

### 1) 安装/启用

- 把插件放到工程 `Plugins/OilPaintingPost/`。
- 在 Unreal Editor 中：
  - `Edit -> Plugins` 搜索 `Oil Painting Post Process`
  - 勾选启用后重启编辑器

### 2) 运行与调参（Console Variables）

本插件所有参数均可在运行时通过控制台实时调整（RenderThreadSafe）。

- **开关**
  - `r.OilPaintingPost.Enable 0/1`
    - `0`：关闭
    - `1`：开启

- **风格参数**
  - `r.OilPaintingPost.Strength [0..1]`
    - 整体混合强度，0=原图，1=完全油画
  - `r.OilPaintingPost.BlurRadius`
    - Kuwahara 窗口半径（像素意义上的采样半径；shader 内部会 clamp 到合理范围）
  - `r.OilPaintingPost.NoiseStrength [0..1]`
    - 颗粒噪声强度

你可以在编辑器输出日志/控制台中直接输入，例如：

```text
r.OilPaintingPost.Enable 1
r.OilPaintingPost.Strength 0.8
r.OilPaintingPost.BlurRadius 4
r.OilPaintingPost.NoiseStrength 0.1
```

---

## 文件结构

- `Source/OilPaintingPost/Private/OilPaintingPostModule.cpp`
  - 注册 Shader 目录映射
  - 在 `OnPostEngineInit` 回调里注册 `FOilPaintingViewExtension`
- `Source/OilPaintingPost/Private/OilPaintingViewExtension.cpp`
  - 订阅 `EPostProcessingPass::Tonemap`
  - 在 RDG 中创建输出并调用 `AddDrawScreenPass()`
  - 定义并注册 `FOilPaintingPS`（Global Shader）
- `Shaders/OilPainting.usf`
  - `MainPS()`：Kuwahara + 颜色分层 + 深度描边 + 噪声 + 强度混合
- `OilPaintingPost.uplugin`
  - `LoadingPhase: PostConfigInit`

---