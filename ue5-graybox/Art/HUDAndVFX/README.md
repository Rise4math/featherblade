# 《折羽远征：失风之塔》HUD、落点与精准反击反馈（Issue #3）

本目录交付可逐项接入 UE5 的 HUD 组件套件、落点与精准反击双重编码规范，以及 `Perfect`、`DashRescue`、`Skill`、`Tape`、`BossPhase` 五类核心战斗反馈的图形与 VFX 触发参数（含可跳过的无特效降级状态）。

所有字段名严格对齐 `Source/Feather/Public/FeatherTypes.h`（`FFeatherFrame`、`FFeatherPresentationEvent`、`EFeatherCue`）与 `Source/Feather/Private/FeatherHUD.cpp`。

## 交付清单

| 文件 | 格式 | 用途 |
| --- | --- | --- |
| `HUDComponentsSheet.svg` | 可编辑 SVG（1920×1080） | 全部 HUD 组件规范与常见尺寸预览（比分、双方重心、体能、AP、五种球路、祝福、Boss 阶段、结算弹窗） |
| `LandingAndCounterFeedback.svg` | 可编辑 SVG（1600×900） | 落点预报（IN/OUT/Aim）与五类战斗反馈（`Perfect`/`DashRescue`/`Skill`/`Tape`/`BossPhase`）的图形对比与无特效状态 |
| `VFXCuePresets.json` | JSON 接口配置 | 绑定 `OnFeatherCue(Event)` 的 Niagara/材质/微顿帧/无特效降级预设表 |

## HUD 组件与 `FFeatherFrame` 绑定表

| 组件 | 锚点（16:9 基准 1280×720 缩放） | 读取字段 | 16:9 防遮挡说明 |
| --- | --- | --- | --- |
| 顶部比分与阶段牌 | 顶部居中 `(Centre-171, 18, 342×80)` | `PlayerScore`, `OpponentScore`, `bBoss`, `bBossPhase2` | 高度 ≤ 100 px，位于球场远端上方空白区 |
| 对手重心与战术条 | 左上 `(20, 22, 252×63)` | `OpponentBalance`, `bOpponentAttacks` | 不越过左侧边线延长线 |
| 难度与落点辅助 | 右上 `(Width-248, 22, 228×63)` | `Difficulty`, `bAssist` | 仅展示快捷键与开关态 |
| 玩家资源三连条 | 左下 `(20, Height-151, 252×108)` | `PlayerBalance`, `Stamina`, `AP`, `SkillCost` | AP 达标时条色切琥珀金 `#FFC247` |
| 五种球路与奥义栏 | 右下 `(Width-360, Height-123, 348×80)` | `Shot`, `AP`, `SkillCost`, `Blessing` | 选中项顶边加 2 px 亮青高光 |
| 底部动作与落点提示 | 底部居中 `(Centre-164, Height-115)` | `Phase`, `bPlayerServes`, `bInReach`, `bCounterWindow`, `bPredictionVisible`, `bPredictedIn`, `LandingSeconds` | 处于玩家脚下底线之后，不遮挡来球与地面落点 |
| 模态弹窗（暂停/祝福/结算） | 屏幕居中 `(Centre-338, CentreY-124, 676×247)` | `bPaused`, `Phase` (`Blessing`/`Won`/`Lost`/`LoadError`) | 半透明遮罩暂停回合操作 |

## VFX 触发与无特效降级（`OnFeatherCue`）

完整参数见 `VFXCuePresets.json`，核心映射如下：

- **`Perfect`（精准反击）**：薄荷绿 `#70FFB8` 菱形冲击环 + 拍面闪光 + 180 ms 羽球尾迹提亮；无特效模式保留 HUD 顶部 `PERFECT COUNTER / AP GAINED` 提示与菱形准星闪白。
- **`DashRescue`（冲刺救球）**：青白风尘弧线（沿 `Event.Velocity` 反方向）+ 地面滑步残影；无特效模式保留 HUD `DASH SAVE` 文本与短暂体能条闪烁。
- **`Skill`（奥义「破风」）**：琥珀金 `#FFC247` + 疾风青双色螺旋风刃尾迹，持续至下一次触球或落地；无特效模式保留 `GALE BREAK` 横幅与球体轮廓高亮。
- **`Tape`（擦网）**：网顶白带接触点 `Event.Contact` 触发 220 ms 白色微粒与横向涟漪；无特效模式保留 `TAPE CLIP` 文本提示。
- **`BossPhase`（塔守二阶段）**：远端塔守脚下扩散红金冲击波（0.65 s）+ 顶部比分牌 `PHASE II` 脉冲 2.4 s；无特效模式直接切换塔守二阶段材质与 `BOSS PHASE II` 横幅。

## 素材来源、许可与验收状态

- **素材来源**：100% 原创 SVG 与 JSON，无第三方付费或受限资产；字体遵循 Issue #5 视觉基准（Inter / Noto Sans SC，SIL OFL 1.1）。
- [x] 覆盖比分、双方重心、体能、AP、五种球路、落点辅助、祝福、Boss 阶段与结算的可编辑组件与尺寸预览
- [x] 提供 `Perfect`、`DashRescue`、`Skill`、`Tape`、`BossPhase` 图形与 VFX 预设及无特效降级状态
- [x] 16:9 窗口（1280×720 与 1920×1080）安全区核对，来球、HUD 与落点互不遮挡
- [ ] **UE5 实机接入验收**：待 Mac UE5 环境导入 UMG / Niagara 资产并复测对战画面与无特效开关。
