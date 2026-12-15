# SimpleTD 英雄 GAS 配置与调试

[技能设计](SimpleTD-Hero-Skills.md) · [蒙太奇通知](GAS-Montage-Abilities.md) · [技能专项测试](../Source/SimpleTD/Private/Tests/TDHeroAbilityTests.cpp)

## 在正式关卡测试

打开 `/Game/Maps/L_Defense` 并开始 PIE。点击英雄卡片，再点击下方出战按钮确认。每人独立选择，可以选相同英雄，出战后本局锁定。第一座塔生成后开始刷怪，晚加入的玩家接入当前波次。共用出生点时，服务器按 GameMode 的 Tower Spacing 为后续玩家分配空位，默认间距 380 厘米。

选人界面位于 `/Game/UI/WBP_HeroSelect`。卡片从下方的英雄塔蓝图读取名称、头像和五个技能图标，定位与简介取自 `DefaultGame.ini` 的 Roster 条目中的 Role 和 Summary。超过三人时可翻页。

单独调试英雄时，在输出日志命令框输入下表命令，再开始 PIE。输入 `SimpleTD.PIEHero None` 恢复正常选人。

| 英雄 | 编辑器命令 | 内容浏览器目录 | 塔蓝图 |
|---|---|---|---|
| 德莱厄斯 | `SimpleTD.PIEHero Darius` | `/Game/Darius/GAS` | `BP_Tower_Darius` |
| 无极剑圣 | `SimpleTD.PIEHero MasterYi` | `/Game/MasterYi/GAS` | `BP_Tower_MasterYi` |
| 深蓝 | `SimpleTD.PIEHero Sineva` | `/Game/Sineva/GAS` | `BP_Tower_Sineva` |

玩家连接 URL 上的 `?Hero=MasterYi` 优先，其次取关卡 URL 的 Hero 选项。均未提供时，编辑器可使用上表的预览命令，GameMode 还可以指定 Default Hero。服务器只接受 [DefaultGame.ini](../Config/DefaultGame.ini) 内的 Roster 条目，未指定或名称无效时打开选人界面。每位玩家的英雄都有自己的 ASC、属性集与技能实例。

按 Q、W、E、R 手动施放，空格普攻，T 切换普攻自动。点击技能栏的各个技能单独切换自动。剑圣冥想期间再按 W 会提前结束引导。施法中按键会保留最近一次未冷却的操作，最多等待 1.5 秒，恢复后优先于自动施法。技能栏会短暂显示排队、施放或无法施放的原因。测试数值时建议先关掉自动施法，避免其他技能干扰。

### 修改快捷键

在内容浏览器打开 `/Game/Input/IMC_Defense`，修改动作对应的按键，保存后重新开始 PIE。例如将 `IA_SkillQ` 改绑到数字 1，保留动作的 `Command = Q`，它仍然请求第一个技能槽，战斗面板会显示实际键名。为同一动作添加第二个按键时，复用原动作资源即可。单机阵亡后默认按回车重新挑战。

训练场、剑圣展示和深蓝展示分别使用 `IMC_CombatLab`、`IMC_MasterYiPreview` 和 `IMC_SinevaPreview`。各场景在 [DefaultGame.ini](../Config/DefaultGame.ini) 的对应类下配置 `InputContext`。所有动作在按下时触发一次，正式战斗仍由服务器校验技能和目标。

### 波次

刷怪参数在 [DefaultGame.ini](../Config/DefaultGame.ini) 的 `TDDefenseMode` 段。默认每组 4 只（GroupSize），每 30 只进入下一波（EnemiesPerWave），攻击力倍率 0.32（AttackMultiplier），普通、精英和首领均适用。

## 朝向和击倒

- 服务器在锁定目标时转身，普通攻击命中时再次对准目标。剑圣 Q 每段会朝向这一段选中的敌人。塔的局部 +X 是正面，英雄塔蓝图的 Visual Yaw 用于校准模型导入轴，不改变扇形和正背面判定。
- 深蓝 `GA_Sineva_E` 的 Bash 分类可调整 Knockback Distance（155 厘米）、Knockback Height（170 厘米）、Knockback Time（1 秒）和 Recovery Time（2 秒）。手动、自动、钩爪和格挡触发的盾击都用这套参数。
- 深蓝击倒分为腾空、起身两段，均不受韧性缩短。控制期间不能移动、攻击和施法。位移免疫只阻止腾空和后退，控制免疫会阻止整个击倒。
- `GA_Sineva_W` 与 `GA_Sineva_E` 的 Cone Degrees 均为 360。钩爪覆盖半径 550 内所有目标，各自显示拉索，0.5 秒后触发半径 225 的盾击。格挡本身仍有朝向要求。
- `GA_Sineva_Q` 的 Flight Time 为 0.45 秒，爆炸中心在投掷时确定，服务器在落地时按 Explosion Radius 查询范围。金色抛物线和爆炸刀环、青色钩索和盾击冲击波由 [TDSinevaFX](../Source/SimpleTD/Private/Defense/TDSinevaFX.cpp) 接收 GameplayCue 绘制。

## 查看英雄与技能说明

进入 `L_Defense`，左上角展示英雄头像和资源。鼠标停在被动或 Q、W、E、R 上时，左下角显示说明。移开鼠标收起。点击主动技能仍然切换自动施放。

在塔蓝图的 **Hero Abilities** 中展开对应的授予项，编辑 Display Name 和 Description。正文按技能实际等级读取 GA 类默认值，冷却使用战斗层同一套急速公式，技能图标上的倒计时表示当前这一轮的剩余冷却。下表是说明里可用的几种写法。

| 写法 | 作用 |
|---|---|
| `{BaseDamage}` | 取当前技能 BaseDamage 的当前等级数值 |
| `{AttackRatioPct}` | 把 AttackRatio 转为百分比，字段与技能蓝图中的名称对应 |
| `{BleedEffect_Duration}` | 从 BleedEffect 引用的 GE 读取持续时间，Period 和 Stacks 分别表示间隔、层数上限 |

Hero Name 和 Portrait 控制头像区。Passive Portrait 可选，角色获得 Passive Status 时启用。德莱厄斯此项留空，血怒期间仍使用英雄头像，出血图标放在技能栏第一格。Skill Icons 的顺序依次是被动、Q、W、E、R。技能说明卡、鼠标悬停与图标赋值的蓝图事件位于 `/Game/UI/WBP_GASPanel`。

| 资源 | 位置 |
|---|---|
| 德莱厄斯头像、出血与其他技能 | `/Game/Darius/Icons` |
| 剑圣头像与技能 | `/Game/MasterYi/UI` |
| 深蓝头像与技能 | `/Game/Sineva/UI` |
| 导入用的 PNG 与深蓝图标重绘记录 | [ArtSource/UI/HeroHUD](../ArtSource/UI/HeroHUD) |

## 在蓝图中调数值

打开对应资产的 **类默认值（Class Defaults）**，编辑后编译并保存，再开一局。数据型蓝图可直接打开默认值面板。

| 改动 | 资产与字段 |
|---|---|
| 基础攻击力、攻击距离、生命、双抗、初始回蓝等 | 塔蓝图中的 `Starting Stats` |
| 技能等级和开局是否自动 | 塔蓝图的 `Hero Abilities` 各项中的 `Level` 和 `Automatic`。被动没有自动开关逻辑 |
| 冷却、蓝耗、选敌、距离、扇形角度 | 各主动技能蓝图的 `Cooldown Seconds`、`Mana Cost`、`Target Order`、`Range`、`Cone Degrees`。普攻优先使用角色当前攻击距离 |
| 普攻间隔、普攻动画 | `GA_英雄名_Attack` 的 `Cooldown Seconds`、`Montage`。德莱厄斯的 W 强化攻击另用 `Empowered Montage` |
| 出血、手雷流血的周期和持续时间 | `GE_Darius_Hemorrhage` 和 `GE_Sineva_Shrapnel` 的 `Period` 与 `Duration Magnitude`。两者按施加者分别计算，层数上限各为 5 和 1 |
| 技能伤害、治疗、增益、控制、概率、持续时间 | `GA_英雄名_Passive` 和 `GA_英雄名_Q/W/E/R` 各自的技能分组 |

例如将德莱厄斯 Q 改为 3 级，在塔蓝图的 Hero Abilities 中找到 `GA_Darius_Q`，把 Level 设为 3。然后在 `GA_Darius_Q` 中调整数组下标 2 的 Base Damage、Attack Damage Ratio 和 Cooldown Seconds。默认应为 110、1.2 和 6.5 秒。

- 数组首项对应 1 级。一个元素表示所有等级共用，超出数组范围取最后一项。角色开局默认授予 1 级。被动等级也使用这项配置。
- 比例使用小数，0.17 表示 17%。范围使用 UE 世界单位，角度使用整个扇形的度数。时间单位为秒。持续伤害的时长建议为周期的整数倍。
- 普攻间隔受额外攻速影响，主动技能基础冷却受技能急速影响，大招还叠加大招急速。深蓝反击的独立冷却跳过急速。
- 额外 AD 等于当前 AD 减去本局初始 AD。局内升级和临时加成都计入。德莱厄斯出血按每层整段伤害平分到每次跳伤，深蓝手雷按每次跳伤单独取系数。

## 机制与代码入口

- [英雄塔](../Source/SimpleTD/Private/Defense/TDDefenseTower.cpp) 授予蓝图类及等级。手动命令与自动选择均经 [ASC](../Source/SimpleTD/Private/Combat/TDCombatComponent.cpp) 的 `TryStart` 进入 [技能基类](../Source/SimpleTD/Private/Combat/TDAbility.cpp)。服务器负责目标、消耗、冷却、伤害和状态。客户端读取复制属性和 GE 计时。
- 德莱厄斯的 [Q](../Source/SimpleTD/Private/Hero/TDGA_Sweep.cpp)、[出血与血怒](../Source/SimpleTD/Private/Hero/TDGA_Bleed.cpp)、[强化普攻与 W、E、R](../Source/SimpleTD/Private/Hero/TDHeroSkills.cpp) 使用独立技能。R 的命中读取自己的旧层数。直接击杀精英或 BOSS 刷新 R 自身。W 只在强化普攻直接击杀时返还已付蓝耗并减半剩余冷却。
- [剑圣](../Source/SimpleTD/Private/Hero/TDMasterYiAbilities.cpp) 通过 GAS Repeat 任务处理 Q 多段和 W 持续治疗。暂停 E、R 时先补足预计时长，提前结束扣回尚未消耗的引导时间。不可选取拦截新目标和直接命中，已附着的持续伤害继续执行。参与击杀按对该敌人造成过有效伤害的存活角色去重。
- [深蓝](../Source/SimpleTD/Private/Hero/TDSinevaAbilities.cpp) 的 E 将同一批请求合并，钩爪优先于反击，反击优先于独立施放。仅独立施放提交 E 蓝耗和冷却。盾击成功后对整组倒地目标发起一次普攻，每个命中者独立处理格挡、减伤和攻击附伤。位移免疫与控制免疫分开判定。

## 文档未指定的初值

- 保留塔原有基础属性。德莱厄斯 W 蓝耗 30，其他技能暂为 0，塔每 5 秒回 10 点法力。出血和血怒加攻按 1 至 18 级在文档端点之间线性插值，血怒加攻四舍五入到整数。
- 德莱厄斯 E 为 120°，W 强化窗口为 5 秒。剑圣 Q 默认 1.5 秒四段，W 每 0.5 秒回复一次，每秒积累一层双击，半血及以下允许自动冥想。深蓝钩爪收拢至 145，深蓝普攻距离 500。
- 三人的普攻、德莱厄斯 Q/E/R 和强化普攻由蒙太奇通知驱动。剑圣和深蓝的主动技能使用即时效果或技能任务。深蓝根据大招状态选取普通或持盾普攻蒙太奇，格挡与 Q/W/E 通过 GameplayCue 驱动动作，盾击使用独立图标。详见[深蓝动画与试玩说明](../ArtSource/Figurines/SinevaClassic/Runtime/README.md)。
