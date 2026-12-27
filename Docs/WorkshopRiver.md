# 梦境工坊河流

在 DreamGroundDemo 中用工坊画河，选择 **Watery**。放置的主石会改变局部过水断面。露出水面的石头使水流绕行，迎水侧抬高，背水侧产生泡沫尾迹。水下岩石保留其顶部到水面的有效深度。移动主石或修改河岸，新的断面会替换之前的求解结果。碎石和草丛只影响景观。

默认从游戏的听者位置采样，编辑器仅在开启试听时播放。建议靠近急流，面向两岸转动镜头，听听近处细流和背后水声的位置变化。高空俯视时，试听会把虚拟听点移近河道。游戏仍按实际距离衰减，听者离声源超过 32 米时关闭声音。关闭水声、结束试听或设置零流速均可保持静音。

## 插件边界

构建时检测同级 `DreamGeology/SDK/DreamMapRiver.h`。有带声音接口的新版 SDK 时，DreamHydroLab 注册 `HydroLab.Watery` 水面以及独立的河流声音服务。两者都不要求载入实验场景。没有地图 SDK 时仍可运行独立的 HydroLab 演示。需要声音时应一并启用 DreamSFX。运行时项目须打包 `/DreamHydroLab/Water/M_HydroMapRiver` 和 `/DreamHydroLab/Audio` 下的音频图。

- [断面与主石](../Source/DreamHydroLab/HydroMapCurrent.cpp) 将沿程、侧向坐标和深度从厘米转成米。整个河段按最宽断面外包络建立固定间距网格，逐行干湿边界表达两岸的单独变化。根据断面中位面积和目标流速确定输运量。可传圆形水线或多边形轮廓，轮廓点均使用绝对的沿程和侧向坐标。石顶高度相对当地参考水位，负值为潜石。各断面的水流分配由 `FHydroRiverFlow` 完成。完全堵塞时稳态输运停止。
- [泡沫与材质](../Source/DreamHydroLab/HydroMapRiver.cpp) 为每一段河道单独维护 `FHydroWhitewater` 历史状态。按时间间隔提交后台任务，最多约每秒 12 次。每条河最多一个任务在途，旧任务不访问 UObject。静态流场 `HydroFlow` 包含沿程及横向速度、接触带和抬升量，`HydroFroth` 持续更新泡沫覆盖率。着色器使用沿程积分相位和每像素流速，岸线与汇合处按网格提供的权重抑制位移。岸边水深由地图的最终裁切结果提供。
- [空间声音](../Source/DreamHydroLab/HydroMapAudio.cpp) 按主石、水深和流场建立分布式采样点，按听者位置选取邻近样本。通过 `FHydroAcousticFrame` 和 DreamSFX 的空间分组生成声像。每个世界共用两个真实声音图 [Coastline](../Authoring/Sound/Coastline.dsfx) 和 [Runnels](../Authoring/Sound/Runnels.dsfx)，随着河流数量增加也保持固定的组件上限。其他水面可独立传入相同断面生成声音估计，无需同步读取 GPU。
- 主河接收地图河网为每一行提供的累计支流量 `FSection::Inflow`，单位为立方米每秒。支流沿汇入口逐渐混入时，`BakeProfile` 在每个断面重新分配流量。前后两行的平均过水时间决定连续的水纹相位。局部汇合产生额外卷气，参与泡沫和声音计算。无支流时沿用独立示例的单一流量求解。
- 当前实现是在指定参考水位上的稳态河段模型。河网的连接、流向、洞穴和地形归地图管理。此模型不计算跨河段蓄水和漫溢。听觉模拟未计算洞壁绕射和遮挡。地图材质采用透明表面和局部深度近似，不依赖实验场景专用的多机位捕获。

## 维护与验收

常规使用已包含材质。维护时，在启用了 Python 和 Editor Scripting Utilities 的独立 UE 5.8 编辑器中执行 [BuildMapRiver.py](../Scripts/BuildMapRiver.py)，只会创建或更新自己的 `M_HydroMapRiver`，材质源码位于 [MapRiver.hlsl](../Authoring/Shader/MapRiver.hlsl)。不要在用户正在编辑资产的会话内重烘。

自动化测试筛选 `DreamHydro.Workshop.`，需使用有渲染设备的编辑器。

- `Hydraulics` 覆盖变窄河段、主石分流、泡沫输运、流量守恒、两处支流汇合、潜石、多边形水线、堵塞和零流速。
- `Material` 检查新材质和每实例流场纹理、交接处的位移权重、移动主石和试听默认关闭。测试两次读取 GPU 实际纹理，验证泡沫已更新。额外启用 `-HydroMapSoundCheck` 时还会连续切换五次试听来源，检查没有额外组件遗留，关卡的待保存状态保持原样。
- `Audio` 使用真实的声音图分别渲染左右声像，检查声道能量、衰减和削波。独立音频测试进程可加 `-HydroMapSoundCheck -EnableSound -MuteAudio`。该选项额外检查音频组件启动和关闭，将两秒立体声测试片段输出到宿主 `Saved/Experiments/DreamHydroLab/Sound/WorkshopRiver.wav`。它是合成图离线渲染的对照结果。需要检查实际游戏时，在同样的测试进程中靠近河流启动 PIE，查看 `HydroMapSound play playing=2` 日志。

### 绿渡镇 PIE 实录

本机使用已启用本插件及工坊的 DreamGroundDemoEditor，在独立无人值守进程打开 `/Engine/Maps/Entry`。指定 `-HydroMapPIE -HydroMapSoundCheck -EnableSound -MuteAudio -unattended -NoAutoSave`，在 `-ExecCmds` 内依次执行 `au.DisableAppVolume 1` 和 `Automation RunTests DreamHydro.Workshop.Audio`。如宿主禁用了 Play 音频，可给这次启动传 `-ini:EditorPerProjectUserSettings:[/Script/UnrealEd.LevelEditorPlaySettings]:EnableGameSound=True`。后台测试的增益设置只在该进程有效。保留 `-MuteAudio` 可静音扬声器输出，不改变系统音量。

该测试在 `/DreamWorkshop/Demo/L_DreamTown` 的 PIE 世界中找最近的水流采样点，临时覆盖听者位置与方向，沿岸移动并转向，再检查离开 32 米范围和返回岸边时实际播放的声音组件数。结束时清除听者覆盖并退出 PIE。约 7 秒的 `WorkshopRiverPIE.wav` 来自该次游戏的主混音，保存在上述声音目录。录制不使用麦克风，也不替换游戏内的声音。
