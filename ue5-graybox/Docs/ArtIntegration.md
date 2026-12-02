# 灰盒美术接入

首次运行 `bash Scripts/build-mac.sh prepare` 会在 UE 中生成 `Content/Graybox` 的蓝图和 `Content/Maps/Graybox.umap`。在编辑器中打开这些资产即可替换内置几何体。生成命令发现已有资产时会复用它们。

| 蓝图 | 供美术替换的接口 |
| --- | --- |
| `BP_PlayerView`、`BP_OpponentView` | 在 `Rig` 指定 Skeletal Mesh 和 Anim Blueprint。关闭 `Use Primitive Body` 隐藏灰盒人体。角色原点放在脚底，前向使用本地 +X |
| 角色蓝图的 `RacketAnchor` | 默认绑定 Rig 的 `hand_r_socket`。可在类默认值改名，并在挂点下接入球拍 Primitive 或 Skeletal Mesh。自定义球拍时关闭 `Use Primitive Racket` |
| `BP_ShuttleView` | 可替换 `Cork` 和 `Skirt` Mesh 或其材质槽。Actor 原点是仿真中心，局部 +Z 朝向飞行方向 |
| `BP_Court` | 可关闭 `Use Primitive Court` 后把地板、球网和边线组装到同一原点。保留预测与瞄准标记组件，按 `Graybox.ini` 对齐球场尺寸 |
| `BP_GrayboxMatch` | 从类默认值指定球员、羽毛球、球场表现类。地图设置中的已放置球场优先使用 |

球员占位模型、球拍、羽毛球和球场使用引擎内置基础形体。默认形体以 Mesh Element 0 为材质槽，球员身体和落点标记使用 `Color` 向量参数着色。替换模型可通过该槽接入新材质。角色颜色、挥拍、转向和网带擦碰表现可以分别制作。替换 Skeletal Mesh 时保持蓝图脚底原点和手部 Socket 对齐。

## 蓝图读口

- `OnAthleteFrame(Velocity, Balance)` 可驱动跑步混合树、制动和失衡姿态。世界速度单位为厘米每秒。塔守的角色朝向本地 +X，实例放置时整体转 180 度面对玩家。
- 角色和羽毛球的 `OnFeatherCue(Event)` 可触发蒙太奇、音效与 Niagara。事件提供 `Cue`、`Shot`、`bPlayer`、世界 `Contact` 和世界 `Velocity`。触球事件数据取自击球当步。`Tape` 提供擦网瞬间的球心和减速后的速度。`Windup` 和 `Dash` 提供球员位置与速度。
- `Event.Phase` 是触发事件的仿真步结束时的比赛阶段。`MatchEnd` 可按 `Blessing`、`Won` 或 `Lost` 切换配乐。`Point` 携带计分时的球心与速度，并通过 `Event.bLanded` 标识触地。界内和界外落地都可触发落地音效。
- `GetFeatherFrame()` 提供比分、体能、重心、AP、预测落点、当前球种和阶段。新的 HUD 可按这些字段表现。
- `Windup`、`Hit`、`Perfect`、`Rescue`、`DashRescue`、`Skill`、`Tape`、`Point`、`BossPhase` 可用作第一轮美术交接事件。`Perfect` 与 `Skill` 可以各有独立出拍和球迹反馈。

## 分工交接

GPT 可负责将已选资产装入蓝图、接事件、核对坐标和执行回归。Gemini 可负责提供基于本页比例和挂点规格的角色、球拍、网带、UI 和特效素材。交付网格的模型坐标、尺度、材质槽和支持的动画事件随素材标注。资产接入后用原场地图复测相同的触球、落点和计分场景。
