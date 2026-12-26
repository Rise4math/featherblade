# 《折羽远征：失风之塔》视觉基准与对战辨识度（Issue #5）

本目录交付《折羽远征：失风之塔》V0.1 灰盒阶段的原创新低成本视觉基准，供后续角色、球场、HUD 与特效资产统一沿用。所有颜色与几何尺度均对齐 `Content/Rules/Graybox.ini`、`Source/Feather/Private/FeatherViews.cpp` 与 `Source/Feather/Private/FeatherHUD.cpp`。

## 交付清单

| 文件 | 格式 | 用途 |
| --- | --- | --- |
| `ColorMaterialBaseline.svg` | 可编辑 SVG（1600×1000） | 一页式色彩、材质槽（粗糙度/金属度/自发光）与颜色+形状双重编码基准 |
| `CameraShot16x9.svg` | 可编辑 SVG（1920×1080） | 16:9 第三人称镜头示意图（FOV 80°，展示球场透视、角色剪影、落点标记与 HUD 视线避让） |
| `VisualBaseline.json` | JSON 设计令牌 | sRGB 十六进制与 UE5 `FLinearColor` 数值映射，便于材质参数集（MPC）与 UMG 同步 |

## 灰盒距离下的双重编码（颜色 + 形状）

为保证在第三人称追尾视角（玩家后方约 5.1 m、高 4.43 m、FOV 80°）以及色觉障碍条件下都能在 100 ms 内区分关键对战信息，全部核心元素均采用**颜色 + 几何形状**双重编码：

| 实体 / 反馈 | 主色（sRGB / UE LinearColor） | 形状 / 剪影编码 | 蓝图 / 参数接口 |
| --- | --- | --- | --- |
| 玩家（近端 `-X`） | 疾风青 `#4AC0E5` `(0.068, 0.527, 0.784)` | 修长收腰 + 上指双翼箭徽（`▲`） | `BP_PlayerView` · `Color` |
| 普通对手（远端 `+X`） | 炽珊瑚 `#EF7A59` `(0.863, 0.195, 0.099)` | 棱角护肩 + 菱形标志（`◆`） | `BP_OpponentView` · `Color` |
| 塔守 Phase I（远端 `+X`） | 暗绯红 `#E8563F` + 古铜金 `#D4A24C` | 宽肩羽冠 + 六边形徽记（`⬡`），体量高出普通对手约 15% | `BP_OpponentView` (`bBoss`) |
| 塔守 Phase II（`score >= 4`） | 烈焰红 `#FF3B30` + 琥珀金自发光 `#FFC247` | 展开风翼背饰 + 脉冲双环轮廓 | `OnFeatherCue(BossPhase)` |
| 羽毛球（来球） | 亮白 `#F7FAF8`（裙部 `#EDEBE0`） | 羽球锥体 + 屏幕空间十字准星（可触球变蓝扩框，精准窗口变薄荷绿菱框） | `BP_ShuttleView` / `AFeatherHUD` |
| 玩家瞄准点 | 晴空青 `#26B8F2` `(0.15, 0.72, 0.95)` | 实心圆点 + 细外环（`◎`） | `AFeatherCourtView::AimMarker` |
| 合法落点预报（IN） | 琥珀黄 `#FFC221` `(1.00, 0.76, 0.13)` | 粗实线双环同心圆（`◉`） | `AFeatherCourtView::LandingMarker` (`bGood=true`) |
| 出界落点预报（OUT） | 朱砂红 `#FC4730` `(0.99, 0.28, 0.19)` | 虚线外环 + 粗斜叉（`✕`） | `AFeatherCourtView::LandingMarker` (`bGood=false`) |

## 对比度与视线原则

- **场地明度压暗**：地板（近端 `#144042`、远端 `#1F4D4A`）与场外护区（`#1A242B`）保持低明度（L* 15–32）、中低饱和度与高粗糙度（`Roughness 0.78–0.88`），避免镜面高光干扰来球识别。
- **高对比度标线与网带**：4 cm 单打边线（`#DBE0C7`）与网顶白带（`#E3E3D4`）明度 L* ≥ 84；网身采用低存在感冷灰（`#576369`），确保透过球网仍能看清远端对手动作与落点标记。
- **失衡态色彩退饱和**：延续 `FeatherViews.cpp` 逻辑，角色重心从 100 降至 0 时主色向暗棕灰 `FLinearColor(0.37, 0.28, 0.24)` 插值，直观反映失衡状态。
- **第三人称安全视线**：HUD 全部收束于屏幕顶边（≤ 100 px）与底边（≤ 155 px），中央球网至底线区域保持零遮挡。

## 素材来源、字体许可与替换项

- **素材来源**：本目录所有 SVG 与 JSON 均由本项目原创绘制，无第三方版权素材，遵循仓库主许可。
- **推荐字体与许可**：
  - 英文/数字 HUD 推荐 **Inter**（SIL Open Font License 1.1，可免费商用与嵌入打包）。
  - 中文化 HUD 推荐 **Noto Sans SC / 思源黑体**（SIL Open Font License 1.1）。
  - 灰盒阶段默认回退至 UE5 内置 `GEngine->GetMediumFont()`，无需额外字体包即可运行。
- **后续替换项**：
  1. `BP_Court` 地板与网带材质可替换 `BasicShapeMaterial`，但须保留 `Color` 向量参数或接入 `VisualBaseline.json` 对应色值。
  2. `AimMarker` 与 `LandingMarker` 当前为圆柱体占位，建议后续替换为带透明遮罩的平面 Decal（分别对应 `◎`、`◉`、`✕` 贴图），保持与地板法向偏置 `1.6–1.9 cm` 避免 Z-fighting。
  3. 塔守 Phase II 视觉强化可在 `BP_OpponentView` 监听 `OnFeatherCue(BossPhase)` 切换高光材质实例与肩部羽翼部件。

## 验收与实机状态

- [x] 一页可编辑色彩与材质基准（`ColorMaterialBaseline.svg` + `VisualBaseline.json`）
- [x] 16:9 第三人称镜头示意图（`CameraShot16x9.svg`）
- [x] 玩家、普通对手、塔守、来球、合法落点与出界预报的颜色+形状双重编码
- [x] 标注素材来源、字体许可与替换项
- [ ] **UE5 实机导入与对比度复测**：当前远端环境无 UE5 编辑器与图形桌面，待在 Mac UE5 环境中导入材质参数并按 `Reports/Verification.md` 完成实机截图核对。
