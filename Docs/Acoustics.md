# 水体声音输入

`AHydroLabStudy::OnAcoustics` 在游戏线程发布 `FHydroAcousticFrame`。每个实例独立。订阅者在回调中读取数据，需要跨帧保留时先复制。通过 `OnAcoustics.Latest()` 可同步查询最近一次观察。选择场景、回放、暂停、退出或超过 0.25 秒的时间跳跃会清空旧输入。首个时间样本用来建立时间基准。

`IsActive()==false` 表示清空声音和历史状态。持续声可按当前帧的能量除以 `WindowSeconds` 得到输入功率。事件声按 `Contacts` 播放一次，不要按渲染帧反复触发。不要将机械输入功率直接当作声压级或音量。

## 游戏混音

HydroLabSound 在游戏线程订阅 OnZones，按相机右向量与声源方向的点积计算左右位置。连续声的声像采用听者位置衰减后的功率平方根加权。落水、水滴、冰裂等事件单独保留其世界位置，短脉冲采用按秒衰减的包络。启动时创建三个固定的立体声 Audio Component，通过 UDreamSFXLive::Drive 传入参数。正常游戏无需读取音频文件，也不会为每个粒子创建组件。

| 图 | 声音与控制 |
| --- | --- |
| [Coastline](../Authoring/Sound/Coastline.dsfx) | 水体低频、流动、破浪、左右两侧泡沫和冲击。快起音与慢退水分开。 |
| [Runnels](../Authoring/Sound/Runnels.dsfx) | 近场细流、十个可复用气泡声部、点击水花、推进器轴频和谐波。 |
| [Shelf](../Authoring/Sound/Shelf.dsfx) | 风、树叶、林冠下偶发的双音鸣叫、薄冰短裂、冰壁断离和冰块砸水。 |

| 场景 | 主要听觉线索 |
| --- | --- |
| 湖泊 | 点击触发石子入水的水冠、空腔闭合声和六滴错开回落的水珠。点击不会激发破浪低频。 |
| 潟湖 | 水上只保留轻风、微弱起伏和稀疏水滴，不触发溪流、退水和白沫层。下潜保留水下滤波和气泡。 |
| 急流 / 瀑布 | 绕石流速与卷气控制细流层，瀑布根据射流积分功率与返落滴能量调节冲击和水雾。 |
| 海滩 / 卷浪 | 海滩采样三个冲滩站位的入射、回流速度和浪头，卷浪跟随破碎强度和浪唇位置。 |
| 外海 / 快艇 | 外海随波高与涌浪变化，快艇按船速与听者距离混合推进器、空化和尾水。 |
| 红树林 | 根系附近的水流、漂叶风声和远近分开的短鸣。 |
| 冰缘 | 裂纹阈值触发短促的宽带脆裂和细碎分叉，脱离时不再重复播放冲击，保留轻风。 |
| 冰川 | 每轮约 1.26 秒冰壁先发出低沉的断离声，1.72 秒撞水，随后水花和回流渐强再消散。 |
| 浮冰 | 随冻融程度变化的风浪和冰板摩擦感。 |

声音图的有符号输入只用于区分互斥事件。Runnels 的 ripple 负值触发石子，正值保留常规水花。Shelf 的 frost 正值控制浮冰环境，负值触发冰壁断离。crack 正值触发薄冰裂纹，负值触发巨冰砸水。外部物理数据仍使用正值能量，单位与原接口一致。

音色与环境细节均为合成。部分慢变化使用风格化调制，鸟鸣和冰板摩擦是环境点缀。低通模拟入水时的听感，未进行水下声学传播或遮挡求解。正常播放与录像均使用 48 kHz 立体声验证。三个组件按图固定复用，声部数与场景网格顶点数无关。

## 构建和验收

先构建共享工程。DreamSFX 的生成器要求资产位于固定的 /Game/DreamSFX/Graphs 路径。该路径只用于生成中间文件。最终资源放在 /DreamHydroLab/Audio。修改 Authoring/Sound 下的 .dsfx 后，从 ZerolUe 的 Experiments/DreamHydroLab 目录运行下列命令。BuildGraphs 会重建这三张图，保留其它声音资产。

    pwsh -NoProfile -File ./Sound.ps1 -BuildGraphs
    pwsh -NoProfile -File ./Sound.ps1 -Record
    pwsh -NoProfile -File ./Verify.ps1 -SkipBuild -Film
    python ./CheckSound.py --films

Record 在独立游戏进程内录制 UE 主混音，先按每景三秒播放十二个场景，再检查快艇暂停、恢复和开关静音。独立进程的非前台音量参数只用于该次录音。输出在 Saved/Experiments/DreamHydroLab/Sound/Device.wav。CheckSound.py 使用 Python 标准库校验每景信号、冰裂、冰川、潜水频段变化、静音和恢复。

Film 在无声渲染进程内读取已编译 MetaSound 的 DreamSFXGraph，用相同输入和 idle 状态为每张已选画面渲染 1,600 个立体声采样帧。每个镜头边缘有 25 ms 渐变，避免剪接爆音。Mux.ps1 复用原视频流，以 AAC 立体声封装，核验两条轨道的时长。该音轨用于逐帧同步回放，单独的 Device.wav 用于核对游戏中真实的音频输出。

## DreamSFX 可选接入

安装了带 DreamSFXField.h 的 DreamSFX 后，Lab 提供已分组的 OnZones 回调。先检查 SupportsZones()。只有存在订阅者时才生成分组，默认监听半径 32 米、近场单元 90 厘米、最多五个分区。Zones 的引用只在回调期间有效。退出时通过 OnZones.Remove(ZoneHandle) 解除订阅。

    if (Study->OnAcoustics.SupportsZones())
    {
        ZoneHandle = Study->OnAcoustics.OnZones.AddWeakLambda(this,
            [this](const FHydroAcousticFrame& F, const TArray<FDreamSFXZone>& Zones)
            {
                // Use F.Immersion and Zones. Release previous sources on an empty frame.
            });
    }

需要自定义预算或衰减策略时，直接订阅原始信号。以下示例放在监听模块中。模块依赖 DreamHydroLab 和提供 DreamSFXField.h 的 DreamSFXRuntime。只需要原始信号时可直接消费 `FHydroAcousticFrame`，无需引入 DreamSFX。可复用成员数组，销毁或更换 Study 前调用 `Study->OnAcoustics.Remove(Handle)`。

```cpp
// Listening UObject members
FDelegateHandle Handle;
TArray<FDreamSFXParticleEvent> Events;
TArray<FDreamSFXZone> Zones;

void Connect(AHydroLabStudy* Study)
{
    Handle = Study->OnAcoustics.AddWeakLambda(this, [this](const FHydroAcousticFrame& Frame)
    {
        Frame.ToParticleEvents(Events);
        UDreamSFXField::Group(Events, Frame.ListenerM*100., Zones);
        // Use Zones and Frame.Immersion to drive the host mixer.
        // Empty Zones should release any previous voices.
    });
}
```

`ToParticleEvents` 仅在调用方实例化。它清空旧批次，转换世界位置和速度到 cm、cm/s，保留积分能量 J 和时间窗 s，按接触数除以时间窗得到次/s。法线目前采用水面朝上的近似。每帧最多 16 项，持续输入的接触数为零。分区、衰减、音色和播放由监听方决定。

## 数据含义

| 字段 | 来源和限制 |
| --- | --- |
| Study、Time、WindowSeconds | 面板编号减一、模拟秒数、本次时间跨度。 |
| ListenerM、DepthM、Immersion | 世界坐标米、相机相对局部水面的有符号深度（水下为正）、穿越水线的 0–1 平滑权重。 |
| HeightRmsM、CrestM | 摄像机 20 米内的可见水面网格稀疏样本，按距离和活动度加权的均方根高度及正向峰值，单位米。卷起的浪唇单独取样。 |
| FlowMS、Foam、AerationProxy | 同一批水面样本的水平流速大小 m/s、表层白沫和由泡沫、接触强度估算的卷气指数。未计算水平流速的场景该分量为零。没有同步读回 GPU 气泡体积。 |
| PlungeWatts、Plunge | 对瀑布模拟已限幅的射流带按宽度积分，再乘以水密度 1000 kg/m³。发射区分左中右三段。 |
| SprayReturn | 由本步实际返落飞沫的位置、法向速度和视觉半径估算球形水滴动能，按能量归并为单个事件。 |
| Breaking、Breaker | 使用浪唇采样的折返与冲击进度，给出破碎比例、活动中心、冲击速度。 |
| HullSpeedMS、Propeller | 取绘制快艇和计算历史尾迹所用的同一路径及导数。 |
| IceLoad、IceCrack、IceRelease | 来源为示例脚跟载荷模型及其分裂、脱落阈值的跨帧检测，能量为演示估计。 |
| Frozen、GlacierBreak、Calving | 浮冰的冻融状态、冰壁断离提示、冰川预设首波入水时刻和冲击点。Calving 按一公斤参考质量估计能量。未求解冰板之间的碰撞。 |
| Ripple | 单击水面的位置和时间。使用演示能量估计。 |

`bEstimated` 标记单个声源的能量估算。Surface 使用 1 m² 水面势能按 1 s 周期转换，加 0.01 m² 截面的流体动能通量。Breaker 和 Propeller 也使用参考截面，适合相对变化驱动。Plunge 使用水幕传给水池的模型功率。测试入口为 `DreamHydro.Acoustics.Batch` 和 `DreamHydro.Lab.Acoustics`。
