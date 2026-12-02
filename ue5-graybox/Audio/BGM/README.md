# 《折羽远征：失风之塔》原创循环配乐与结算音乐（Issue #8）

本目录提供原创、零依赖、位精确可复现的 **48 kHz 16-bit Stereo PCM WAV** 配乐可编辑源工程、渲染脚本与三遍无缝循环接缝验证报告。

## 一键生成全部 5 条真实 48 kHz Stereo PCM WAV（位精确复现）

```bash
python3 ue5-graybox/Audio/BGM/render_bgm.py
```

脚本采用循环模回卷（wrap-around tail）渲染，将第 8 小节末尾的余韵无缝回卷至第 1 小节开头，确保任意连续循环在采样级零爆音，并自动执行连续三遍循环接缝检验。

## 曲目、循环点与阶段过渡规格

| 曲目文件 | 触发时机 | BPM / 拍号 | 调式 | 循环进出点（采样帧 / 时长） | 阶段过渡拍点 | 峰值 / RMS |
| --- | --- | --- | --- | --- | --- | --- |
| `BGM_Normal_Match_Loop.wav` | `Phase::Serve` / `Rally` (`!bBoss`) | 124 BPM · 4/4 | D Dorian | `0` → `743,226` (`15.4839 s`, 8 小节) | 每 4 拍（小节线） | `-2.0` / `-19.12 dBFS` |
| `BGM_Boss_Phase1_Loop.wav` | `bBoss && !bBossPhase2` | 132 BPM · 4/4 | E Phrygian | `0` → `698,182` (`14.5455 s`, 8 小节) | 每 2 拍 | `-2.0` / `-16.91 dBFS` |
| `BGM_Boss_Phase2_Loop.wav` | `OnFeatherCue(BossPhase)` | 144 BPM · 4/4 | E Harmonic Minor | `0` → `640,000` (`13.3333 s`, 8 小节) | 每 1 拍（250 ms 交叉淡变） | `-2.0` / `-19.42 dBFS` |
| `BGM_Stinger_Victory.wav` | `OnFeatherCue(MatchEnd)` (`Won`) | 124 BPM · 4/4 | D Major | 非循环 (`4.5210 s`) | 立即淡出 BGM 并触发 | `-2.0` / `-18.81 dBFS` |
| `BGM_Stinger_Defeat.wav` | `OnFeatherCue(MatchEnd)` (`Lost`) | 108 BPM · 4/4 | D Minor | 非循环 (`5.0944 s`) | 立即淡出 BGM 并触发 | `-2.0` / `-17.83 dBFS` |

## 混音空间与三遍循环接缝校验

- **为击球音效留出空间**：全部循环曲目 RMS 控制在 `-19.4` 至 `-16.9 dBFS` 之间（峰值 `-2.0 dBFS`），中高频段以点状拨弦为主，避免与 650–3600 Hz 羽毛球击球/反击瞬态冲突。
- **三遍无缝循环实测**（详见 `bgm_verification.json`）：
  - `BGM_Normal_Match_Loop.wav`：接缝最大跳变 `0.001118`（内部最大步进 `0.400005`）→ PASS
  - `BGM_Boss_Phase1_Loop.wav`：接缝最大跳变 `0.015636`（内部最大步进 `0.442230`）→ PASS
  - `BGM_Boss_Phase2_Loop.wav`：接缝最大跳变 `0.031945`（内部最大步进 `0.355617`）→ PASS

## 素材许可与验收状态

- **素材来源**：100% 原创编曲与程序化合成，无第三方版权采样。
- [x] 本机已生成全部 5 条真实 48 kHz Stereo PCM WAV 并通过三遍循环接缝与峰值校验（完整 SHA-256 见 `bgm_verification.json`）。
- [ ] **二进制 WAV 入库与 UE5 实机混音验收**：待本地仓库同步后执行渲染脚本提交 `.wav` 并在 Mac UE5 实机验证 `BossPhase` 与 `MatchEnd` 切换。
