# Empty Mountain Singing Bowl · 空山颂钵

Melancholy Dolphin · v0.2.0 · Windows x64 · VST3 / Standalone

**[下载 Windows x64 安装包（MSI）](https://github.com/SadBigDolphin/EmptyMountainSingingBowl/releases/download/v0.2.0/EmptyMountain-0.2.0-Windows-x64.msi)** · [免安装版（ZIP）](https://github.com/SadBigDolphin/EmptyMountainSingingBowl/releases/download/v0.2.0/EmptyMountain-0.2.0-Windows-x64.zip) · [版本说明与校验文件](https://github.com/SadBigDolphin/EmptyMountainSingingBowl/releases/tag/v0.2.0)

推荐使用 MSI，可选择安装 VST3 插件、独立版或两者。使用 ZIP 时，请先完整解压。

空山颂钵是一款支持 16 复音的立体声乐器。轻敲钵口，高频先退去，低音在余韵中缓慢起伏。按住琴键摩擦钵口，声音会从细微的接触声逐渐长成持续的共鸣。每个音符最多由七对振动模态实时合成，无需加载采样库。

![空山颂钵主界面，中央为可演奏的颂钵，下方为标准音旋钮和四个八度的键盘](generator_plugins/EmptyMountain/Media/EmptyMountain.png)

**[试听 30 秒 MP3](https://raw.githubusercontent.com/SadBigDolphin/EmptyMountainSingingBowl/main/generator_plugins/EmptyMountain/Media/EmptyMountain.mp3)** · [参数清单](generator_plugins/EmptyMountain/parameters.json) · [从源码构建](#build)

| 试听时间 | 钵体与奏法 | 听什么 |
| --- | --- | --- |
| 0–10 秒 | Bronze · Strike | 同一音高先轻敲再重敲，关闭混响，比较起音的亮度和尾音的起伏。 |
| 10–20 秒 | Crystal · Rub | 按住琴键让共鸣逐渐增强，松开后听声音自然消退。 |
| 20–30 秒 | Ancient · Both | 先敲击再持续摩擦，叠入上方五度音，听两层共鸣交织。 |

## 开始演奏

使用 MSI 安装后，可从开始菜单打开独立版，或在 FL Studio 中重新扫描 VST3。使用 ZIP 时，请按下方说明操作。

- **独立版**　运行 `Empty Mountain Singing Bowl.exe`。点击中央颂钵演奏 A3（MIDI 57），越靠近钵口力度越大。也可以在屏幕键盘上点击或拖动，越靠近琴键下缘力度越大。
- **FL Studio**　手动安装时，将 `Empty Mountain Singing Bowl.vst3` 整个文件夹复制到 `C:\Program Files\Common Files\VST3\`，在 Manage plugins 中扫描，然后从 Channel Rack 添加乐器。插件键盘以 MIDI 60 为 C4，宿主的八度编号可能不同。

在 **Body** 中选择青铜钵 Bronze、水晶钵 Crystal 或古钵 Ancient。Bronze 采用实测金属钵的模态频率比例，另外两种音色在此基础上改变了泛音分布与拍频。

用 **Mode** 切换奏法。Strike 每次按键敲击一次。Rub 在按住琴键时持续摩擦。Both 将敲击和摩擦结合。后两种奏法可用调制轮 CC1 增加摩擦压力，用延音踏板 CC64 保持摩擦。点击 **Silence** 可快速止住全部余音和混响。

## 调音与音色

**A4 Tuning** 设置整件乐器的标准音，范围为 400–480 Hz，步长 1 Hz。可以转动旋钮或点击数值直接输入，双击旋钮回到 440 Hz。设为 432 Hz 时，A3 会变为 216 Hz。已经发声的音符和钵体余音也会在约 20 毫秒内平滑变调。使用调音器时，先把 Breath 和 Space 调至零，便于读取中心音高。

| 旋钮 | 作用 |
| --- | --- |
| Decay | 设置最低主模态衰减 60 dB 的标称时长，范围为 3–42 秒。 |
| Breath | 拉开成对模态的频率，数值越大，音量起伏越快。 |
| Hardness | 增强敲击瞬间的接触声和高频。 |
| Position | 移动钵口的接触位置，改变各组模态的相对强弱。 |
| Pressure | 增大持续摩擦的激励强度。 |
| Space | 加入立体声房间混响。 |
| Width | 从单声道逐渐展开至完整立体声。 |
| Output | 调节输出增益，范围为 −48 至 +6 dB。 |

## 自动化

宿主可保存和自动化全部 11 项声音参数。Body、Mode、Hardness 和 Position 在新音符开始时读取，其余参数可在演奏期间调整。旧工程缺少标准音设置时会使用 440 Hz。

在 FL Studio MIDI 脚本中，先核对 Channel Rack 中的目标实例和插件原名，再按[参数清单](generator_plugins/EmptyMountain/parameters.json)中的英文名称查找唯一匹配的宿主参数。标准音的 ID 为 `tuning`，宿主名称为 `Tuning`。将频率限制在 400–480 Hz 后，通过 `(Hz - 400) / 80` 计算归一化值。432 Hz 对应 0.4，440 Hz 对应 0.5。

<a id="build"></a>
## 从源码构建

本版本使用 JUCE 9.0.7、CMake 和 Visual Studio 2026 的 x64 C++ 工具链。将 [JUCE 源码](https://github.com/juce-framework/JUCE) 放在仓库根目录的 `JUCE/` 下，确保存在 `JUCE/CMakeLists.txt`。如果已有本地 JUCE，在配置命令末尾添加 `-DJUCE_SOURCE_DIR="D:/path/to/JUCE"` 即可。

在仓库根目录打开 PowerShell，在同一会话中执行以下命令。

```powershell
./Enter-DevShell.ps1
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DEMPTY_MOUNTAIN_HOST=ON
cmake --build build --config Release --target EmptyMountain_VST3 EmptyMountain_Standalone --parallel 1 -- /nr:false
```

构建产物位于 `build/generator_plugins/EmptyMountain/EmptyMountain_artefacts/Release/` 下的 `Standalone/` 和 `VST3/` 目录。

### 运行测试

```powershell
cmake --build build --config Release --target EmptyMountainTests EmptyMountainHost --parallel 1 -- /nr:false
$dir = 'build/generator_plugins/EmptyMountain'
& "$dir/Release/EmptyMountainTests.exe" generator_plugins/EmptyMountain/parameters.json build/EmptyMountain
& "$dir/EmptyMountainHost_artefacts/Release/EmptyMountainHost.exe" "$dir/EmptyMountain_artefacts/Release/VST3/Empty Mountain Singing Bowl.vst3"
```

测试覆盖参数清单、音高、踏板、工程恢复和界面同步，并在 `build/EmptyMountain/` 下导出界面截图及 30 秒 WAV。测试宿主会加载实际的 VST3，检查 MIDI、参数写入与状态恢复。FL Studio 内的 Python 读写及自动化回放尚未实测。
