# Dredgers 魔法少女模组：开发交接文档

## 1. 项目目标与当前状态

**目标**：给 Dredgers（GameMaker Studio 1.4 YYC 编译的原生 exe）加一套魔法少女职业树。内容包括新职业、新技能、新武器、美术、音效和中文文本。实现方式是代理 DLL 加 GML 运行时钩子，原版 exe 不改。

**已完成的模块**：
- **加载链**：用 `d3dx9_43.dll` 代理 DLL 把 data.win 重定向到模组版（加了新贴图）；用 MinHook 挂 GML 脚本。
- **职业树**：
  - 魔法少女（开局职业）。
  - 五个分支：奈叶、圆、焰、菲特、美树沙耶香（偏向近战的治愈/连斩分支）。
  - 魔女化 / 半魔女化（两者互斥）。
  - 进阶职业：究极圆、恶魔焰、救济的魔女、胡桃夹子的魔女、Exceed、Sonic、人鱼的魔女（沙耶香+魔女化）、圆环使者（沙耶香非魔女进阶）。
  - 每个职业还有一个"伴随职业"，提供第二排 3 个技能（kits）。
- **技能**：
  - 约 95 个主动、开关、被动技能，大多由 DLL 自己实现（`mgspells.cpp`、`kits.cpp`、`advanced.cpp`）。
  - 状态系统（`status.cpp`）：麻痹、时停、减速、侵蚀、诅咒、痛觉屏蔽（`painless`）等。
  - 使魔（`familiar.cpp`）：含深海乐团使魔（`Orchestra`）。
- **能量 / 污浊系统**（`magic.cpp`）：
  - 污浊槽、魔女形态、半魔女形态、永久魔女。
  - 能量上限受 CON、ENG、INT 影响。
- **专属武器**（`weapons.cpp`，物品 id 306–310）：
  - 旭日之心（法杖）、玫瑰之弓、时之盾、雷光战斧、西洋军刀（单手高速剑，随进阶演化为圆环圣剑 / 命运车轮剑）。
  - 雷光战斧有三形态：镰刀、双剑（轮流挥动）、斩舰刀。
  - 除盾牌与西洋军刀外都是双手武器。
  - 无法出售，遗失后会回到背包。
  - 伤害按 75% ENG + 25% INT 计算；战斧与西洋军刀另加 STR、DEX、SPD 各 15%。
- **UI**：
  - 职业树悬停时调用游戏原生的 `GenerateAbilityTooltip` 显示提示。
  - 改键页有 6 个按键，第 6 个是"武器形态"。
  - 自动施法序列。
  - Buff 栏。
- **其他系统**：
  - 程序生成的美术（Python）。
  - 程序合成的音效，带响度归一化。
  - 中文 / 德文文本。
- **自动测试框架**：游戏最小化运行，DLL 读取脚本逐行执行，跑完自动退出。

**最近一轮（2026-12-07）的改动**：

| 改动 | 实测情况 |
|---|---|
| 新增无尽闯关肉鸽模式 **「无尽尖塔 · 结界回廊」(Endless Spire)**（`spire.h`、`spire.cpp`、`spire_map.cpp`、`spire_arena.cpp`、`spire_relics.cpp`、`spire_events.cpp`）：融合杀戮尖塔 12–18 层浮动多分支 DAG 路线图 + 以撒式原位密闭房间波次清场；10 类节点（含 `28×18` 大房间团战、`30×18` 大精英双倍回报战、原版装备货架+旅商房、装备强化+原版 `GivePrefix` 前缀附魔+3 选 1 打造工坊、营火 4 选 1、16 奇遇事件、宝箱、原版/魔女幕底 Boss）；42 件可叠加遗物与 16 种精英词缀；6 大原版生态 + 魔女结界幕；主菜单入口（含 Ascension `Lv.0–10`）+ 1 层裂隙门双入口，独立 `spire_save` 存档与死亡局外结算 `spire_records.ini`（绝不动原版 `autosave`）；新增 4 套 7Soul 风格像素图（`1036..1039`，总计 90 贴图）与 9 个合成音效（总计 92 WAV）；设计文档见 `docs/设计_无尽尖塔模式.md` | 已完整构建并部署；`tests/spire_endless.txt`（840 帧）与 `tests/sayaka_oktavia.txt`（2148 帧）均零报错通过；日志确认 14 层 DAG 生成、独立 `spire_save` 保存、普通/3 波大房间/魔女 Boss 房间原位雕刻与清场、`Iron Charm x3` 属性生效（`GetDEF 3->9`）、9 种正向原版前缀扫描；9 张界面与房间截图（路线图/选卡/普通房/大房间/魔女房/商店/铁匠铺/营火/事件）均已目视检查确认无遮挡、无缺字且商店/铁匠铺仅显示真实装备。主菜单按钮手点、1 层裂隙门走近按 `E`、全 16 精英词缀与 42 遗物实战手感、旅商原版交易、9 个新音效听感、死亡删档结算与重启后继续无尽档待真人进游戏实测 |
| 新增近战向新角色 **美树沙耶香**（132）、**人鱼的魔女**（133）、**圆环使者**（134）及伴随职业（135–137），共 18 个新技能（380–397）、专属单手剑 **西洋军刀 / 圆环圣剑 / 命运车轮剑**（310）、新状态 `ST_PAINLESS`（痛觉屏蔽）、**深海乐团**使魔、沙耶香换装外观、12 套新贴图（950..1035）、10 个原创音效与中/德双语文本；`流水剑舞`（389）按 ENG+INT 动态转换 STR/DEF/SPD/CON 并延长全部近战武器范围（+6/+10）；`命运之轮`（383）穿墙；`终曲 狂想怒涛`（394）16 段轰击；上限升至 `CapsInit(138, 398)` 与物品 `311` | 已完整构建并部署；`tests/sayaka_oktavia.txt` 零报错通过，日志与截图确认 12 个主动技能、3 个开关（含 `STR/DEF/SPD/CON` 各 `+10` 及近战范围 `21->31`）、`383` 穿墙 6 段、`394` 16 段、深海乐团使魔、`ST_PAINLESS`、西洋军刀面板伤害（`en=0` 合并至 `phys`）与形态切换；手挥近战手感/实际音效听感/换装外显与商店不可出售待游戏内确认 |
| 修复专属武器附加攻击重复乘算 `MagicSpellPowerMul`/`Growth`（面板与实伤一致）；共鸣 304 动态显示实时属性伤害公式；补齐女神之弓/救济之弓独立描述与专属光箭/命中特效；修正 `2%%` 笔误与战斧描述 | 已部署；`final1.txt` 回归通过 |
| 修复旭日之心奥术弹消耗上限（在 `ExpendEnergy` 层限制不超过 10% 上限），并统一四把专属武器面板实时伤害格式（弓/战斧隐藏无效能量攻击行） | 已部署；玫瑰之弓与时之盾面板已截图确认，旭日之心实际奥术弹扣蓝需游戏内实测 |
| 修复雷光战斧双剑形态（Riot Zamber）动画与判定：主手改回单刃贴图、副手仅在反手挥砍时出现不再卡头顶，`reach` 15→22，副手斩击 2.5 格/贴脸必中 | 已部署；待游戏内实测手感 |
| 修复圆的玫瑰之弓（及女神/救济之弓）与雷光战斧因 `GetItemPhysicalDamage` 不含 ENG/INT 导致显示"属性过低不造成伤害"的 bug（挂钩 `GetItemPhysicalDamage` 合并 `GetItemEnergyDamage`） | 自动测试 `wpndmg` 日志实测 |
| 修复玫瑰之弓贯穿开关（347）：光之箭（306，`EnergyArrow` 137）设置 `Pierces=99`（穿敌不穿墙），并补齐 +50% 能量消耗 | 自动测试日志确认写入 `Pierces=99` |
| 调整污浊平衡：`GainPerEnergy` 0.5→0.25，`KillPurify` 1.5%→3.0% 并按被杀敌人最大生命与 Boss 缩放，每秒上限 4%→25% | 自动测试日志实测 |
| 修复 `Incantation_Arrows`（306 光之箭）因 `args[4]` 传命中计数而非实例 id 导致 `spell=0`、吃不到法强/共鸣/Exceed/玫瑰之弓加成的 bug（改为同时检查 `self` 实例） | 自动测试日志实测（306 伤害 `10 -> 11.50 / 12.65`） |
| 真实等级复测伤害类被动（共鸣 304、Exceed 337、第二排电系亲和 354 / 边缘 360） | 自动测试日志实测全部生效 |
| 魔女化 / 半魔女化二级效果复测（魔女 ×1.7、半魔女 ×1.3、半魔女二级 20% 维持 / 10% 解除） | 自动测试日志实测 |
| 污浊槽与诅咒槽提示框改为原生 `DrawSimpleTooltip`（全模组提示框已统一为原生样式） | 截图 `gaugetip_native.png` 实测确认 |
| 清理：`tree.cpp` 删除已停用的 `TreeTipGui`；`main.cpp` 的 `HIT:` 日志限定仅调试模式输出；删除临时脚本 `tests/cr.txt`、`tests/sh2.txt`；自动测试增加 `learnclass` 命令与无前台窗口时的 DirectSound 防崩溃兜底 | 已构建并实测 |
| 三形态双手武器、双剑轮流挥动、弓箭特效、`GetSpeed` 移速、时之盾 DEF 格挡、时间回溯/无尽轮回重做 | 见上一轮记录 |

## 2. 核心架构与关键决策

- **代理 DLL**（`src/dll/`，用 i686 llvm-mingw 编译，挂钩用 MinHook）
  - **为什么**：YYC 版本没有字节码可改，`-game` 参数会被忽略，而 data.win 内嵌在 exe 里。
  - **做法**：DLL 在运行时把 WAD 指针改指向模组版 data.win，再按名字从脚本表里找到 `gml_Script_*` 的函数地址挂钩（`FindScript`）。
  - **排除的方案**：改 exe（有 ASLR，而且难以维护）；UTMT 直接改代码（YYC 下不可行）。
- **数据驱动**：新职业、新技能都写进游戏的全局二维数组。
  - 职业表 G35、技能表 G20、物品表 G78。
  - 先复制原版模板行（`CopyRow` / `CopyItem`），再改字段。
  - 写入前必须先确认目标 id 是空位（`IsPlaceholder`），否则自动降级、不写入。
  - **所有钩子都要失败安全**：找不到脚本或字节校验失败时，写日志并跳过，不能崩溃。
- **id 空间限制**：职业循环被常量 -108 卡住。做法是修补循环指令里引用常量的地址，改指向 DLL 自己的常量；共享常量本身不改，因为 `EligableForClass` 里还有 `==108` 的比较。
- **每个职业最多 3 个技能**（字段 8/9/10）。
  - 第二排技能用"伴随职业"实现：同样复制一行，放进玩家的职业数组。
  - 技能等级用 `PlayerClassSlotRank(cls, slot)` 读取，读的是玩家实例变量 485 的二维数组，每行格式是 `[classId, r0, r1, r2]`。
- **伤害**：
  - 统一在 `Damage` 钩子里按顺序乘各种倍率（`main.cpp`）。
  - 判断依据：`argc <= 6` 是持续伤害；源参数是自己法术生成的实例时算法术。
  - 玩家射出的箭一律算武器伤害（`WpnIsPlayerArrow`）。
- **速度**：
  - `PersonalTimeFactor`（变量 1210）每帧都会被游戏覆盖，写它没用。
  - 改为挂 `gml_Script_GetSpeed`，结果乘 `g_playerSpeedMul`。移动脚本每帧都从 GetSpeed 刷新 `GetSpeedCache`。
- **武器**：
  - 物品字段 135 是双手标记，89 是挥动帧数，96–102 是属性加成（顺序 CON DEF ENG STR DEX SPD INT）。
  - 盾牌必须保留模板的加成：`BlockAmount` 按这几个字段计算，改成 ENG 会让格挡失常。
  - 出售屏蔽：挂 `CalculateItemWorth` 返回 0。
  - "持有"判断：每 10 帧扫描一次物品实例的 `Equipped`（变量 718）。只用 Wield 回调判断会漏掉大多数情况。
- **提示框**：
  - 原版的 SimpleTooltip（global 172）直接用不了。
  - 自制 GUI 提示框（`TreeTipGui`）用户不满意，已停用。
  - 现在调用原生 `GenerateAbilityTooltip(ab, rank, x, y, w, h, col, slot)`。
- **美术、音效全部用代码生成**（`src/art/*.py`、`src/sfx/gen_sfx.py`）。
  - 新贴图只能追加在列表末尾，保持已有贴图的 index 不变。
  - 不复制任何原版素材。
- **文本**：
  - 游戏只在空格处换行，`lang.cpp` 会自动插入断点。
  - 字体里缺「·」等字符，不要用。
- **踩坑记录**：
  - 自动测试里的 `mouse` 坐标要先 `click` 一次才有效。
  - `Ability_*` 脚本（不是 `Incantation_`）参数不同，乱传参数会卡死游戏。
  - 原版 Twinkle 对象的 Direction 没赋值会报错，`vfx.cpp` 里有守卫。
  - 读档时不走 `SetUp_Caster`，玩家实例由 `Character_Step` 识别。
  - `save` 命令会写进用户的真实存档目录。

## 3. 关键文件清单

| 路径 | 职责 |
|---|---|
| `build.sh` | 完整构建：提取 data.win → 生成美术 → UTMT 注入贴图 → DLL → 音效 → 语言文件，输出到 `build/stage` |
| `src/dll/build.sh` | 只编译 DLL，输出 `build/d3dx9_43.dll` |
| `src/dll/main.cpp` | 入口、钩子注册、`Damage` 钩子、魔女伤害与扣血、`PlayerClassSlotRank`、职业互斥判断 |
| `src/dll/wad.cpp` / `gml.cpp` / `gmlfn.cpp` / `yyc.h` / `gml.h` | WAD 重定向、GML 运行时结构（RValue、数组、实例变量）、调用 GML 函数 |
| `src/dll/features.cpp` | 职业表、技能表、伴随职业的定义（`ClassDef` / `AbilityDef` / `kComp`），id 上限修补 |
| `src/dll/mgspells.cpp` | 自制主动技能的实现 |
| `src/dll/kits.cpp` | 第二排技能（开关、被动、光环），`KitDamageMul` / `KitIncoming` |
| `src/dll/advanced.cpp` | Exceed / Sonic 进阶、`AdvDamageMul`、INT 减冷却、`GetSpeed` 移速钩子 |
| `src/dll/magic.cpp` | 能量与污浊、形态（魔女 / 半魔女 / 永久魔女），`MagicFormRank` |
| `src/dll/weapons.cpp` | 四把专属武器：形态、字段、命中效果、箭矢特效、出售与遗失处理 |
| `src/dll/status.cpp` | 自制状态效果 |
| `src/dll/familiar.cpp` | 使魔 |
| `src/dll/fx.cpp` / `vfx.cpp` / `beam.cpp` | 粒子与贴图特效、原版法术换贴图、多段砲击 |
| `src/dll/tree.cpp` | 职业树绘制与提示 |
| `src/dll/girlkeys.cpp` / `autocast.cpp` / `buffui.cpp` | 改键页、自动施法序列、Buff 栏 |
| `src/dll/spire*.cpp` / `spire.h` | 无尽尖塔闯关模式：状态机/双入口/独立存档、DAG 路线图、原位密闭房间与 16 精英词缀、42 遗物、16 事件/营火/商店/附魔铁匠铺 |
| `src/dll/sfx.cpp` | 音效播放与响度归一化 |
| `src/dll/lang.cpp` | 文本加载与自动换行断点 |
| `src/dll/autotest.cpp` | 自动测试命令解释器，命令列表见文件内注释 |
| `src/art/*.py` | 程序生成美术（`gen_art.py` 是入口，`weapons.py` 是武器） |
| `src/sfx/gen_sfx.py` | 合成音效 |
| `src/lang/CN@*.ini` / `DE@*.ini` | 追加到原版语言文件的模组文本 |
| `src/config/config.ini` | 数值配置，部署到 `DredMod/config.ini` |
| `src/re/yydis.py` / `varref.py` / `xref.py` | 逆向工具：反汇编 YYC 函数、查实例变量的使用者 |
| `research/` | 逆向资料：`varnames.txt`（第 L 行对应变量 L-1）；`dump/SCPT.txt`、`OBJT.txt`、`SPRT.txt`（行号减 1 就是 index）；以及 `dis_*.txt` 反汇编 |
| `docs/` | 设计文档、平衡表、伤害表 |
| `tests/*.txt` / `tests/README.md` | 自动测试脚本及说明 |
| `tools/autotest.ps1` / `at_win.sh` / `deploy_test.sh` | 跑测试、部署到测试安装目录 |
| `work/testsaves/mg_witch_lv4` | 自动测试用的存档 |

## 4. 未解决问题与待办事项（按优先级）

1. **需要真人进游戏确认**（自动测试的按键不会让角色移动，也没有商店）：
   - **无尽尖塔模式**：主菜单入口切换开局/继续无尽档、1 层裂隙门按 `E` 进入、路线图鼠标滚轮与点击节点、16 种精英词缀与 42 件遗物实战手感、原版旅商交易、铁匠强化与 `GivePrefix` 前缀实际显示效果、9 个新音效听感、死亡结算 `spire_records.ini` 与 `spire_save` 读档恢复。
   - 美树沙耶香 `流水剑舞`（389）延长近战范围与西洋军刀三形态实际挥砍手感、沙耶香换装披风外观、10 个新合成音效听感、职业树滚动至底部悬停提示。
   - Axel Fin、闪击开关、音速状态的实际移速变化。
   - 免疫减速是否生效（含痛觉屏蔽 `ST_PAINLESS`）。
   - 商店里专属武器（含西洋军刀 310）是否不可出售。
   - 双手武器的显示。
   - 双剑轮流挥动的副手贴图位置。
   - 时间回溯的传送。
   - 时之盾修好后的格挡数值。
2. **平衡**：三形态和魔女的数值见 `docs/平衡表.md`，要跟着用户反馈调。

## 给接手 AI 的硬性规则
- **每次改完都要更新游戏（必须做）**：用户是双击 `play_mod.bat` 玩游戏的，它不会自己编译。每次改完代码都要构建并部署，否则用户玩到的还是旧版本。
  - 只改了 DLL 代码：`sh src/dll/build.sh && cp build/d3dx9_43.dll build/stage/ && sh tools/deploy_test.sh`
  - 改了美术、音效或文本：`sh build.sh && sh tools/deploy_test.sh`
  - 部署前先检查游戏是否在运行（`tasklist | grep -i Dredgers`）。在运行就不要部署，告诉用户关掉游戏后再部署。
  - 确认构建没有报错、部署输出了 `deployed`，再提交到 git，然后告诉用户"已更新，可以玩了"。

## 5. 运行与测试指令

**环境**：Windows，Git Bash，`py -3`（Python 3 + numpy + PIL）。

**一次性准备**（这些都在 .gitignore 里，没有进仓库）：
- `tools/llvm-mingw/llvm-mingw-20261117-ucrt-x86_64/`：从 mstorsjo/llvm-mingw 下载 ucrt-x86_64 版本。如果版本号不同，修改 `src/dll/build.sh` 里的 CC 路径。
- `tools/utmtcli/`：UndertaleModTool 的 CLI 版本。
- `work/cab/`：从正版游戏解出的 CAB 内容（Dredgers.exe、`Languages@*.ini`）。
- `work/test/`：一份可运行的游戏副本，作为测试安装目录。里面要有 `DredMod/` 文件夹，`DredMod/keys.ini` 不要删。

**命令**（在仓库根目录用 Git Bash 运行）：

```sh
# 只改了 DLL 代码时（最常用）
sh src/dll/build.sh && cp build/d3dx9_43.dll build/stage/ && sh tools/deploy_test.sh

# 改了美术、音效或语言文件时：完整构建，再部署
sh build.sh && sh tools/deploy_test.sh

# 自动测试：窗口化、最小化运行，跑完自动退出
timeout 200 sh tools/at_win.sh tests/final1.txt
#   也可以直接用 PowerShell：
#   powershell -ExecutionPolicy Bypass -File tools/autotest.ps1 -Script tests/spells.txt [-Save mg_witch_lv4]
```

**查看结果**：
- 日志：`work/test/DredMod/log.txt`，本次运行从最后一个 "DredMod boot" 开始。
- 测试输出：以 `AT:` 开头的行。
- 截图：`%LOCALAPPDATA%\Dredgers\DredMod\`。

- **玩 Mod 版**：双击根目录的 `play_mod.bat`，它会启动 `work/test/Dredgers.exe`，也就是已部署好的 Mod 版，并清掉残留的测试脚本。
- **拉了新代码想直接玩**：双击 `update_and_play.bat`，它会重新编译 DLL、部署，再启动游戏。如果改了美术、音效或文本，要先在 Git Bash 里跑一次 `sh build.sh`。
- 这两个脚本只依赖固定路径，Mod 内容怎么改都不用动它们。
**自己进游戏玩**：运行 `work/test/Dredgers.exe`。在 `work/test/DredMod/` 下放一个 `debug.txt` 可以开启调试热键：F8 生成老鼠，F9、F10 测试施法。

**逆向辅助**：
```sh
PYTHONIOENCODING=utf-8 py -3 src/re/yydis.py gml_Script_GetSpeed 400   # 反汇编函数（第二个参数是行数）
PYTHONIOENCODING=utf-8 py -3 src/re/varref.py 815                      # 列出使用实例变量 815 的函数
```

**注意**：
- 自动测试会备份并恢复 `%LOCALAPPDATA%\Dredgers` 下的 autosave 和 settings.ini。
- 用户正在玩游戏时，测试会自动跳过，不要强行结束游戏进程。
