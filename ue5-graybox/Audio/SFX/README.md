# 《折羽远征：失风之塔》击球、救球与战斗反馈音效（Issue #7）

本目录提供原创、零依赖的 **48 kHz 16-bit PCM WAV** 音效可编辑源工程、独立渲染/基准/校验脚本与对齐真实 C++ 源码的 UE5 事件映射表。

## 渲染、生成基准与独立校验（三项分离）

```bash
# 1. 仅渲染全部 19 个 WAV 到 Exports/（不覆盖校验基准）
python3 ue5-graybox/Audio/SFX/render_sfx.py --render

# 2. 独立校验 Exports/ 与 sfx_verification.json（--strict-sha 校验同平台精确 SHA-256）
python3 ue5-graybox/Audio/SFX/render_sfx.py --verify --strict-sha

# 3. 仅在有意修改音效参数后更新基准校验表
python3 ue5-graybox/Audio/SFX/render_sfx.py --write-baseline
```

- **可复现性说明**：已在 macOS arm64 上通过两个不同 `PYTHONHASHSEED`（`11` 与 `999`）的独立 Python 进程交叉验证全部 19 个 WAV 的 SHA-256 完全一致；不同操作系统浮点数学库（libm）可能存在 1-ULP 量化差异，跨平台 CI 默认校验声学指标、结构字段及同机跨进程 SHA-256 一致性。

## 真实 UE5 事件与 C++ 接入映射

核对 `Source/Feather/Public/FeatherTypes.h`（`EFeatherCue`）与 `Source/Feather/Private/FeatherMatchMode.cpp`：

| 音效组（变体） | 声道 / 总线 | 推荐音量 / 音高 | 真实触发入口 |
| --- | --- | --- | --- |
| `SFX_Hit_01..03.wav` (×3) | Mono · `SFX_3D` | `0.90` / `0.97–1.03` | `OnFeatherCue`：`Cue == Hit \|\| Serve` 且 `Shot != Smash` |
| `SFX_Smash_01..02.wav` (×2) | Mono · `SFX_3D` | `1.00` / `0.98–1.02` | `OnFeatherCue`：`(Cue == Hit && Shot == Smash) \|\| Cue == Skill` |
| `SFX_Perfect_01..02.wav` (×2) | Mono · `SFX_Combat` | `1.00` / `0.99–1.01` | `OnFeatherCue`：`Cue == Perfect` |
| `SFX_Rescue_01..02.wav` (×2) | Mono · `SFX_3D` | `0.88` / `0.96–1.04` | `OnFeatherCue`：`Cue == Rescue \|\| DashRescue` |
| `SFX_Dash_01..02.wav` (×2) | Mono · `SFX_3D` | `0.80` / `0.95–1.05` | `OnFeatherCue`：`Cue == Dash` |
| `SFX_Tape_01..02.wav` (×2) | Mono · `SFX_3D` | `0.85` / `0.97–1.03` | `OnFeatherCue`：`Cue == Tape` |
| `SFX_Landing_01..02.wav` (×2) | Mono · `SFX_3D` | `0.78` / `0.95–1.05` | **落地专用（与得分 UI 分离）**：`Cue == Point` 且非触网失分（`Fault != Fault::Net`，当前蓝图侧可用 `Event.Contact.Z <= 10.0 cm` 区分地面触点与球网高度，或后续在 `FFeatherPresentationEvent` 暴露 `Fault`） |
| `SFX_Point_Win.wav` | Stereo · `SFX_UI` | `0.85` / `1.00` | **得分 UI**：`OnFeatherCue`：`Cue == Point && Event.bPlayer == true`（覆盖所有合法得分与对手犯规） |
| `SFX_Point_Lose.wav` | Stereo · `SFX_UI` | `0.82` / `1.00` | **失分 UI**：`OnFeatherCue`：`Cue == Point && Event.bPlayer == false` |
| `SFX_Blessing_Confirm.wav` | Stereo · `SFX_UI` | `0.88` / `1.00` | **非 `EFeatherCue`**：接入 `AFeatherMatchMode::Select()` 中 `Phase == Blessing && Game.choose(...) == true` 成功分支 |

## 素材许可与验收状态

- **素材来源**：100% 原创程序化合成，无第三方版权限制。
- [x] 本机（macOS arm64）已生成 19 个 48 kHz 16-bit PCM WAV（含 11.5 s 试听轨 `SFX_Preview_Reel.wav`），跨进程 SHA-256 与峰值/起尾数值校验通过。
- [ ] **人工主观听感与 UE5 实机混音验收**：待从 GitHub Actions 产物 `graybox-audio-wavs` 或本地渲染后试听，并在 Mac UE5 实机接入验证。
