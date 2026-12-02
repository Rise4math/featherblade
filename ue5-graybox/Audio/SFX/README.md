# 《折羽远征：失风之塔》击球、救球与战斗反馈音效（Issue #7）

本目录提供原创、零依赖、位精确可复现的 **48 kHz 16-bit PCM WAV** 音效可编辑源工程、合成/校验脚本与 UE5 Cue 映射表。

## 一键生成全部 19 个真实 48 kHz PCM WAV（位精确复现）

在仓库根目录执行（仅依赖 Python 3 标准库，无需外部包）：

```bash
python3 ue5-graybox/Audio/SFX/render_sfx.py
```

命令将在 `ue5-graybox/Audio/SFX/Exports/` 输出全部 18 个独立音效 WAV 与 1 条 11.5 s 连续试听轨 `SFX_Preview_Reel.wav`，并自动执行采样率（48 kHz）、位深（16-bit PCM）、峰值余量（`≤ -1.5 dBFS`，无削波）、DC 偏移与首尾零点校验。

## Cue 映射、声道与音量建议

| 事件 (`EFeatherCue`) | 文件（变体） | 声道 | 建议总线 | 相对音量 | 音高随机 | 实测峰值 / 时长 |
| --- | --- | --- | --- | --- | --- | --- |
| `Hit` / `Serve` | `SFX_Hit_01..03.wav` (×3) | Mono (3D) | `SFX_3D` | `0.90` | `0.97–1.03` | `-2.0 dBFS` / `0.22 s` |
| `Hit(Smash)` / `Skill` | `SFX_Smash_01..02.wav` (×2) | Mono (3D) | `SFX_3D` | `1.00` | `0.98–1.02` | `-1.5 dBFS` / `0.34 s` |
| `Perfect` | `SFX_Perfect_01..02.wav` (×2) | Mono (3D) | `SFX_Combat` | `1.00` | `0.99–1.01` | `-1.5 dBFS` / `0.46 s` |
| `Rescue` / `DashRescue` | `SFX_Rescue_01..02.wav` (×2) | Mono (3D) | `SFX_3D` | `0.88` | `0.96–1.04` | `-2.5 dBFS` / `0.28 s` |
| `Dash` | `SFX_Dash_01..02.wav` (×2) | Mono (3D) | `SFX_3D` | `0.80` | `0.95–1.05` | `-2.5 dBFS` / `0.26 s` |
| `Tape` | `SFX_Tape_01..02.wav` (×2) | Mono (3D) | `SFX_3D` | `0.85` | `0.97–1.03` | `-2.5 dBFS` / `0.24 s` |
| `Point(Ground)` | `SFX_Landing_01..02.wav` (×2) | Mono (3D) | `SFX_3D` | `0.78` | `0.95–1.05` | `-3.0 dBFS` / `0.18 s` |
| `Point(Player)` | `SFX_Point_Win.wav` | Stereo (2D) | `SFX_UI` | `0.85` | `1.00` | `-2.5 dBFS` / `0.55 s` |
| `Point(Opponent)` | `SFX_Point_Lose.wav` | Stereo (2D) | `SFX_UI` | `0.82` | `1.00` | `-3.0 dBFS` / `0.52 s` |
| 祝福确认 (`Choose`) | `SFX_Blessing_Confirm.wav` | Stereo (2D) | `SFX_UI` | `0.88` | `1.00` | `-2.0 dBFS` / `0.85 s` |

## UE5 接入方式

1. 运行 `python3 ue5-graybox/Audio/SFX/render_sfx.py` 生成 `Exports/*.wav`。
2. 将 `Exports/*.wav` 拖入 UE5 `Content/Audio/SFX/`，为每个多变体组建立 `SoundCue`（`Random` + `Modulator`）。
3. 在 `BP_PlayerView`、`BP_OpponentView` 与 `BP_ShuttleView` 的 `OnFeatherCue(Event)` 中按 `Event.Cue` 触发 `Play Sound at Location`（3D Mono）或 `Play Sound 2D`（UI Stereo）。

## 素材许可与验收状态

- **素材来源**：100% 原创程序化合成，无任何第三方采样或版权限制。
- [x] 本机已生成全部 19 个真实 48 kHz 16-bit PCM WAV 并通过无削波/起尾零点校验（完整 SHA-256 见 `sfx_verification.json`）。
- [ ] **二进制 WAV 入库与 UE5 实机混音验收**：因远端 GitHub MCP 仅支持文本写入，待本地仓库同步后执行渲染脚本提交 `.wav` 并在 Mac UE5 实机完成混音检查。
