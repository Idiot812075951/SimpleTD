# 吞星魔族 · 第一组

> 本文保留本机制作记录。预览及导出中间文件仅在原工作目录中可用，仓库收录范围见[项目说明](../../../README.md)。

[打开 Blender 文件](StarDevourers.blend)　动作视频 `Preview/StarDevourers.mp4`　正面阵列 `Preview/Lineup.png`　俯视阵列 `Preview/Overhead.png`

在 Blender 5.1.2 中制作。文件可独立使用，按空格从第 1 帧连播。场景使用 30 fps，全长 512 帧，约 17 秒。视频上的中文动作名称仅用于预览。

| 敌人 | 对象 | 骨骼类型 | 骨骼数 | 三角形数 | 特点 |
|---|---|---|---:|---:|---|
| 啃星仔 | Rig_Imp / SK_Imp | Biped | 16 | 7,332 | 抱住星星，小步跑，前探啃咬 |
| 疾影兽 | Rig_Runner / SK_Runner | Quadruped | 15 | 9,732 | 贴地疾跑，压低身体前扑 |
| 晶甲兽 | Rig_Crystal / SK_Crystal | Quadruped | 15 | 10,642 | 重步前进，抬前肢砸地 |
| 吞星大王 | Rig_King / SK_King | Biped | 16 | 11,696 | 大步摇摆，张嘴下扑，举手咆哮 |

## 挑选动作

从大纲视图选中对应的 Rig 对象，把一个编辑区切换为 Dope Sheet → Action Editor。在动作下拉菜单中选择下表的 AS_ 动作，并把时间轴移回第 1 帧。编辑共用动作前可先复制一份，以免改到同组角色。想恢复演示时选回 SHOW_Imp、SHOW_Runner、SHOW_Crystal 或 SHOW_King。

| 演示起始帧 | 动作后缀 | 用途 |
|---:|---|---|
| 1 | Idle | 待机循环 |
| 59 | Move | 原地移动循环。恐惧可转向后复用 |
| 150 | Attack | 单次攻击。独立动作内有 Contact 标记 |
| 191 | Hit | 短受击，按完整姿势制作 |
| 210 | Stun | 眩晕循环 |
| 280 | Airborne | 空中挣扎循环。连播额外演示了抛物线 |
| 305 | Land | 落地回弹 |
| 328 | KnockDown | 倒下并停在地面 |
| 348 | DownLoop | 躺地呼吸，可循环或停在首帧 |
| 369 | GetUp | 起身，与 DownLoop 的起止姿势对齐 |
| 402 | Roar | 仅吞星大王，其他三只重复攻击以便对比 |
| 462 | Death | 摔倒后缩小，尾帧保留微小尺寸，方便后续隐藏 |

两套基础库分别用 AS_Biped_ 和 AS_Quadruped_ 开头，各有 11 段。晶甲兽和吞星大王各有 6 段针对体型调整的 Move、Attack、KnockDown、DownLoop、GetUp、Death，优先选 AS_Crystal_ 和 AS_King_ 前缀。再加 AS_King_Roar，共 35 段独立动作。4 条 SHOW_ 连播是为预览单独烘焙的快照，独立动作的后续编辑不会自动改写连播。

## 继续制作

- 在大纲视图选中 Rig 后打开视口叠加层，即可检查骨骼。每只怪物占一个集合，Display_ 空物体控制展示站位和比例。局部正面是 −Y，上方是 +Z。每组骨骼保持一致的命名和父子关系，关节位置按体型调整。
- 四只怪各有一份蒙皮网格，共用一个材质。Color 顶点色负责底色，Finish 的 RGB 通道依次控制粗糙度、金属度和自发光强度。默认实体视图以顶点色预览，按 F12 可查看布光和材质效果。
- 外部运行时根据状态选择原地动作。连播仅用于 Blender 预览。
- Source 下保留 Blender Python 生成与检查脚本。常规编辑直接使用 .blend。若需要从参数重建，在 Blender 5.1 后台使用 --factory-startup -P Source/build.py，输出位于 Rebuild 子目录。检查脚本 Source/check.py 在载入文件后执行，不会保存改动。

## UE 5.8 守塔关卡

项目默认地图 `/Game/Maps/L_Defense` 使用德莱厄斯。点击播放即可从第一组敌人开始。每 5 只中的第 1、3 只是啃星仔，第 2、4 只是疾影兽，第 5 只是晶甲兽。每第 20 只由吞星大王替代晶甲兽。两种普通怪沿用同一套战斗数值。

UE 资源位于 `/Game/Monsters/StarDevourers`，包括 4 个骨骼网格、2 套共用骨架和 35 段原地动画。模型使用项目的 M_DariusVinyl 顶点色材质。UE 导入时生成了默认 UV，材质不依赖贴图。双足用 SK_Star_Imp_Skeleton，四足用 SK_Star_Runner_Skeleton。晶甲兽和吞星大王的专属动作分别使用自身的参考姿势。

TDDefenseMode 生成敌人，ATDCubeEnemy 保留原来的 GAS 战斗、前摇和击杀逻辑。守塔 HUD 在本地给新出现及已存在的敌人装配 UTDMonsterMesh。移动、待机、攻击、受击、击飞、落地、眩晕和死亡由战斗状态或 Gameplay Cue 驱动。受击仅在移动或待机时播放。死亡立即退出选目标并结算，保留 1.25 秒播放动作。倒地、起身和首领咆哮已导入，暂没有对应的战斗触发条件。

从源文件重新导出时，使用 Blender 后台加载 StarDevourers.blend 并执行 Source/export_ue.py，得到 UE 子目录中的 39 个 FBX。编辑器的 MCP 工具 `SimpleTDLabEditor.TDLabToolset.ImportStarDevourers` 只补齐缺失的资产。已有资源需要在编辑器中单独重导入。自动化用例 `SimpleTD.Combat.Defense.StarDevourers` 检查每种怪物的绑定、动画切换和奖励结算。
