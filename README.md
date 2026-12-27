# Amp-Glassy Sky

Melancholy Dolphin · 0.1.1 · Windows x64 · VST3 / Standalone

A high-headroom stereo clean guitar amp for shoegaze, blackgaze, dream pop and post-rock. Stack your favourite pedals in front, use the built-in open-back 2×12 or load a custom cabinet IR.

**[下载 Windows x64 发行包（v0.1.1，21.7 MiB）](https://github.com/SadBigDolphin/Amp-GlassySky/releases/download/v0.1.1/Amp-Glassy-Sky-0.1.1-Windows-x64.zip)** · [版本说明与校验值](https://github.com/SadBigDolphin/Amp-GlassySky/releases/tag/v0.1.1)

包含 VST3、独立版、30 秒试听、界面截图、参数清单和中文使用说明。

![Amp-Glassy Sky 主面板](docs/GlassySky.png)

[查看双麦克风面板](docs/Cabinet.png) · [宿主参数清单](effect_plugins/GlassySky/parameters.json) · [从源码构建](#build)

Glassy Sky 是一台为前置单块设计的立体声晶体管清音箱头。默认开启开放式 2×12 箱体和双麦克风，过采样、Bright、合唱、颤音和弹簧混响均关闭。没有内置失真单块。放大器和箱体采用原创算法，未用实体设备测量校准。

## 在 FL Studio 中使用

1. 解压压缩包。将整个 `Amp-Glassy Sky.vst3` 文件夹复制到 `C:\Program Files\Common Files\VST3\`。保留内部的 Contents 目录。
2. 在 FL Studio 的 Manage plugins 中重新扫描，在 Mixer 效果槽加载 Amp-Glassy Sky。若使用独立版，运行包内的 EXE，在音频设置中选择声卡和输入通道。
3. 吉他 DI 从 High 开始，重拨时用左上角 IN 把输入峰值调到约 −12 dBFS。前置单块输出较大时切到 Low，输入衰减 10 dB。Volume 会改变功放的驱动量，右上角 OUT 只改变最终音量。比较音色时用 OUT 匹配响度。峰值达到 0 dBFS 时，电平表最右侧红灯保持约一秒。
4. 旋钮上下或左右拖动，双击恢复出厂值。POWER 控制带延迟补偿的旁通。拖动窗口右下角可等比缩放。

## 选择预设

从顶部菜单选择音色，或用左右箭头切换。预设只调整放大量、三段音调、Bright、弹簧混响和调制。输入灵敏度、输入输出微调、过采样、箱体、麦克风和 IR 均保持原值。手调后若与预设不匹配，菜单显示 Custom。工程保存全部参数和载入的 IR。

| 预设 | 适合的弹法 |
| --- | --- |
| 01 Clear Day | 默认清音，便于比较前置单块 |
| 02 Silver Strings | 轻拨、泛音和开放和弦 |
| 03 High Cirrus | 带固定合唱的宽阔清音 |
| 04 Summer Tape | 慢速轻颤的分解和弦 |
| 05 Fuzz Canvas | 接 Fuzz 后收一点高频，补足中频 |
| 06 Tremolo Lines | 高速轮拨，减少低音堆积 |
| 07 Coastal Spring | 明亮的弹簧混响和断奏 |
| 08 Soft Horizon | 柔和的合唱与混响长音 |

## 建议试的三条链路

| 用途 | 从左到右的效果槽 | 调整起点 |
| --- | --- | --- |
| 清音分解和弦 | Glassy Sky → Slow Cinema Reverb | Modulation 选 Chorus，Reverb 保持 0，外接混响负责长尾 |
| 盯鞋扫弦 | Silver Sheep → Glassy Sky | Bright 关闭，Middle 6，Treble 4，Mic Blend 60% |
| 黑凝视轮拨 | Black Cat → Glassy Sky | Bass 4，Middle 5.5，Treble 5，Mic Blend 25%，按输入峰值决定是否用 Low |

遇到高频毛刺时先把话筒往边缘移，再试降低 Treble。若已使用外部箱体，在 CAB + MICS 页将 Source 设为 Direct，避免叠加两层扬声器滤波。

## 调制、箱体和延迟

- **Modulation** 的 Chorus 使用固定速度和深度，立体声时保留左路，调制右路。单声道时混合原声与调制声。Vibrato 同时调制两路，Speed 和 Depth 仅在该模式生效。前置立体声信号在整个处理过程中保持独立。
- **CAB + MICS** 展开双麦克风面板。内置箱体支持 D57、D421、R121、C414 四种算法音色。Position 从振膜中心移向边缘，Distance 改变近讲效应和两支话筒的相对到达时间。Blend 从 A 过渡到 B。INV B 反转第二支话筒的极性。若声音变薄，先检查距离差和极性。
- **LOAD WAV** 载入单声道或双声道 WAV，两声道分别卷积。文件限制为 8–192 kHz、最长 500 ms、最大 2 MiB。成功后自动切换到 User IR，替代内置箱体和麦克风。IR 随工程保存，未载入有效 IR 时 User IR 使用内置箱体。
- 顶栏 **OS** 默认 Off。2x、4x、8x 处理前级和功放的非线性。插件固定向宿主报告 130 个采样的延迟，48 kHz 下约 2.71 ms，不含声卡缓冲。关闭过采样时保留延迟补偿，切换倍率不改变宿主时间对齐。输出不设限幅器，串联高电平单块或更换 IR 后请检查输出表。

## 0.1.1 更新

沿用 0.1.0 的 23 个宿主参数、默认值和自动化映射。切换过采样时先让新路径填充滤波器和补偿延迟，再交叉淡化。切换麦克风时直接在目标响应之间过渡。稳定参数下减少逐采样计算，Direct 稳定后跳过内置扬声器处理。弹簧色散系数在准备阶段算好。界面采用仰望夏日天空的插画，音箱和箱体分为两页。

## 试听

`GlassySky-Demo.wav` 为 48 kHz / 24 bit 立体声。每段使用同一段六秒合成双轨吉他，段末短淡出，各段按 RMS 匹配并保留峰值余量。外接单块使用本机 VST3 默认参数，试听包不包含这些单块。

| 起点 | 内容 |
| --- | --- |
| 00:00 | 合成 DI |
| 00:06 | 默认清音和内置 2×12 |
| 00:12 | 清音加固定立体声合唱 |
| 00:18 | Silver Sheep → Glassy Sky |
| 00:24 | Black Cat → Glassy Sky |

<a id="build"></a>

## 从源码构建和验证

使用 CMake 3.22 或更新版本和支持 C++20 的编译器。Windows 发行包使用 Visual Studio 2026 x64 和 JUCE 9.0.7 构建。把 [JUCE 源码](https://github.com/juce-framework/JUCE) 放到仓库根目录的 `JUCE/`，确保 `JUCE/CMakeLists.txt` 存在。如果已有本地 JUCE，在配置命令中指定 `-DJUCE_SOURCE_DIR="D:/path/to/JUCE"`。

在仓库根目录的同一个 PowerShell 窗口执行以下命令。

```powershell
./Enter-DevShell.ps1
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DGLASSYSKY_TESTS=ON
cmake --build build --config Release --target GlassySky_VST3 GlassySky_Standalone GlassySkyChecks GlassySkyHost --parallel 1 -- /nr:false
$p = "build/effect_plugins/GlassySky"
$manifest = "effect_plugins/GlassySky/parameters.json"
$bundle = "$p/GlassySky_artefacts/Release/VST3/Amp-Glassy Sky.vst3"
& "$p/Release/GlassySkyChecks.exe" $manifest "$p/checks"
& "$p/GlassySkyHost_artefacts/Release/GlassySkyHost.exe" $bundle $manifest
```

参数定义位于 [Parameters.h](effect_plugins/GlassySky/Source/Parameters.h)，检查程序追加 `--export` 后从这些定义生成清单。检查程序也会在构建目录输出界面截图和合成 DI。要复现串联试听，给最后一条宿主命令再追加 `"$p/checks"`、Silver Sheep 和 Black Cat 两个 VST3 包的路径。

使用 JUCE 测试宿主验证扫描、参数顺序、自动化、状态恢复以及 44.1 / 48 / 96 / 192 kHz 单双声道处理。离线测试覆盖 IR 保存、恢复、重置、多实例隔离、延迟、调制和编辑器重开。尚未在 FL Studio 或实琴输入下验证。
