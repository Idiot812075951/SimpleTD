# 德莱厄斯原皮手办 · SimpleTD

> 本文保留本机制作记录。预览及导出中间文件仅在原工作目录中可用，仓库收录范围见[项目说明](../../../../README.md)。

鼻子侧面 `Profile.png` · 正面 `Face.png` · 全身 `Revised.png` · [Blender 动画工程](Darius-Actions.blend) · 带动作的 GLB `Darius-Actions.glb`

## 在编辑器里试用

打开 SimpleTD 的 `/Game/Maps/L_CombatLab`，运行 PIE。角色和三个方块靶由测试关卡在开始时生成。推荐使用独立预览窗口。按 T 开启自动普攻，观察第 5 层出现的图标和红光。再按一次 T 可暂停自动攻击。按退格可恢复初始状态。

| 操作 | 行为 | 实机画面 |
| --- | --- | --- |
| 空格 | 攻击所选目标，命中叠一层流血 | 普攻 `PIE/TD_Attack.png` |
| W 后按空格 | 下一次普攻改为强化重击，命中消费强化并减速。自动攻击时按 W 后等下一击即可 | 强化 `PIE/TD_W.png` · 减速 `PIE/TD_Slow.png` |
| Q | 范围预警、旋转环刃、命中粒子，有实际治疗时出现回流 | 预警 `PIE/TD_Telegraph.png` · 旋转 `PIE/TD_Sweep.png` · 治疗 `PIE/TD_Heal.png` |
| E | 沿用训练场的范围牵引，实际目标从当前位置滑向塔基，施加控制 | 牵引 `PIE/TD_Pull.png` |
| R | 原地起跳、残影、目标冲击和底座震波，击杀时追加斧印和红色光柱 | 跳起 `PIE/TD_Leap.png` · 命中 `PIE/TD_Impact.png` · 击杀 `PIE/TD_Execute.png` |
| T | 切换自动普攻。血怒由目标满 5 层或 R 斩杀触发，持续 5 秒，可刷新。标记读取目标当前流血层数 | 血怒与五层标记 `PIE/TD_FullMark.png` |
| Tab、退格 | 切换目标、重置测试场。第三个靶起始位置在普攻与 R 范围外，可用 E 拉近 | 重置 `PIE/TD_Neutral.png` |

## 流血层数

一层 `PIE/TD_Stacks1.png` · 二层 `PIE/TD_Stacks2.png` · 三层 `PIE/TD_Stacks3.png` · 四层 `PIE/TD_Stacks4.png` · 五层触发 `PIE/TD_Stacks5.png` · 五层持续 `PIE/TD_FullMark.png` · 双目标 `PIE/TD_Twin.png` · E 拉回 `PIE/TD_Drag.png`

每个目标独立显示环绕血滴，每层一滴。流血跳伤时血滴脉动，满层时五滴保留，头顶额外出现斧徽。按 T 停止攻击，等流血到期后检查血滴和斧徽消失。按退格可立即清空训练状态。

血滴和斧徽的 Blender 源文件 `Darius-Bleed.blend` 对应 UE 中的 `SM_DariusBleed`、`SM_DariusCrest`。两种网格共用 `M_DariusMark`，按实例绘制，始终朝向镜头。目标靠近画面上缘时斧徽会调整位置和大小。

## 资源与表现

- 编辑器资源在 `/Game/Darius`。角色和底座分离，24 根骨骼，单材质槽，沿用手办的顶点配色。导入时 UE 自动重建了有效的 FBX 绑定姿势。角色仍为高精度源网格，约 19.6 万个三角形。
- `ABP_Darius` 的 AnimGraph 使用本地参考姿势、DefaultSlot 和输出姿势。角色表现类 `ATDDariusFigure` 响应训练场动作事件，把五个动画序列当作动态蒙太奇播放。动作由 30 fps 的时间点对齐，战斗结算独立运行。W 的按键只激活强化，强化后的攻击使用 W 动画。
- `NS_DariusSparks` 使用 Niagara 发射命中火花。拖尾采样 `fx_edge` 与 `fx_hook` 两根骨骼，地面预警使用测试场半径。血怒驱动 `M_DariusVinyl` 的 Rage 参数。
- 动画源和 FBX 在本目录中。Events.json `UE/Events.json` 的 frame 从零起算。Blender 单段帧号为 frame + 1。R 在 Land 结束拖尾。当前接入使用 C++ 动作时间和战斗事件，没有创建独立的 Anim Notify 资产。
- 现有测试关卡采用本地 GameMode 的训练逻辑，血怒只增加视觉反馈。Q 沿用圆形命中与治疗，E 沿用周围所有有效目标的测试设定。尚未检验打包版、大量同屏或联机特效同步。

## 验证记录

SimpleTDEditor Win64 Development 完整构建成功。项目 `SimpleTD.Combat` 的 8 项自动化测试全部成功。另在 PIE 实测普攻、强化后移速 75 降到 45、Q 命中两人并回血、E 拉回三个目标至距塔心 135、R 普通命中与斩杀、满层标记、血怒结束、超范围拒绝、技能前摇中重置。
