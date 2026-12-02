# 折羽远征：失风之塔

UE5 单人三维羽毛球动作原型，Graybox V0.1 源码。两场单打共用一块球场。击败普通对手后选择祝福，再挑战塔守。

## 在 Mac 上启动

使用一台能运行 UE5 的 Mac。工程默认关联 UE 5.6，使用已安装的匹配 Xcode 和 macOS SDK。Epic 为 UE 5.6 列出的下限是 macOS 14.0、Xcode 15.2 和 16 GB 内存。先用下面的命令检查本机安装。[Epic 兼容性表](https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine?application_version=5.6)

在本文件所在的目录执行以下命令。如果 UE 5.6 位于 `/Users/Shared/Epic Games/UE_5.6`，可省略第一行。

```bash
export UE_ROOT="/path/to/UE_5.6"
bash Scripts/build-mac.sh doctor
bash Scripts/build-mac.sh play
```

`play` 编译编辑器目标，保存 `Content/Maps/Graybox.umap` 与 `Content/Graybox` 下的表现蓝图，然后以独立游戏窗口打开灰盒球场。用 `editor` 可生成相同资产并打开编辑器。已有的地图与蓝图会保留。

```bash
bash Scripts/build-mac.sh package
bash Scripts/build-mac.sh smoke
```

`package` 将 `FoldedFeather.app` 输出到 `BuildOutput/Mac` 下的本轮目录。打包成功后在 Finder 中双击该应用。安装 Python 3.8 或更新版本的 Mac 可以用 `smoke` 无渲染运行最近一次成功打包的应用。也可传入 `bash Scripts/build-mac.sh smoke /path/to/FoldedFeather.app` 检验指定应用。每次运行记录独立日志，默认 120 秒超时，可通过 `FEATHER_SMOKE_TIMEOUT` 调整。日志位于 `Saved/FeatherBuild`。

## 操作

| 操作 | 默认键位 |
| --- | --- |
| 移动 | WASD |
| 瞄准 | 鼠标指向对面半场。球种有各自的默认落点 |
| 发球 / 击球 | 鼠标左键 |
| 精准反击 | 鼠标右键，绿色提示出现时按下 |
| 冲刺救球 | Space，WASD 指定跨步方向 |
| 高远球 / 杀球 / 吊球 / 平抽 / 网前球 | 1 / 2 / 3 / 4 / 5 |
| 奥义「破风」 | Q，60 AP，实际触球时扣除 |
| 落点辅助 / 难度 | T / K |
| 暂停 / 重开 | Esc / R，暂停或结算后可重开 |
| 祝福 | 鼠标点击或 1 / 2 / 3 |

Mac 触控板需要启用辅助点按才能发出鼠标右键。键位通过 `Config/DefaultInput.ini` 的动作和轴映射调整。HUD 当前显示英文和默认键位。

- 蓝色地标是瞄准点。来球预测为黄色地标，预测出界时为橙红色。
- 高远球争取回位时间，杀球在高位触球时压缩对方反应时间，吊球和网前球调动站位，平抽球适合快速交换。
- 移动到球附近，留意白色来球标记变蓝。精准反击需要在绿色窗口内够到球。勉强够到、按早或按晚都可能变成被动挑球。
- 失衡与疲劳会降低跑位或回球质量。冲刺扩大一段时间的触球范围，同时消耗体能。每分由球合法落地或回球犯规决定。
- 每场先得 7 分。首场告捷后选风、雷、镜之一。Boss 战任一方首次到 4 分后，下一分开始时塔守转入第二阶段。

## 源码验证

```bash
bash Scripts/test-core.sh
FEATHER_SANITIZE=1 bash Scripts/test-core.sh
python3 Tests/SmokeAppTests.py
```

独立测试与 UE 客户端编译同一份 C++ 物理、判定和 AI 源码，并读取同一份 `Content/Rules/Graybox.ini`。

| 资料 | 路径 |
| --- | --- |
| 架构与接口 | [Architecture.md](Docs/Architecture.md) |
| 后续美术接入 | [ArtIntegration.md](Docs/ArtIntegration.md) |
| Gemini 任务认领 | [GeminiTasks.md](Docs/GeminiTasks.md) |
| 仓库、额度与接续 | [Maintenance.md](Docs/Maintenance.md) |
| 实际测试、阻塞和已知缺陷 | [Verification.md](Reports/Verification.md) |
