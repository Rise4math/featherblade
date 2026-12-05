# 《折羽远征：失风之塔》原创循环配乐与结算音乐（Issue #8）

本目录提供原创、零依赖的 **48 kHz 16-bit Stereo PCM WAV** 配乐可编辑源工程、分轨与三遍循环试听轨渲染脚本、以及独立校验工具。

## 渲染、生成基准与独立校验（三项分离）

```bash
# 1. 仅渲染 5 条主轨 + 3 条三遍循环试听轨 + 12 条分轨（不覆盖校验基准）
python3 ue5-graybox/Audio/BGM/render_bgm.py --render --stems --audition-3x

# 2. 独立校验 Exports/ 与 bgm_verification.json（--strict-sha 校验同平台精确 SHA-256）
python3 ue5-graybox/Audio/BGM/render_bgm.py --verify --strict-sha

# 3. 仅在有意修改编曲后更新基准校验表
python3 ue5-graybox/Audio/BGM/render_bgm.py --write-baseline --stems --audition-3x
```

- **确定性说明**：已修复 Python `hash()` 进程随机化缺陷，改用 `SHA-256(track_id)` 派生固定随机种子，并在 macOS arm64 上通过不同 `PYTHONHASHSEED`（`11` / `999`）独立进程验证全部 20 个 WAV 的 SHA-256 完全一致；不同操作系统 libm 浮点实现可能存在 1-ULP 量化差异，跨平台以实测与同机跨进程一致性为准。

GitHub Actions 的 `graybox-audio-wavs` 产物按 `BGM/` 和 `SFX/` 存放试听 WAV。配乐分轨位于 `BGM/Stems/`，三遍循环试听轨位于 `BGM/Audition/`。

## 曲目、分轨与三遍试听轨清单

| 曲目 | 触发时机 | BPM / 拍号 / 调式 | 循环进出点 | 阶段过渡拍点 | 分轨与试听产物 |
| --- | --- | --- | --- | --- | --- |
| `BGM_Normal_Match_Loop.wav` | `Phase::Serve/Rally` (`!bBoss`) | 124 BPM · 4/4 · D Dorian | `0` → `743,226` (`15.4839 s`) | 每 4 拍 | `Audition/*_3xLoop.wav` (`46.45 s`) + `Stems/*_{pad,bass,arp,perc}.wav` |
| `BGM_Boss_Phase1_Loop.wav` | `bBoss && !bBossPhase2` | 132 BPM · 4/4 · E Phrygian | `0` → `698,182` (`14.5455 s`) | 每 2 拍 | `Audition/*_3xLoop.wav` (`43.64 s`) + `Stems/*_{pad,bass,arp,perc}.wav` |
| `BGM_Boss_Phase2_Loop.wav` | `OnFeatherCue(BossPhase)` | 144 BPM · 4/4 · E Harmonic Minor | `0` → `640,000` (`13.3333 s`) | 每 1 拍 | `Audition/*_3xLoop.wav` (`40.00 s`) + `Stems/*_{pad,bass,arp,perc}.wav` |
| `BGM_Stinger_Victory.wav` | `OnFeatherCue(MatchEnd)` 且 `Event.Phase == Won` | 124 BPM · 4/4 · D Major | 非循环 (`4.5210 s`) | 立即触发 | 主轨 |
| `BGM_Stinger_Defeat.wav` | `OnFeatherCue(MatchEnd)` 且 `Event.Phase == Lost` | 108 BPM · 4/4 · D Minor | 非循环 (`5.0944 s`) | 立即触发 | 主轨 |

赢得第一场后，`MatchEnd` 对应 `Event.Phase == Blessing`。

## 数值检测 vs. 人工听感验收（严格区分）

- [x] **自动化数值检测**：全部 3 条循环主轨与 12 条分轨通过首尾接缝步进检测（最大跳变 `0.0000–0.0318`，远低于内部最大步进 `0.3587–0.4353`）及峰值余量校验（主轨峰值 `-2.0 dBFS`，RMS `-19.4` 至 `-16.9 dBFS`）。
- [ ] **人工主观三遍连续试听验收**：待维护者播放 `Audition/*_3xLoop.wav` 实际确认听感与过渡自然度。
- [ ] **UE5 实机导入与混音验收**：待在 Mac UE5 实机测试 `BossPhase` 与 `MatchEnd` 切换及与击球音效的混音平衡。
