# 深蓝 · 正式防御塔与手办展示

> 本文保留本机制作记录。预览及导出中间文件仅在原工作目录中可用，仓库收录范围见[项目说明](../../../../README.md)。

## 在正式关卡试玩

打开 `/Game/Maps/L_Defense`，在输出日志命令框输入 `SimpleTD.PIEHero Sineva`，再开始 PIE。需要逐个点技能时，先在界面关闭相应技能的自动施放。空格普攻，T 切换自动普攻，Q、W、E、R 施放技能。输入 `SimpleTD.PIEHero None` 可恢复默认选人，下一局生效。

`BP_Tower_Sineva` 使用 `SK_Sineva_Classic` 和 `ABP_Sineva`。角色维持原有的 40 骨骼，盾牌由 `Packed`、`Clearance` 和 `SN_Deployment` 三条曲线控制。确认腰挂位置时要同时观察正面和侧面。

| 事件 | 常态 | 大招期间 |
| --- | --- | --- |
| 休息 | Idle | X_Hold，右侧腰挂 |
| 普攻 | AM_Sineva_Attack | AM_Sineva_X_Attack，命中通知 0.500 秒，解除施法锁定 1.083 秒 |
| Q | G | X_G |
| W | V，收拢后根据实际盾击结果接后续动作 | X_V，成功击倒接 X_V_Bash_Attack |
| E | 临时取盾，盾击后收盾 | X_Bash，成功击倒接 X_Bash_Attack |
| 格挡 | 背部格挡 RearBlock | X_Block，反击击倒后接 X_Block_Bash_Attack |
| R | X_On 展盾 | 状态到期 X_Off 收盾 |

普攻通知按攻速缩放。技能和格挡读取服务器发出的 GameplayCue，大招姿势读取 `Effect.Sineva.RiotSuit`。Q 和 E 保留即时结算，W 仍由技能任务决定收拢时刻。短时间连续触发时会压缩表现并限制排队长度。盾击附带的追击只由原有的 `StrikeGroup` 结算一次，动画不发起第二次攻击。动画里自带的特效跟随骨骼，不能用它们的落点判定命中。

## 在展示关卡核对动作

打开 `/Game/Maps/L_Sineva` 并运行 PIE。关卡播放固定的 29 秒展示片，双人窗口分别控制各自的镜头和进度。这里的快捷键只用于检查画面，不消耗技能。

| 按键 | 演示 |
| --- | --- |
| T / F / C | 从头播放、暂停或继续、切换镜头 |
| H | 定格第 390 帧，检查腰挂、盾面文字和观察窗 |
| 空格 / P | 普攻、背部格挡 |
| V / G | 常态钩爪、常态手雷 |
| X 或 R | 展盾 |
| U | 持盾普攻 |
| B | 格挡、盾击、追击、回稳 |
| Q / W / E | 持盾手雷、钩爪连招、盾击连招 |

腰挂 `PIE/TD_SNGuard.png` · 普通攻击 `PIE/TD_SNBasicAttack.png` · 持盾普攻 `PIE/TD_SNShieldAttack.png` · 格挡 `PIE/TD_SNCounter.png` · 盾击 `PIE/TD_SNBashImpact.png` · 钩爪 `PIE/TD_SNHookCast.png` · 追击 `PIE/TD_SNFollow.png` · 手雷 `PIE/TD_SNNetCast.png`

## 更新与验证

`export_sineva.py` 从 SingleTD 的 `Sineva-Classic.blend` 导出厘米制 FBX 和形态曲线。源文件保存在 `UE`，事件帧见动作清单 `Sineva-Actions.json`。展示和技能均使用 24 fps 源数据，包含 18 段独立动作与一段连播。

退出 PIE 后，在 SimpleTD 的本地 Unreal MCP 调用 `AssembleSineva` 可原位重导深蓝的模型和序列并重建曲线。调用 `BindSineva` 绑定动作库、动画蓝图和普攻变体。已有的蒙太奇保留手工调整过的通知。用 `InspectSineva` 核对片段时长，`TestSineva` 启动 `SimpleTD.Combat.Sineva` 回归测试，`InspectDefense` 在正式关卡 PIE 期间显示当前动作、混合权重和蒙太奇。

