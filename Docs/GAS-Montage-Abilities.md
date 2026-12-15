# SimpleTD 的 GAS 技能与动画通知

在 `L_Defense` 中把 Q 切换为手动，等怪物进入范围再按 Q。调节时机时，打开 `/Game/Darius/Montages/AM_Darius_Q`，在 `Ability` 通知轨上拖动两个 `TD Ability Event`。修改并保存后，重新进入 PIE 验证。

| 通知标签 | 服务端行为 |
| --- | --- |
| `Event.Ability.Impact` | 重新检查施法者和目标，在当前位置结算一次命中 |
| `Event.Ability.RecoveryEnd` | 结束 GA，解除施法锁定。剩下的收尾动画可被下个动作覆盖 |

## 从 Q 读代码

1. [英雄塔](../Source/SimpleTD/Private/Defense/TDDefenseTower.cpp) 持有骨骼网格、属性集和继承自 ASC 的 [UTDCombatComponent](../Source/SimpleTD/Private/Combat/TDCombatComponent.cpp)。玩家命令走拥有者的服务器 RPC，自动施法由服务端发起。两者进入同一个 `TryStart`。
2. [UTDAbility](../Source/SimpleTD/Private/Combat/TDAbility.cpp) 负责激活条件、目标、消耗、冷却和施法状态。激活时通过 GAS 事件数据携带本次选中的 Montage 和播放速率。带动作的技能使用 `ServerInitiated`，拥有者也播放动作，伤害由服务端结算。
3. [UTDMontageAbility](../Source/SimpleTD/Private/Combat/TDMontageAbility.cpp) 先在服务端创建两个 `WaitGameplayEvent` 任务，再启动 `PlayMontageAndWait`。[动画通知](../Source/SimpleTD/Private/Combat/TDAnimNotify_AbilityEvent.cpp) 在服务端播放到标记时向施法者发送 GameplayEvent。客户端无需上传帧号、目标或命中结果。
4. 事件匹配施法者和 Montage 后，`Contact` 按范围筛选当前存活目标。[UTDGA_Sweep](../Source/SimpleTD/Private/Hero/TDGA_Sweep.cpp) 为每个命中者应用物理伤害，按实际命中数量治疗。流血由 [UTDGA_Bleed](../Source/SimpleTD/Private/Hero/TDGA_Bleed.cpp) 监听 `Event.Hit.ApplyBleed`，伤害、治疗、流血和冷却的 GE 在 [TDEffects.cpp](../Source/SimpleTD/Private/Combat/TDEffects.cpp)。
5. 命中特效由受击目标 ASC 执行 GameplayCue，施法和治疗表现由施法者 ASC 执行。特效包丢失不会影响结算。

## 接入新技能

- 瞬发技能继承 `UTDAbility`，参考 W 的蓄力。带一次命中时机的技能继承 `UTDMontageAbility`，重写 `Impact`。新技能设置独立的 `Id`、`Slot`、目标规则和所需的命中事件。按需选择 `WindupCue` 和 `ImpactCue`。
- 打开 `/Game/Darius/GAS/GA_Darius_Q` 的 Class Defaults，配置 Montage、范围、冷却、伤害和回复系数。在英雄塔蓝图的 `HeroAbilities` 中设置技能类、等级、自动开关。普攻根据攻速调整播放速率，技能急速只调整冷却。详见 [三名英雄的配置与调试](GAS-Hero-Setup.md)。
- Montage 应使用动画蓝图中能播放的 Slot。添加两个 `TD Ability Event`，选择上表标签，使用 Branching Point 并启用专用服务器触发。通知应位于混出前且命中早于解锁。专用服务器上的网格也要更新动画。
- 这个基类每次激活最多结算一次。要实现多段攻击，应扩展事件处理并明确每段的去重规则。缺少命中通知时不会补伤害，缺少解锁通知时由正常播放完成收尾，打断会取消任务。
- 编辑器自动化测试在 [TDDefenseTests.cpp](../Source/SimpleTD/Private/Tests/TDDefenseTests.cpp)。运行 `SimpleTD.Combat`，重点看 `SweepMontage`、`InterruptSweep`、`CastAndBleed` 和 `HasteAndRange`。
