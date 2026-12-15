# SingleTD 战斗框架使用说明

> 历史版本。SimpleTD 现已使用 UE 原生 GameplayAbilities。当前实现和新增技能的接入方式见 [GAS 技能与动画通知](GAS-Montage-Abilities.md)。

UE 5.8 C++ 运行时模块。框架直接使用 GameplayTags、ActorComponent、引擎网络复制和委托，未依赖 GameplayAbilities。工程默认进入引擎空地图，战斗范例由自动化测试驱动。本文描述已经实现的接口，早期 v0.1～v0.3 文档中的其余内容仍属设计提案。

## 从一次施法读代码

1. 从 [TDAbilityExamples.cpp](../Source/SimpleTD/Private/Examples/TDAbilityExamples.cpp) 的 `MakeSiphon` 开始。它定义一次施法如何命中目标、施加持续伤害并按实际命中次数回血。
2. 看 [TDAbility.cpp](../Source/SimpleTD/Private/Combat/TDAbility.cpp) 的 `TryActivate`。服务端检查授权、目标、控制、冷却、法力和额外条件，再一次性提交消耗。技能可在执行时撤销自己。
3. 看 [TDCombatTypes.cpp](../Source/SimpleTD/Private/Combat/TDCombatTypes.cpp) 的 `ResolveDamage` 和 [TDCombatComponent.cpp](../Source/SimpleTD/Private/Combat/TDCombatComponent.cpp) 的 `ApplyHit`。前者只计算，后者扣资源并通知死亡。
4. 看 [TDEffects.cpp](../Source/SimpleTD/Private/Combat/TDEffects.cpp) 的 `ApplyEffect` 与 `AdvanceEffects`。同一份效果定义可在不同目标上形成不同实例。目标按世界时间处理到期与周期，只在有定时工作时启用组件 Tick。
5. 对照 [TDCombatTests.cpp](../Source/SimpleTD/Private/Tests/TDCombatTests.cpp) 的 `CoopCast`。同一技能对两个敌人分别造成 122 和 116 点伤害，差别来自队友在首跳后施加的减魔抗。

## 接入塔和敌人

在需要战斗的 Actor 构造函数中，通过 `CreateDefaultSubobject<UTDCombatComponent>` 创建组件，Actor 开启复制。需要同步位移的 Actor 还要开启移动复制或使用已有的移动同步方案。服务端在组件注册以后初始化，下面的 Tower 和 Enemy 都是已注册的组件引用。

```cpp
#include "Combat/TDCombatComponent.h"
#include "Examples/TDAbilityExamples.h"

void RunExample(UTDCombatComponent& Tower, UTDCombatComponent& Enemy)
{
	Tower.InitializeCombat({
		{ETDStat::MaxHealth, 100.f},
		{ETDStat::MaxMana, 50.f},
		{ETDStat::AbilityPower, 80.f}
	});
	Enemy.InitializeCombat({{ETDStat::MaxHealth, 300.f}});

	const FTDAbility Skill = TDExamples::MakeSiphon();
	Tower.GrantAbility(Skill);
	Tower.TryActivate(Skill.Id, {&Enemy});
}
```

`InitializeCombat` 用于出生或明确重置，它会移除已授予技能、状态与冷却。升级和换装使用效果。外部绑定的委托由绑定方管理，装备卸下、Actor 复用时应按保存的 FDelegateHandle 解除绑定。

索敌、阵营、距离与选择时机由服务端调用者决定。传入候选数组会按顺序过滤无效、异世界、已死和重复的目标，首个剩余目标为主目标。指定单体技能只传一个目标即可。不要将客户端提交的目标集合直接用于结算。

## 如何添加新规则

| 目标 | 扩展位置 |
| --- | --- |
| 新技能 | 注册原生 Gameplay Tag，构造 FTDAbility，填写消耗、冷却、条件和 Execute |
| 被动穿透或装备属性 | 添加不设到期时间的 FTDEffect，在 Modifiers 里填属性、固定值和比例。保存返回的句柄，卸下时调用 RemoveEffect |
| 下一击强化 | 施加临时状态，命中成功后消耗。参见 MakePrime 和 MakeBasicAttack |
| 叠层与独立伤害 | 用 GetStacks(Id, &Cast.Source) 区分两个玩家的叠层。参见 MakeFinisher |
| 消耗标记与扩散 | 主目标有自己的标记才遍历其余候选目标。参见 MakeBrand 和 MakeArc |
| 禁锢和打断 | 通过 GrantedTags 限制移动、普攻或施法。敌人移动逻辑查询 BlockMovement；前摇代码订阅 OnInterrupted，取消旧计时或动作，出手时再次检查 |
| 特殊位移 | 用 Execute 调用世界逻辑。MakeDisplacement 示范平面拉近和向外传送。实际地图的路径回退、碰撞落点与免疫由该技能决定 |
| 装备触发 | 命中响应用 OnDirectHit，整次施法用 OnCastFinished。额外伤害用 MakeHit 指定 Secondary 后交给目标 ApplyHit，不会再次触发直接命中 |

当前一条技能只有一个 Execute。可将多个 C++ 函数依次应用于同一 FTDCast，复用目标、伤害入口和命中汇总。未来若引入可编辑组合，组合器只需生成这个执行函数。不要递归调用 TryActivate 来模拟子步骤，否则会重复承担法力、冷却和被动结算。当前同一施法者嵌套激活会被拒绝。

## 重要约定

- **时间**　Duration 为零表示永久，Period 为零表示没有周期回调。非零周期至少 0.001 秒。刷新同周期效果保留下次跳伤时刻，更新数值快照。周期与到期重合时先结算最后一跳。每个目标单独按时间处理，未实现全局帧回滚。
- **来源**　PerSource 按来源组件与效果 ID 分组，Shared 共用一组并采用最后施加者的参数，Independent 每次新增。共享组当前不实现自动选择最强来源。来源是弱引用，持续伤害可以在来源销毁后按快照继续。跨局统计需要另外保存稳定玩家标识。
- **面板**　比例用小数。装备提供 20% 护甲穿透时填 `{ETDStat::ArmorPenPercent, 0.2f}`。两份独立 20% 穿透合计 36%。普通属性按固定值求和再乘同类百分比和，抗性下限为零，韧性上限为 70%。MaxMana 是法力上限，当前法力读 GetVitals().Mana。
- **控制**　bAffectedByTenacity 决定是否在施加时缩短时长。bInterrupts 发出打断信号。同一限制有多个来源时，最后一个来源消失才解除限制。示例中的击飞演示行动限制与时长，未制作空中运动曲线。
- **回调**　CanCast 只读。技能执行与脉冲使用同步函数。FTDCast 和委托参数是临时引用，不得跨帧持有。长期保存的回调捕获数值或弱引用，不能依赖局部变量或裸 UObject 指针的生命周期。一次伤害的 OnDamaged 与 OnDeath 回调期间拒绝对该目标重入 ApplyHit。需要追伤时使用伤害提交后的 OnDirectHit。
- **联机**　GetStat、GetStacks、冷却和技能授权供服务端使用。客户端从 GetVitals 和 GetVisibleEffects 读取表现状态，订阅 OnVitalsChanged 和 OnEffectsChanged，并在绑定时先读取一次当前值。状态摘要包含标签、层数和服务端到期时刻。客户端没有来源归属、完整属性、技能栏或预测数据。当前未提供玩家指令 RPC、房间、关卡或完整战斗循环。

## 复验

在项目根目录运行 PowerShell 命令 `.\Scripts\TestCombat.ps1`。引擎不在默认目录时可指定 `-EngineDir`。脚本构建编辑器目标，用无界面模式执行 `SingleTD.Combat` 组，并检查本次生成的 `Saved/CombatTests/index.json`。网络用例在同一进程中创建一个服务端世界和两个客户端世界，验证权限、生命值、控制施加和到期。它没有覆盖跨机、断线重连或大规模怪群压力测试。
