# 《折羽远征：失风之塔》球场、羽毛球与球拍资产（Issue #9）

本目录交付零依赖、UE5 厘米尺度的单打球场、渐变网带、可替换球拍与羽毛球可编辑参数工程、`OBJ + MTL` 网格生成器及几何校验脚本，全部尺度严格对齐 `Content/Rules/Graybox.ini` 与 `Art/VisualBaseline/VisualBaseline.json`。

## 拆分网格与坐标/尺度规范（UE5 厘米）

运行生成器将在 `Exports/` 产出 6 个清楚拆分的 `.obj` 静态网格与共享材质库 `CourtAndGear.mtl`：

| 网格文件 | 蓝图接入点 | 原点与朝向 | 关键尺寸（cm） | 材质槽 |
| --- | --- | --- | --- | --- |
| `SM_CourtFloor.obj` | `BP_Court`（关闭 `Use Primitive Court`） | 网心 `(0,0,0)`；`X` 场长（玩家 `-X`）、`Y` 场宽、`Z` 向上 | 单打线中心跨度 `1340.0 × 518.0`；短发球线 `±198.0`；标线宽 `4.0`、顶高 `Z = 1.2`（低于 `AimMarker` `1.6` 与 `LandingMarker` `1.9`） | `M_Surround`, `M_CourtNear`, `M_CourtFar`, `M_CourtLine` |
| `SM_CourtNet.obj` | `BP_Court` | 网心 `(0,0,0)` | 网柱位于 `Y = ±305.0`、高 `155.0`；网顶白带宽 `4.5`，高度自网心 `152.4` 线性渐变至两端 `155.0` | `M_NetPost`, `M_NetMesh`, `M_NetTape` |
| `SM_RacketHandle.obj` | `BP_PlayerView` / `BP_OpponentView` 的 `RacketAnchor`（`hand_r_socket`） | 握柄挂点 `(0,0,0)`，`+Z` 指向拍头 | 拍柄+中杆长 `41.0`（`Z ∈ [-8.5, 32.5]`），对齐 `FeatherViews.cpp` 灰盒位置 | `M_RacketGrip`, `M_RacketShaft` |
| `SM_RacketHead.obj` | `RacketAnchor`（关闭 `Use Primitive Racket`） | 共享 `RacketAnchor` 原点 | 拍面中心 `Z = 44.0`，拍框 `27.0 × 37.0`（`Y × Z`） | `M_RacketFrame`, `M_RacketStrings` |
| `SM_Shuttle_Cork.obj` | `BP_ShuttleView` (`Cork`) | 仿真中心 `(0,0,0)`，**局部 `+Z` 为飞行朝向** | 球头半径 `3.3`（直径 `6.6`，对齐 `Graybox.ini` `radius=0.033 m`） | `M_ShuttleCork` |
| `SM_Shuttle_Skirt.obj` | `BP_ShuttleView` (`Skirt`) | 共享仿真中心，羽裙沿 **`-Z`** 延伸 | 16 羽肋锥体，`Z ∈ [-8.6, -1.4]`，裙口半径 `2.55 → 4.65` | `M_ShuttleSkirt` |

## 生成与几何校验（三项分离）

```bash
# 1. 仅生成 6 个 OBJ 网格与 CourtAndGear.mtl（不修改校验基准）
python3 ue5-graybox/Art/CourtAndGear/build_court_gear.py --render

# 2. 首次生成或在修改参数后写入校验基准
python3 ue5-graybox/Art/CourtAndGear/build_court_gear.py --write-baseline

# 3. 独立校验 Exports/ 几何、包围盒、朝向与 SHA-256
python3 ue5-graybox/Art/CourtAndGear/build_court_gear.py --verify --strict-sha
```

## UE5 导入设置

1. 将 `Exports/SM_*.obj` 与 `Exports/CourtAndGear.mtl` 拖入 UE5 `Content/Art/CourtAndGear/`。
2. 导入选项：
   - **Convert Scene Unit**：`False`（网格顶点已直接采用 UE5 厘米尺度）。
   - **Import Normals**：`Import Normals and Tangents`。
   - **Material Import Method**：`Create New Materials`（自动读取 `CourtAndGear.mtl` 材质槽；可在主材质中暴露 `Color` 向量参数以兼容灰盒动态着色）。
3. 第三人称视角可见性：地板顶面 `Z = 0.0 cm`，标线顶面 `Z = 1.2 cm`，确保 `AFeatherCourtView::PresentMarkers` 放置在 `Z = 1.6 cm`（瞄准点）与 `Z = 1.9 cm`（落点预报）的标记无遮挡、无 Z-fighting。

## 素材来源与验收状态（如实记录）

- **素材来源**：100% 原创程序化几何生成，无第三方版权模型或贴图。
- [x] 已完成可编辑参数工程（`court_gear_spec.json`）、共享材质库（`CourtAndGear.mtl`）与零依赖 OBJ 生成/校验脚本（`build_court_gear.py`）。
- [ ] **本机/CI 渲染与基准校验**：提交本 PR 时本机 Mac 离线，尚未执行 `--write-baseline` 与 `--verify` 实跑，待联网或 CI 执行后补充 `court_gear_verification.json`。
- [ ] **UE5 实机导入与第三人称视口验收**：待 Mac UE5 环境导入网格、绑定 `BP_Court`/`BP_ShuttleView`/`RacketAnchor` 并复测。
