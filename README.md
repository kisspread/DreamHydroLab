# DreamHydroLab

DreamHydroLab 是 Unreal Engine 5.8 的水体实验插件。它负责场景生成、相机、水面渲染、交互和程序化声音，并提供 CPU 与 GPU 的回归测试。

## 在 ZerolUe 中使用

插件在宿主仓库中以 Git 子模块固定版本。从 ZerolUe 根目录执行以下命令可取回宿主记录的版本。

    git submodule update --init -- Plugins/DreamHydroLab

启用 [DreamHydro](https://github.com/kisspread/DreamHydro)、DreamComputeShader、DreamGUI、Niagara 和 ProceduralMeshComponent。环境与声音分别通过 DreamDynamicWorld 和 DreamSFX 接入。

打开关卡 /Game/Experiments/DreamHydroLab/L_DreamHydroLab 后按 Play。也可以用宿主的 Experiments/DreamHydroLab/Play.cmd 直接运行。

## 目录与版本

本仓库包含插件描述文件和 C++ 源码。完整演示还需要 ZerolUe 中的配套内容。

| 宿主路径 | 内容 |
| --- | --- |
| Content/Experiments/DreamHydroLab/ | 关卡、材质与 Niagara 资源 |
| Content/DreamSFX/Graphs/MS_hydro_d*.uasset | DreamSFX 生成的声音图 |
| DreamSource/Compute/Shared/Wind.bin | 共享波场图集 |
| DreamSource/Shader/Experiments/DreamHydroLab/ | 材质源码 |
| DreamSource/FX/Experiments/DreamHydroLab/ | 特效源码 |
| Experiments/DreamHydroLab/ | 操作说明、声音源码和验证脚本 |

开发时先在插件仓库提交并推送，再在宿主仓库提交子模块指针和配套资源。已有插件本地修改时，先保留修改再更新子模块。

## 致谢

部分场景与算法参考 [WateryJS](https://github.com/maxliebscher/WateryJS/tree/3218d93)。[MIT 许可与版权声明](ThirdParty/WateryJS/LICENSE)。
