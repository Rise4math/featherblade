# 《折羽远征：失风之塔》玩家、普通对手与塔守占位角色模型（Issue #4）

本目录交付三套共享 17 骨骼接口的低模蒙皮角色生成工程与严格校验基准，采用 **UE 5.6 Interchange 原生可导入的 glTF 2.0（`.gltf`，内嵌二进制缓冲）** 交付，支持零依赖复现生成，完整保留 `hand_r_socket` 球拍挂点骨骼。

## 角色清单与剪影辨识度

| 角色文件 | 骨骼数 | `hand_r_socket` | 三角面 | 身高 / 肩翼宽（UE5 cm） | 剪影特征与材质槽 |
| --- | --- | --- | --- | --- | --- |
| `SK_Player.gltf` | 17 | 是 | 192 | `178.0 × 80.5 cm` | 修长流线 + 背后风带；`M_SK_Player_Primary`（疾风青）、`Accent`、`Skin` |
| `SK_Challenger.gltf` | 17 | 是 | 204 | `181.6 × 89.5 cm` | 棱角护肩；`M_SK_Challenger_Primary`（炽珊瑚）、`Accent`、`Skin` |
| `SK_TowerKeeper.gltf` | 17 | 是 | 240 | `217.5 × 139.3 cm` | 高大冠冕 + 宽肩斗篷 + Phase II 羽翼槽（`M_TowerKeeper_Phase2Wing`，一阶段可隐藏/降自发光，二阶段点亮） |

## 共享骨架层级与坐标规范

- **原点**：`root` 位于脚底中心 `(0, 0, 0)`；glTF 2.0 采用标准米制 Y-up，UE 5.6 Interchange 导入时自动换算为 UE 厘米（`1 m → 100 cm`）并对齐 Z-up，导入时在 **Transform → Force Front XAxis**（或旋转 Yaw `-90°`）使角色前向对齐灰盒约定的 **本地 `+X`**。
- **17 骨骼命名**：`root` → `pelvis` → `spine` → `chest` → `neck` → `head`；左臂 `upperarm_l` / `forearm_l` / `hand_l`；右臂 `upperarm_r` / `forearm_r` / `hand_r` → **`hand_r_socket`**；双腿 `thigh_l` / `shin_l`、`thigh_r` / `shin_r`。

## 生成与独立校验（三项分离）

```bash
# 1. 仅生成 3 套 glTF 2.0 蒙皮角色到 Exports/（不修改校验基准）
python3 ue5-graybox/Art/Characters/build_characters.py --render

# 2. 独立校验骨骼、hand_r_socket、脚底原点、剪影身高梯度与 SHA-256
python3 ue5-graybox/Art/Characters/build_characters.py --verify --strict-sha

# 3. 仅在有意修改角色参数后更新基准校验表
python3 ue5-graybox/Art/Characters/build_characters.py --write-baseline
```

## UE5 `Rig` 与 `RacketAnchor` 替换步骤

1. 将 `Exports/SK_*.gltf` 拖入 UE 5.6 `Content/Art/Characters/`，首套角色生成共享 `SKEL_FeatherHumanoid`，其余两套导入时指定复用同一骨架。
2. 打开 `BP_PlayerView`（与 `BP_OpponentView`）：
   - 选中 `Rig`（`USkeletalMeshComponent`），指定对应的 `SK_Player` / `SK_Challenger` / `SK_TowerKeeper`。
   - 确认 `RacketSocket` 默认值保持 `hand_r_socket`（与骨骼名一致，`BeginPlay` 会自动将 `RacketAnchor` 吸附到该挂点）。
   - 关闭 `bUsePrimitiveBody` 隐藏灰盒圆柱人体；若同时接入 Issue #9 球拍网格，挂入 `RacketAnchor` 并关闭 `bUsePrimitiveRacket`。
3. 如需 `.fbx` 格式供旧版工具链使用，在安装 Blender 后执行 `blender --background --python-expr "import bpy; bpy.ops.import_scene.gltf(filepath='Exports/SK_Player.gltf'); bpy.ops.export_scene.fbx(filepath='Exports/SK_Player.fbx')"` 即可无损转换。

## 素材来源与验收状态（如实记录）

- **素材来源**：100% 原创程序化蒙皮网格，无第三方版权资产。
- [x] 已在 Linux 沙盒通过三个独立进程（`PYTHONHASHSEED=11 / 999 / 777`）实跑生成全部 3 套 glTF 2.0 蒙皮角色，完成骨骼、权重、脚底原点、剪影比例与严格 SHA-256 交叉校验（见 `characters_verification.json`）。
- [ ] **UE5 实机导入与 `hand_r_socket` 挂点测试**：待 Mac UE5 实机导入验证并记录至 `Reports/Verification.md`。
