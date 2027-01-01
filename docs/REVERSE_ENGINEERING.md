# BH2000 原始二进制逆向记录（Beachhead16.exe）

本文件只记录从 BH2000 实际引擎可执行文件 `beachhead/Beachhead16.exe`（PE32, 278,528 字节，
时间戳 2000-05-16，ImageBase 0x400000）与 `Beachhead.3D` 得到的数据，不用 BH2002 的范围猜测。
地址均为 VA。反汇编来自 MSVC `dumpbin /disasm`，保存在 `tools/beachhead16_disasm.txt`
（分析产物，不进入测试包）。

## 1. 对象组基址（ReadGroup）——已用于 `bh2_level.cpp`

反汇编位置：`0x425E0D..0x425F6E`。关卡读入命令名后在 `[ebp-0x40]` 临时字符串中比较：

| exe 中的字符串 | VA | 基址写入 `[ebp-0x48]` | 说明 |
|---|---:|---:|---|
| `Barge` | 0x441288 | 0x0B = 11 | 12 个驳船槽 11..22；23..34 为 BargeRamp 部件 |
| `Tank` | 0x441290 | 0x25 = 37 | 6 个主槽 37..42 |
| `Turret` | 0x441298 | 0x2B = 43 | 6 个炮塔槽 43..48 |
| `TMount` | 0x4412A0 | 0x31 = 49 | 6 个槽 49..54 |
| `TGun` | 0x4412A8 | 0x37 = 55 | 6 个槽 55..60 |
| `APC` | 0x4412B0 | 0x3D = 61 | 6 个槽 61..66 |
| `ARamp` | 0x4412B4 | 0x43 = 67 | 6 个坡道槽 67..72 |
| `Bomber` | 0x4412BC | 0x49 = 73 | 3 个槽 73..75 |
| `Jet` | 0x4412C4 | 0x4C = 76 | 12 个槽 76..87 |
| `Helicopter1` | 0x4412C8 | 0x58 = 88 | 6 个主体槽 88..93；94..105 为 Rotor/Prop 部件 |
| `Helicopter2` | 0x4412D4 | 0x6A = 106 | 3 个主体槽 106..108；109..117 为部件 |
| `C130` | 0x4412E0 | 0xCF = 207 | 1 个槽 207；208..等为 Prop/Parachute 部件 |

`ObjectInc` 的比较就在 `0x425F75`，命中后执行 `mov eax,[ebp-0x48]; add eax,1; mov [ebp-0x48],eax`。
因此每个 `ObjectInc` 表示前一槽位 +1。

补充事实：

- 61 个 BH2000 关卡实际只会写 8 个名称：`Barge/Tank/APC/Bomber/Jet/Helicopter1/Helicopter2/C130`。
  其它基址（Turret/TMount/TGun/ARamp）仍是原始引擎可见的槽位表，先保留。
- `Beachhead.3D` 的模型块顺序也吻合这些槽位：0 Sky、1..6 NewTerrain、7 MyBunker、
  8 Gun Mount、9 LeftGun、10 RightGun、11..22 Barge、23..34 BargeRamp、35 Tracers、36 Flash、
  37..60 M48 四组（6 个一组）、61..66 M113、67..72 Ramp、73..75 B52、76..87 F4、
  88..93 Cobra(+94..105 rotor/prop)、106..108 CH53(+109..117)、118..138 Shadow、139+ 其它效果。
- `bh2_level.cpp` 的 `ReadGroup` 已改为上表基址。旧的 `C130 -> 210` BH2002 分支与 BH2000
  同名，之前遮蔽了 BH2000 条目；已移除该分支，使 C130 落到 207。
- 这里的“count”用于 `ParseLevelFile` 的 `ObjectInc` 越界检查，容量由对象槽段的下一组边界
  或关卡中实际出现的最大条目数确定：Barge 12、Tank 6、APC 6、Bomber 3、Jet 12、
  Helicopter1 6、Helicopter2 3、C130 1。注意关卡实际最多使用 3 个 APC，但 APC 槽段留到 6 个。
- **尚未迁移**：`VehicleManager/WeaponsManager/FrameManager` 等仍按 BH2002 的硬编码区间工作
  （例如 Tank 37..48 而 BH2000 只有 37..42；APC 73..84 而 BH2000 是 61..66），
  所以现在只修正了关卡命令编码，不代表这些单位已按原版流程运动/攻击。

## 2. SoundSetup 原始表（已确认，尚未接入）

反汇编函数：`0x42A1E0..0x42C34F`。函数开头先在 `0x46EEA0` 写 WAVEFORMATEX
（11025Hz, mono, 8-bit），在 `0x46EEC0` 写另一个 WAVEFORMATEX（22050Hz, mono, 8-bit）；
随后循环初始化 `0x46F900` 起 62 个 20 字节 DSBUFFERDESC（索引 0..61）。
声音缓冲指针数组位于 `0x458360 + 4*n`。每段先设置对应描述符的 `dwBufferBytes`，再加载 WAV
文件、锁定该 DirectSound 缓冲并拷入 PCM。

从描述符字节数（文件长度 - WAV 头 44/45）与后续文件加载顺序可还原出 **61 个实际声槽（0..60）**：

| 索引 | 文件 | 声道/重复槽 | 描述符 PCM 字节 |
|---:|---|---|---:|
| 0 | Radio.wav | 1 | 161792 |
| 1 | Bombfall.wav | 1 | 53312 |
| 2 | Prize.wav | 1 | 17792 |
| 3 | Metalbig.wav | 1 | 7520 |
| 4 | Metallong.wav | 1 | 16228 |
| 5 | Metalshort.wav | 1 | 4886 |
| 6..10 | Ricocht1.wav..Ricocht5.wav | 各 1 | 13664 / 4492 / 8192 / 6272 / 3688 |
| 11..15 | Soldead1.wav..Soldead5.wav | 各 1 | 16926 / 14652 / 11316 / 10642 / 5868 |
| 16 | ExBig.wav | 1 | 42624 |
| 17..18 | Pistol.wav | 2 个混音缓冲 | 8096 |
| 19..20 | CanonClose.wav | 2 | 30080 |
| 21..22 | CanonFar.wav | 2 | 31168 |
| 23..24 | Missile.wav | 2 | 35648 |
| 25..28 | Rifle.wav | 4 | 13888 |
| 29..32 | ExClose.wav | 4 | 42048 |
| 33..36 | ExFar.wav | 4 | 39296 |
| 37..42 | ExMuffle.wav | 6 | 17536 |
| 43..52 | AntiAir.wav | 10 | 10864 |
| 53..54 | ExHit.wav | 2 | 20168 |
| 55 | C130.wav | 1 | 161328 |
| 56 | Jet.wav | 1 | 137788 |
| 57 | HeliAttack.wav | 1 | 58068 |
| 58 | HeliTransport.wav | 1 | 45440 |
| 59 | Tank.wav | 1 | 59170 |
| 60 | B52.wav | 1 | 20889 |

原始 exe 中的 33 个 WAV 名与字符串地址：

- `Radio.wav` 0x4418D0、`Bombfall.wav` 0x4418E0、`Prize.wav` 0x4418F4、`Metalbig.wav` 0x441904、
  `Metallong.wav` 0x441918、`Metalshort.wav` 0x44192C、`Ricocht1..5.wav` 0x441940..0x441990、
  `Soldead1..5.wav` 0x4419A4..0x4419F4、`ExBig.wav` 0x441A08、`Pistol.wav` 0x441A18、
  `CanonClose.wav` 0x441A28、`CanonFar.wav` 0x441A3C、`Missile.wav` 0x441A50、`Rifle.wav` 0x441A60、
  `ExClose.wav` 0x441A70、`ExFar.wav` 0x441A80、`ExMuffle.wav` 0x441A90、`AntiAir.wav` 0x441AA4、
  `ExHit.wav` 0x441AB4、`C130.wav` 0x441AC4、`Jet.wav` 0x441AD4、`HeliAttack.wav` 0x441AE0、
  `HeliTransport.wav` 0x441AF4、`Tank.wav` 0x441B0C、`B52.wav` 0x441B1C。

与现在 `Bh2Engine::SoundSetup` 的 BH2002 表不同：BH2000 有 Radio/Bombfall/Metallong/Ricocht5、
AntiAir/B52 等，且没有 `MachineGun/Truck/Bomber/Cobra/CH53/CannonClose/CannonFar` 这些文件名。
因此不能直接把 BH2002 的 68 个声槽和 `SoundManager` 调用号当 BH2000；下一步需做
“BH2000 声槽号 ↔ BH2000 触发调用”的对应，而不是简单改文件名。

## 3. PolyType 解析器证据（已用于 `bh2_engine_bh2000.cpp`）

`0x4279D5..0x427D05` 依次把每个 PolyType 名称与 BH2002 内部渲染类别描述符比较/赋值：
如 `SmoothZ`、`Textured8*`、`TRHLight16Z`、`Reflect8Z`、`Sort*`、`BoundingVol` 等。
后面的 `Polygon` 格式串（0x44149C..0x4414FC）显示实际字段：
`%f%f%f%f%f`、`%f%f%f%d`、`%f%f%f%d%d`、`%f%f%f%f%f%f`、`%f%f%f%f%f%f%d%d`、`%f%f%f`，
与当前 `Beachhead.3D` 中实际出现的 13 种布局一致（5 字段纹理、4 字段 SmoothZ、6 字段
Reflect8Z、8 字段 TRHLight16Z、3 字段 BoundingVol）。这是新增读取器按数据类型分别解析的依据。

## 4. Visible / Delay / Revive 原始语义（2026-12-26 夜新增，已修预览）

重要纠正：此前把 `Delay 200/700/800` 当毫秒，并在 2 秒内自动放出所有参与单位，这是错误的。

### 4.1 ReadLevel 的存储

- `ReadLevel` 起点 `0x425CBB..`：先将 0..0x12B 号 `Extra` 清 0。
- `Object` 数组基址 `0x44ED60`，步长 `0x80`。
- `Extra` 数组基址 `0x4606B8`，步长 `0xC4`。
- 字符串 `Visible`（0x4412F4）处理在 `0x425F96..0x425FD4`：直接把输入写入
  `Object[num].Visible`（`0x44ED60 + num*0x80`）。
- 字符串 `Revive`（0x441358）处理在 `0x4261E3..0x42621F`：直接把输入存入
  `Extra[num] + 0`（`0x4606B8 + num*0xC4`）。
- 字符串 `Delay`（0x441364）处理在 `0x42621F..0x426279`：存入 `Extra+4`，并立即复制到
  `Extra+8`（`0x4606C0 + num*0xC4`）。**BH2000 的 Delay 处理没有把 Object.Visible 清零**。
- `Time` 存到 `0x45D7D0`；`Aggression` 四项分别加到 0x441060.. 的四个参数上（初始 0，每次
  `add 0x140/0x1F4/0x28/0x32`，见 0x4261A4..0x4261DD）。

### 4.2 原版倒计时/显隐函数（`0x405D14..0x406804`）

这个函数按以下区段循环，每个槽检查 `Extra[num].Revive > 0` 且 `Object[num].Visible == 0`，
然后把 `Extra[num].DelayCountdown(Extra+8)` 自减 1，`<=0` 时：

1. `Extra[num].Revive = 0`
2. `Object[num].Visible = 1`
3. 设置同组的附属槽可见（如 Barge 的 `Object[num+12]`）。

已从反汇编提取的循环区段：

| 循环（含两端） | 号段语义 |
|---|---|
| 11..16 | Barge 第1批；spawn 同时 `Object[num+12]` 可见（23..28 BargeRamp） |
| 17..22 | Barge 第2批；spawn 同时 `Object[num+12]` 可见（29..34 BargeRamp） |
| 37..42 | Tank 主体（与 43..48 Turret / 49..54 TMount / 55..60 TGun 的组相连） |
| 61..63 | APC 前3槽（实际会涉及 61..72 的 ARamp 组） |
| 73..75 | Bomber |
| 76..87 | Jet |
| 88..93 | Helicopter1 |
| 106..108 | Helicopter2 |
| 207..211 | C130/Prop 组 |

因此 `Delay` 只对 `Visible=0 && Revive!=0` 的条目是自动出现倒计时，单位是 **tick**
（`Bh2Engine::Frame` 以约0.029s一次调用，原有 `Extra.Delay` 每 FrameManager 调一次自减）。
`Visible=1` 的条目即使写了 `Delay` 也仍然初始可见（Delay 被忽略），`Visible=0 && Revive=0` 的
条目不由此自动倒计时逻辑生成（保留/后续逻辑使用）。

### 4.3 Level_00 实际拆解（与旧交接“Visible=1 共23个”吻合）

- 初始可见：Barge 11..22 =12；Tank 37..39=3；APC 61..63=3；Jet 79,80=2；
  Helicopter1 92,93=2；C130 207=1 → **23 个**。
- `Visible=0 && Revive=1` 自动延迟：Helicopter1 88..90（Delay300×3）→tick300；
  Jet 76..78（Delay600×3）→tick600；Bomber 73..74（Delay800×2）→tick800；
  Helicopter2 106..107（Delay1000×2）→tick1000。合计 **10 个**。
- `Visible=0 && Revive=0` 保留槽：Bomber 75(Delay300)、Helicopter1 91(Delay600)、
  Helicopter2 108(Delay2000)、Jet 81..87(Delay0几项) 不由此自动出现。总共 **33** 个由本机制参与。

该语义已在 `bh2_engine_bh2000_play.cpp::InitBh2000PreviewGame/UpdateBh2000PreviewGame` 与
`tools/bh2_engine_bh2000_render_regression.cpp` 中实现/断言（tick300/600/800/1000 精确检查）。
其余位置、航线、攻击、HP/分数仍非原版，需要继续逆向。

## 5. 原版运行时结构体字段（下一阶段迁移 VehicleManager 的定位锚点）

Object 数组基址 `0x44ED60`，步长 `0x80`。由 Read3D/变换函数写入点确认：

| Object 相对偏移 | VA | 字段 |
|---:|---:|---|
| +0x00 | 0x44ED60 | `Visible` |
| +0x38..+0x40 | 0x44ED98..A0 | `Mat10..Mat12`（已合成/世界平移） |
| +0x44..+0x4C | 0x44EDA4..AC | `RotateX/Y/Z` |
| +0x5C..+0x64 | 0x44EDBC..C4 | `TranslateX/Y/Z` |

（其余矩阵/父子/增量字段也在 0x44ED60..0x44EDDF 的 128 字节记录内，后续由
0x4280F5 的 ResetObjectRecord 及变换函数继续补齐。）

Extra 大记录基址其实是 `0x460600`，步长 `0xC4`（ReadLevel 的 Revive/Delay 地址是
`+0xB8`/`+0xBC`/`+0xC0`）：

| Extra 相对偏移 | VA | 字段 |
|---:|---:|---|
| +0x00 | 0x460600 | `Mode`（原版 VehicleManager 按它做状态机 switch，如 0..3） |
| +0xB0 | 0x4606B0 | 原版 0x405D14 段在部分组会置为 2/0xC 的状态字段（待继续对照） |
| +0xBC | 0x4606BC | `Delay` 初始值（ReadLevel 写入） |
| +0xC0 | 0x4606C0 | `DelayCountdown`（每帧 tick 递减，归零隐藏→可见） |
| +0xB4 | 0x4606B4 | 被 0x40A348/0x40A651/0x40A960 等逻辑使用的字段（待映射） |
| +0xB8 | 0x4606B8 | `Revive` / spawn-armed 标志（归零 spawn 时被清0） |

`0x406805` 起的新函数循环 `11..22`（全部 Barge），只处理 `Object.Visible==1`，读取
`Extra[num].Mode(0x460600)` 并 `switch 0..3`；这基本可以确定是原版 Barge 状态机
VehicleManager 的开头。后续应从这里逐状态还原：

- state 0/1/2/3 的进入条件、速度/朝向/位置更新；
- `Extra+0x58`(0x460658?) 向量与 Object 的 Rotate/Mat 的对应；
- 何时到岸、何时卸载步兵、何时算逃逸/失败；
- 再找同类循环（Tank 37..42/APC61..63/飞机等）的独立状态机。

`0x405D14..0x406804` 的 spawn 伴随可见组（供 VehicleManager/渲染对子槽）：

| 主体槽 | 连带 Visible 的槽 |
|---|---|
| Barge 11..16 | `num+12` = 23..28（BargeRamp） |
| Barge 17..22 | `num+12` = 29..34（BargeRamp） |
| Tank 37..42 | `num+6`（Turret 43..48）、`num+12`（TMount 49..54）、`num+18`（TGun 55..60） |
| APC 61..63 | `num+6`（ARamp 67..69）；其它 ARamp 关联待对照完整块 |
| Jet 76..87 | 仅主体自身可见（本块没有额外子槽） |
| Bomber 73..75 | 需继续看 0x406298 段的按型号分支（部分槽单独处理） |
| Heli1 88..93 | `num+6`（Rotor 94..99）、`num+12`（Prop 100..105） |
| Heli2 106..108 | `num+3`（Ramp 109..111）、`num+6`（Rotor 112..114）、`num+9`（Prop 115..117），另有尾部判断 |
| C130 207..211 | 见 0x4067.. 段（Prop 等） |

这解释了为什么之前只画主体看起来不完整：原版在生成/显示主体时还会设置这些关联槽可见。
下一步要按上表恢复子件并处理 Link/父子矩阵，然后再迁移各状态机；目前预览还没有实现这些伴随槽。

### 5.1 Barge 状态机已开始解码（`0x406805`，循环 11..22）

`Extra[num].Mode` 通过跳转表 `0x415E3A`（0..3）分派：

| Mode | 代码地址 | 已确认的行为 |
|---:|---:|---|
| 0 | 0x40686D | 跳到循环末尾（空闲，给其它逻辑用） |
| 1 | 0x406872 | 若 `Object.TranslateZ > Extra+0xA0` 则 `TranslateZ += Extra+0x14`，否则 `Mode=2` |
| 2 | 0x4068D5 | `Extra+0x14 -= 1.25f`（常量0x4400FC）；若 `<=0` 则 `Mode=3, Extra+0xA0=2.0f`，否则 `TranslateZ += Extra+0x14` |
| 3 | 0x406969 | 更新 `Object[num+12].RotateX -= Extra+0xA0`；`Extra+0xA0 += -1.525f`（常量0x4400DC）；`RotateX<130.0` 时置 `RotateX=-80.0` 且 `Mode=4` |
| 4.. | 0x4069FC | 此 Barge 循环跳过（后续其它状态函数/段处理） |

相关 float 常量：`0x4400FC=1.25`、`0x4400DC=-1.525`、`0x4400A0?`；
`0x440138` 处 double=130.0。Barge 循环结束在 `0x406A01`，下面紧接 Tank 37..42 的
13 个状态（jump table `0x415E4A`），随后才会进入 APC/飞机状态机。由此可确定主
VehicleManager 是连续函数区域，后续应按状态逐块迁，不能用自定速度表替代。

### 5.2 原版 Barge 初始化（`0x404D5F..0x404F16`）

这是本轮新找到的真实初始条件，足以替换预览里自定的 Barge 速度/位置：

- 对 11..22 每个槽：`Object.RotateY = 180.0°`（`0x43340000`）；
- `Object.TranslateZ = (rand() >> 3) - 89128.96`（常量 float 0x4400E8；原始地址
  0x404DC9..0x404DE3）；
- `Extra+0xA0 = (rand() >> 5) - 1.41`（0x4400EC；0x404DE9..0x404E06）；
- `Extra+0x14 = 30.0`（0x41F00000；0x404E0C..0x404E1B）；
- 候选 `x = (rand() >> 1) - 30.0`（0x4400F0）；遍历其它 11..22 槽，如果
  `fabs(TranslateX - candidate) < 2240.0`（0x4400F4）则重抽；最多重试1000次；
  找到合法位置后写 `Object.TranslateX = candidate`；
- 最后循环 11..16 的可见 Barge，向全局 `0x458464` 加常量 0x4400F8（0.0f）和
  `Extra.Revive*8` 等调度值；17..22 在另一段继续初始化。
- 后续循环中还会设置各组的 `Extra+0x1C`、`Extra+0x14`、`Extra+0x18`、`Extra+0xA8`、
  `Extra+0xB0`、`Extra.Mode=1`，例如 Tank 的初始模式清零、APC/飞机组的初速/追踪字段。

关键结论：原版 Barge 初始 z 约 **-85000..-89129**，x **0..16383**，初速 **30 units/tick**；
预览目前用 z=-6000、x=-2500..2500、45 units/s 只是可玩的近似，坐标与镜头尺度完全不同。
要实现原版 Barge 航线还必须同时迁移原版相机/世界坐标系和所有组在 `0x404D5F..0x4058xx`
的初始化（不仅仅是 Barge 段）。
