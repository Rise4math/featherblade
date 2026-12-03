# 《折羽远征：失风之塔》击球、跨步救球与反击动作组（Issue #6）

本目录交付基于 Issue #4 共享 17 骨骼接口（`SKEL_FeatherHumanoid`）的最小 8 动作组生成工程与严格校验基准，输出 **30 fps、原地（In-Place）glTF 2.0 骨骼动画**（UE 5.6 Interchange 原生可导入为 `UAnimSequence`）。所有触球判定与世界位移均由 C++ `feather::Match` 决定，动画严格按表现事件触发。

## 最小动作组、事件绑定与触拍帧表

| 动作文件 | 时长 / 帧数 (30 fps) | 循环 | 触拍帧 | 根位移策略 | 蓝图事件接入 (`BP_PlayerView` / `BP_OpponentView`) |
| --- | --- | --- | --- | --- | --- |
| `Anim_Idle.gltf` | `1.20 s` / 36 帧 | 是 | — | 原地（In-Place） | `OnAthleteFrame(Velocity, Balance)`：`\|Velocity\| < 30 cm/s && Balance >= 35` |
| `Anim_Run.gltf` | `0.60 s` / 18 帧 | 是 | — | 原地（In-Place） | `OnAthleteFrame(Velocity, Balance)`：`\|Velocity\| >= 30 cm/s`，播速按 `speed / 460 cm/s` 缩放 |
| `Anim_Swing.gltf` | `0.367 s` / 11 帧 | 否 | 第 `5` 帧 (`0.167 s`) | 原地（In-Place） | `OnFeatherCue(Windup)` 起手、`Hit`/`Serve` 切入触拍段 |
| `Anim_PerfectCounter.gltf` | `0.333 s` / 10 帧 | 否 | 第 `4` 帧 (`0.133 s`) | 原地（In-Place） | `OnFeatherCue(Perfect)`（紧凑爆发挥拍，对应 54 ms 精准窗口） |
| `Anim_RescueLift.gltf` | `0.400 s` / 12 帧 | 否 | 第 `6` 帧 (`0.200 s`) | 原地（In-Place） | `OnFeatherCue(Rescue)`（低重心下挑救球） |
| `Anim_DashRescue.gltf` | `0.367 s` / 11 帧 | 否 | 第 `5` 帧 (`0.167 s`) | 原地（In-Place） | `OnFeatherCue(Dash / DashRescue)`（前跨展臂，对齐 `dashDuration = 0.18 s`） |
| `Anim_SkillGaleBreak.gltf` | `0.433 s` / 13 帧 | 否 | 第 `6` 帧 (`0.200 s`) | 原地（In-Place） | `OnFeatherCue(Skill)`（高位跃起破风扣杀） |
| `Anim_Stagger.gltf` | `0.433 s` / 13 帧 | 否 | — | 原地（In-Place） | `OnAthleteFrame(Velocity, Balance)`：`Balance < 35` 触发短暂失衡后仰 |

## 生成与独立校验（三项分离）

```bash
# 1. 仅生成 8 条 glTF 2.0 骨骼动画到 Exports/（不修改校验基准）
python3 ue5-graybox/Art/Animations/build_animations.py --render

# 2. 独立校验 17 骨骼一致性、单位四元数、单调关键帧、原地根节点与 SHA-256
python3 ue5-graybox/Art/Animations/build_animations.py --verify --strict-sha

# 3. 仅在有意修改动作曲线后更新基准校验表
python3 ue5-graybox/Art/Animations/build_animations.py --write-baseline
```

## UE5 导入与蒙太奇接入说明

1. 先按 Issue #4 导入 `SK_Player.gltf` 生成共享 `SKEL_FeatherHumanoid`。
2. 将 `Exports/Anim_*.gltf` 拖入 `Content/Art/Animations/`，导入时勾选 **Import Animations** 并指定目标骨架 `SKEL_FeatherHumanoid`。
3. 在 `ABP_FeatherFighter` 中以 `OnAthleteFrame` 的 `Velocity` / `Balance` 驱动 `Idle ↔ Run ↔ Stagger` 状态机；在 `DefaultSlot` 上通过 `OnFeatherCue(Event)` 播放对应动作蒙太奇（不启用 Root Motion，由 `AFeatherFighterView::Present` 同步 C++ 位移）。

## 素材来源与验收状态（如实记录）

- **素材来源**：100% 原创程序化关键帧动画，无第三方版权动作捕捉数据。
- [x] 已在 Linux 沙盒通过三个独立进程（`PYTHONHASHSEED=11 / 999 / 777`）实跑生成全部 8 条 30 fps glTF 2.0 动画，完成单位四元数、原地根节点、单调时间戳与严格 SHA-256 校验（见 `animations_verification.json`）。
- [ ] **UE5 实机导入与挥拍可读性复测**：待 Mac UE5 环境导入 `UAnimSequence`、挂载 `RacketAnchor` 并结合实机对局核对触拍手感。
