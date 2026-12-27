# DreamHydroLab

UE 5.8 水体插件。一个引擎安装目录提供两个运行时模块，分别负责水体求解和交互示例。已验证平台为 Win64。

## 安装与使用

1. 安装 Git LFS。在引擎的 Engine/Plugins/Marketplace 下克隆本仓库，目录名为 DreamHydroLab，执行 git lfs pull。请勿同时安装旧 DreamHydro 插件或项目级 DreamHydroLab 副本。
2. 在工程中启用 DreamHydroLab 并构建编辑器。Win64 示例需要 DreamComputeShader、Compushady、DreamGUI、Niagara 和 ProceduralMeshComponent。DreamDynamicWorld 和 DreamSFX 为可选集成。材质和飞沫已编译，游玩无需重新生成。
3. 在内容浏览器显示引擎内容和插件内容，打开 /DreamHydroLab/Demo/L_DreamHydroLab，按 Play。运行后才会生成网格。使用关卡自己的 HydroLabMode，不改变项目的默认地图。

已有可用编辑器和已编译模块时，可以在插件目录用 PowerShell 临时启动示例。添加 -Editor 会打开编辑器。该命令仅对当前进程启用插件。

    ./Scripts/Launch.ps1 -Project X:/MyUnreal/DreamComputeShader/DreamGroundDemo.uproject -Scene 8

## 模块

| 模块 | 用途 |
| --- | --- |
| DreamHydro | [水体数值模型](Docs/Core.md)、镜头水位测量、声音信号定义。C++ 只依赖 Core。 |
| DreamHydroLab | Win64 场景、渲染、相机、DreamGUI、环境适配、程序化声音与自动化。 |

## 在梦境工坊里画河

同时启用 DreamWorkshop 和 DreamGeology 时，河流工具可用 **Watery**。同级 DreamGeology 的河流 SDK 提供可选接口，更新接口后需重建宿主编辑器。工坊负责绘制与预览，HydroLab 按真实地形断面、主石和流速生成绕流、迎水面抬升、接触白浪和持续输运的泡沫。编辑器中可主动试听，在游戏中按听者位置混合附近的流水与卷气声。无需把示例关卡、Study Actor 或专用 GameMode 加入个人地图。

[河道、障碍物、声音和测试](Docs/WorkshopRiver.md) · [专用水面材质](Content/Water/M_HydroMapRiver.uasset)

## 核心库

项目使用核心算法时，在 .uproject 或上层 .uplugin 中启用 DreamHydroLab，在使用方 Build.cs 中依赖 DreamHydro。Win64 启用该插件仍会启用插件描述文件声明的依赖。交互演示只在示例关卡放置的 Actor 运行时启动。

    PrivateDependencyModuleNames.Add("DreamHydro");

    #include "HydroOcean.h"
    FHydroOcean Ocean;
    Ocean.Update(Seconds);
    const float ElevationM = Ocean.Height(XMetres, YMetres);

## 示例操作

| 按键 | 观察内容 |
| --- | --- |
| 1 湖泊 | 落日反光和睡莲。D 切水下仰视，X 贴近水面。 |
| 2 急流 | 绕石分流、白沫尾迹与飞沫。 |
| 3 瀑布 | 观察水幕落点、池底气泡与表层泡沫的关系。 |
| 4 潟湖 | V 切俯视，观察浅水光路和珊瑚。 |
| 5 外海 | 浮标与海面同步采样同一波谱。 |
| 6 冰缘 | I 在 16、22、28 mm 的动画设置间循环。仅用于视觉演示。 |
| 7 海滩 | 看白沫前沿沿滩面爬升再退回海中。V 观察冲滩边缘。 |
| 8 卷浪 | 从卷起的浪筒内向前看。V 切换到岸上观察浪唇。 |
| 9 快艇 | 随艇追踪，V 俯视转弯后仍在原处扩散的螺旋桨尾迹。 |
| 0 红树林 | 跟随漂叶穿过根系，V 观察局部波幅与泡沫。 |
| - 冰川 | 冰川前缘崩解，V 观察落水和向外扩散的波包。 |
| = 浮冰 | 水面视角观察浮冰随浪起伏。V 俯视冻融和开阔水道。 |

左右方向键和面板序号两边的箭头可循环切换。面板的两行场景按钮均可直接点击。左键拖动环视，滚轮缩放，单击水面激起涟漪。V 切机位，空格暂停，R 重置，M 切换静音，H 隐藏或显示面板，方括号调浪幅。

## 水线与声音

湖泊、潟湖、外海和快艇支持连续潜水。D 在水上和水下间往返，X 停在当地起伏的水面，再按一次返回。按住 Page Down 下潜，按住 Page Up 上浮，松开后保持所选进度。水面高度和坡度按当前网格三角形求值。湖泊仰视睡莲，潟湖在珊瑚间前行，外海跟随涌浪，快艇可以观察水下螺旋桨。水线附近的折射、反射和遮挡使用有限视场的场景捕获，陡浪或接近镜头的几何仍可能在边缘出现错位。

日常 Play 默认启用 DreamSFX。按 M 或点击面板的 Mute / Sound 可单独开关水体声场。按空格暂停并淡出，恢复后重新淡入。湖泊点水有水滴声，快艇的推进器随航速变化，冰缘与冰川的冲击按事件触发。水线附近的高频与气泡层连续过渡。相机转动会改变声源的左右位置。

[声音设计和接口](Docs/Acoustics.md) 说明三张声音图、物理参数、手动试听及录制流程。声音图资产位于 Content/Audio，源码位于 Authoring/Sound。

## 运行参数

- -HydroLabScene=3 直接打开瀑布，编号按面板从左到右、从上到下从 1 起算。-HydroLabClean 隐藏操作面板。
- -HydroStill 关闭环境采样以便复现固定镜头。默认从 DreamDynamicWorld 的公开接口读取局部风速和降雨，驱动细波幅度。天空和太阳沿用演示场景配色。缺少接口模块时使用固定环境。
- -HydroMute 启动时静音，之后仍可按 M。-HydroNoAudio 关闭本实验的音频后端。两者均不改变系统音量。
- -HydroStream 仅上传各频带相邻两帧，保留 CPU 图集并减少 GPU 常驻空间。默认首次上传完整波场。
- -HydroCpuIce 保留 CPU 逐顶点变换作为比对。默认由 IcePack.dcomp 更新冰板的位姿纹理，DreamShader 根据位姿变换顶点。
- -HydroCpuBarrel 使用 CPU 生成卷浪与飞沫，供 GPU 结果对照。默认载入 Barrel.dcomp，在 GPU 上计算静态网格的顶点位移。
- -HydroDiveFilm 录制四个机位的水线上下往返，输出 Transit.mp4。
- -HydroNoPlume 关闭瀑布局部体积计算，保留原有泡沫和飞沫。

## 运行范围

海滩的波列与冲滩高度按地形剖面计算，卷浪使用能向内折返的参数化网格。快艇按闭合航线行驶，尾迹保留约七秒的历史波包。红树林根据根系过水位置生成局部流动图。冰川采用 12 秒崩落序列和向外传播的波包。浮冰的冻融周期为 48 秒，冰板按整体位置和坡度升降，未求解板间碰撞。巡览每景展示 4 秒，完整冻融需在浮冰场景中停留观察。

## 资源和验证

- Content/Demo 和 Content/Audio 包含示例关卡、材质、Niagara 和 MetaSound。Resources/Wind.bin 是两个实验共用的离线波场。用 node Scripts/Bake.cjs X:/OpenSources/WateryJS 可重烘。
- DreamSource/Compute 存放运行时计算程序，Dream MCP 路径示例为 Plugin.DreamHydroLab:Barrel.dcomp。
- Authoring 下保存材质、飞沫和声音的文本源。修改后，先关闭正在使用这些资源的编辑器，再运行 Scripts/BuildDemo.ps1 -Project <工程路径> -Group Materials、FX 或 Audio。指定 -Materials Water 可只更新水面。生成器在宿主中临时生成标准 UE 包，发布脚本将资源保存到插件挂载点，旧包和日志保留在宿主的 Saved/Experiments/DreamHydroLab 下。已有同名宿主资产时会拒绝覆盖。
- 编辑器自动化前缀为 DreamHydro.。在启用 Python 和 Editor Scripting Utilities 的宿主中可用 Scripts/Audit.py 核对示例挂载点和依赖。日常验证采用 ZerolUe 的 Experiments/DreamHydroLab/Verify.ps1，示例运行本身不依赖这个工程。
- 本仓库提供插件，不包含引擎、宿主 .uproject 或其他 Dream 系列插件。尚未验证独立 Shipping 打包。

## 致谢

水体算法与示例参考 [WateryJS](https://github.com/maxliebscher/WateryJS/tree/3218d93)。[MIT 声明](ThirdParty/WateryJS/LICENSE)。
