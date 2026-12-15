# SimpleTD

基于 Unreal Engine 5.8 和 Gameplay Ability System 的合作塔防。每位玩家选择一座英雄塔，共同防守一张地图。

## 从仓库启动

1. 安装 Git LFS、UE 5.8 和支持该引擎版本的 C++ 工具链。在克隆前运行 `git lfs install`。
2. 克隆后进入项目根目录，运行 `git lfs pull` 和 `git lfs fsck`，确认地图、蓝图和美术资源已下载。
3. 用 Rider 打开 `SimpleTD.uproject`，构建 `SimpleTDEditor` 的 `Win64 Development` 目标，再启动编辑器。
4. 打开 `/Game/Maps/L_Defense` 进入 PIE，选择英雄并确认出战。Q、W、E、R 手动施放技能，点击技能图标切换自动施放，T 切换自动普攻，空格手动普攻。

在 PowerShell 中运行 [Scripts/TestCombat.ps1](Scripts/TestCombat.ps1) 可构建编辑器并执行战斗回归测试。引擎装在其他位置时可通过 `-EngineDir` 指定 Engine 目录。

## 项目资料

- [英雄技能与数值](Docs/SimpleTD-Hero-Skills.md)
- [GAS 配置与调试](Docs/GAS-Hero-Setup.md)
- [蒙太奇与技能通知](Docs/GAS-Montage-Abilities.md)
- [英雄图标与头像](ArtSource/UI/HeroHUD/README.md)
- [怪物与动作](ArtSource/Monsters/StarDevourers/README.md)

## 资源范围

`Content` 包含全部正式 UE 资源。Git LFS 管理 UE 二进制资源和 Blender 源文件。

| 用途 | 最终源文件 |
| --- | --- |
| 德莱厄斯角色与动作 | [Darius-Actions.blend](ArtSource/Figurines/DariusClassic/Runtime/Darius-Actions.blend) |
| 通用塔基 | [SharedPlinth.blend](ArtSource/Figurines/SharedPlinth/SharedPlinth.blend) |
| 吞星魔族 | [StarDevourers.blend](ArtSource/Monsters/StarDevourers/StarDevourers.blend) |

`ArtSource` 仅保留上述最终源文件、英雄 HUD 图源及必要说明。文档提及的本地预览、Blender 制作脚本、FBX、动画曲线和导出清单不随仓库分发。直接运行项目可使用已有 UE 资源。若要从原始文件重新导入模型或动画，需另备对应制作文件。

本地缓存、编译产物和个人设置由引擎或 IDE 生成。共享配置中已关闭 Android 文件服务，不要提交个人令牌。
