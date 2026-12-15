# 英雄 HUD 图源

- 德莱厄斯使用玩家提供的第二张图作为常态头像 `T_Darius_Portrait.png`，第一张红色头像作为被动出血 `T_Darius_Hemorrhage.png`。进入血怒后保留常态头像。两张贴图均位于 `/Game/Darius/Icons`。早期界面仍可引用原有血滴。
- 深蓝头像 `T_Sineva_Portrait.png` 取自玩家提供的 2876 × 1800 干员选择截图。原图左上角为坐标原点，截取 (98, 1490) 开始的 218 × 218 像素，避开选中框、绿点及职业标志。未生成新头像。
- 深蓝技能图以同一张截图左侧的四个图标为准，盾击沿用原先的斜盾造型。用内置 image_gen 重绘为透明白色剪影。图集为 3 列 2 行，每格 512 × 512，第一行从左至右为被动、Q、W，第二行为 E、R、留空。下列 PNG 作为独立 UE Texture2D 导入 `/Game/Sineva/UI`，游戏使用的贴图尺寸上限为 256。
- 剑圣头像与技能沿用项目内资产。

| 文件 | 对应技能 |
|---|---|
| [T_Sineva_P.png](T_Sineva_P.png) | 后方防护 |
| [T_Sineva_Q.png](T_Sineva_Q.png) | 刀片刺网手雷 |
| [T_Sineva_W.png](T_Sineva_W.png) | 多功能钩爪 |
| [T_Sineva_E.png](T_Sineva_E.png) | 盾击 |
| [T_Sineva_R.png](T_Sineva_R.png) | 防暴套装 |

## 重新导入

源文件名与目标贴图同名。通过 Unreal MCP 的 `ImportHeroHUD` 导入，默认保留已有贴图。传入 `bUpdateExisting=true` 时仅刷新像素发生变化的贴图，跳过未保存的资产。原有引用保持有效。

## 深蓝图集提示词

```text
Use case: background-extraction. Game HUD sprite sheet for use as 5 independent transparent white glyphs at 48px. Image 1 is the SOURCE: faithfully restore the four small ability symbols visible in the left-hand vertical list at x≈535 next to the Chinese ability names. Remove the crossing green line and the scene behind them. Use the exact silhouette concepts from that vertical list, preserving their orientation and shapes. Image 2 is the reference for the fifth glyph, shield bash; keep its pose but simplify and remove all color fringing and dots.
OUTPUT ONLY a 3:2 landscape TRANSPARENT sprite sheet with EXACTLY 3 columns and 2 rows of equal square cells, aligned to an invisible grid. Each single symbol optically centered within its own cell at 78% of cell height. Uniform padding. Leave the bottom-right sixth cell entirely transparent.
TOP LEFT: rear protection, simple white side-profile head and torso facing LEFT, vertical plate at his back, secondary thin outlined shield crest behind him, same as lowest glyph in screenshot. TOP CENTER: round wire grenade from third glyph, white circle with small angled fuse top left, negative gear ring surrounding solid white circular hub, curved wire accent. TOP RIGHT: grappling hook from second glyph, white diagonal shank from arrow-like three-prong angular grapnel head top left down to eyelet with short curled tether bottom right.
BOTTOM LEFT: the tilted rectangular shield bash of image 2, with narrow slit, speed ticks on left, angular impact on right. BOTTOM CENTER: armor vest from first glyph in screenshot with two rectangular plates at bottom and split chest above, two small slits in left chest plate. BOTTOM RIGHT: empty.
All five pictograms are clean monochrome matte white flat stencil silhouettes, open negative space through holes. Serious utilitarian game interface, bold simple uniform fills for excellent legibility, crisp smooth edges, no thin detailing, no characters or scene from screenshot, no faces except featureless profile silhouette, no blue, colored edges, cartoon, chibi, gradient, glow, shadow, texture, halftone, frames, boxes, dividers, backgrounds, typography, letters or labels. True transparent alpha.
```
