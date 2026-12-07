# 给接手 AI 的完整交接文档（Dredgers 魔法少女模组）

> 把这一个文件交给接手的 AI 即可，它是自包含的。精简版见 `HANDOFF.md`，自动测试说明见 `tests/README.md`。
> 工作目录：`C:\fz\claudemenu\DredgersMod`。开发和测试都在这台电脑上，游戏、工具链和测试安装都已就绪。
> GitHub 仓库：https://github.com/Shikieiki049/mahoshoujoMod （公开，`main` 分支）。

---

## 0. 和用户协作的规则（必读）

- **语言**：所有给用户看的内容都用中文，包括回复、任务列表、命令说明。
- **发现 bug 直接修**，修完再报告，不必先问。
- **报告要诚实**：没实测的明确写"未实测"，不要说"应该可以"。
- **优先用自动测试验证**（第 5 节），尽量不要用屏幕点击去操控游戏。
- **不要删除用户的文件**。`work/test/DredMod/keys.ini` 是用户的按键设置，必须保留。
- **用户可能正在玩游戏**：
  - 测试脚本发现游戏在运行会自动跳过。这时不要强行结束游戏进程，那会丢掉用户的设置和这一局。
  - 用户的存档和设置在 `%LOCALAPPDATA%\Dredgers\`。测试脚本会先备份、跑完还原。
- **原创要求**：美术、音效全部用代码生成。不复制原版素材，也不复制其他模组的素材。
- **动手前先读规范**：做美术前先读第 9 节，做音效前先读第 10 节，测试按第 11 节，写代码按第 12 节。
- **每次改完都要更新游戏（必须做）**：用户是双击 `play_mod.bat` 玩游戏的，它不会自己编译。每次改完代码都要构建并部署，否则用户玩到的还是旧版本。
  - 只改了 DLL 代码：`sh src/dll/build.sh && cp build/d3dx9_43.dll build/stage/ && sh tools/deploy_test.sh`
  - 改了美术、音效或文本：`sh build.sh && sh tools/deploy_test.sh`
  - 部署前先检查游戏是否在运行（`tasklist | grep -i Dredgers`）。在运行就不要部署，告诉用户关掉游戏后再部署。
  - 确认构建没有报错、部署输出了 `deployed`，再提交到 git，然后告诉用户"已更新，可以玩了"。
- **同步规则**：
  - 开工前执行 `git pull`。
  - 每完成一项执行 `git add -A`、`git commit -m "说明"`、`git push`。
  - 收工前更新 `HANDOFF.md` 第 1 节和第 4 节，以及本文件第 8 节。
  - 不要和其他 AI 同时修改同一个文件。

---

## 1. 项目是什么

Dredgers 是 GameMaker Studio 1.4 用 YYC 编译的原生 exe，没有字节码可以改。本模组给它加了一整套魔法少女职业树：
- 14 个主职业（含 5 大分支与多条进阶/魔女路线）+ 15 个伴随职业，约 95 个新技能；
- 5 把专属武器（物品 id 306–310）；
- 能量 / 污浊 / 魔女化系统；
- 无尽尖塔闯关肉鸽模式（`spire*.cpp`：杀戮尖塔式 12–18 层 DAG 路线 + 以撒式密闭房间波次清场 + 42 遗物 + 16 精英词缀 + 商店/附魔铁匠铺 + 独立 `spire_save` 存档）；
- 使魔、状态效果、自动施法、中文本地化。

**实现方式**：
- 用代理 `d3dx9_43.dll` 在运行时把游戏的 data.win 换成模组版（模组版加入了新贴图）。
- 再用 MinHook 挂钩 YYC 编译出的 `gml_Script_*` 原生函数。

原版 exe 一个字节都不改。

---

## 2. 目录与环境

| 路径 | 内容 | 是否在 git 里 |
|---|---|---|
| `src/dll/*.cpp` | 代理 DLL 的全部源码 | 是 |
| `src/art/*.py` | 程序生成美术，入口是 `gen_art.py` | 是 |
| `src/sfx/gen_sfx.py` | 合成音效 | 是 |
| `src/lang/CN@*.ini`、`DE@*.ini` | 追加到原版语言文件的文本 | 是 |
| `src/config/config.ini` | 数值配置 | 是 |
| `src/utmt/*.csx` | UndertaleModTool 脚本，把贴图注入 data.win | 是 |
| `src/re/*.py` | 逆向工具 | 是 |
| `src/tools/*.py` | 提取 data.win、合并 ini | 是 |
| `research/` | 逆向资料：变量名表、脚本 / 对象 / 贴图表、反汇编 | 是 |
| `docs/` | 设计文档、平衡表、伤害表 | 是 |
| `tests/` | 自动测试脚本 | 是 |
| `tools/*.ps1`、`*.sh` | 测试和部署脚本 | 是 |
| `tools/minhook/` | MinHook 1.3.4 源码 | 是 |
| `tools/llvm-mingw/` | 编译器，i686 clang | 否（已在本机） |
| `tools/utmtcli/` | UTMT 命令行版 | 否（已在本机） |
| `work/cab/` | 从正版游戏解出的原始文件 | 否（已在本机） |
| `work/test/` | 测试用的游戏安装，模组部署到这里 | 否（已在本机） |
| `work/testsaves/mg_witch_lv4/` | 自动测试默认用的存档 | 是 |
| `build/` | 构建输出，`build/stage` 是部署包 | 否 |

**工具链**：
- 用 Git Bash 运行 `.sh`。
- Python 用 `py -3`，不要用 `python`。需要 numpy 和 PIL。
- 运行 yydis 前要设置 `PYTHONIOENCODING=utf-8`。

---

## 3. 构建、部署、运行

```sh
# 只改了 DLL 代码时（最常用，约 1 分钟）
sh src/dll/build.sh && cp build/d3dx9_43.dll build/stage/ && sh tools/deploy_test.sh

# 改了美术、音效或语言文件时：完整构建，再部署
sh build.sh && sh tools/deploy_test.sh
```

- **玩 Mod 版**：双击根目录的 `play_mod.bat`，它会启动 `work/test/Dredgers.exe`，也就是已部署好的 Mod 版，并清掉残留的测试脚本。
- **拉了新代码想直接玩**：双击 `update_and_play.bat`，它会重新编译 DLL、部署，再启动游戏。如果改了美术、音效或文本，要先在 Git Bash 里跑一次 `sh build.sh`。
- 这两个脚本只依赖固定路径，Mod 内容怎么改都不用动它们。
- **手动进游戏**：运行 `work/test/Dredgers.exe`。
- **调试热键**：在 `work/test/DredMod/` 下放一个 `debug.txt` 即可开启。F8 生成老鼠，F9、F10 测试施法。
- **配置**：部署后在 `work/test/DredMod/config.ini`。分节有 DivineBuster、Witch、HalfWitch、MadokaArrow、FateLancer、HomuraBomb、LawOfCycles、MagicalGirl、Corruption、AutoCast、Sound、Curse。

---

## 4. 架构与关键决策（含踩坑记录）

### 4.1 加载与挂钩
- **为什么不改 exe 也不改字节码**：
  - YYC 没有字节码；`-game` 参数实测会被忽略；data.win 内嵌在 exe 里；exe 开了 ASLR。
  - 所以用代理 DLL（`wad.cpp`）在运行时把 WAD 指针改指向 `DredMod/data.win`。
- **找函数**：exe 里有脚本表，每项是 `{name, func}`。`FindScript("gml_Script_X")` 按名字取函数地址，再用 MinHook 挂钩。
- **所有钩子都要失败安全**：找不到脚本或字节校验失败时，写日志并跳过，绝不能崩溃。
- **GML 运行时结构**在 `yyc.h`、`gml.h`：RValue、二维数组 ArrayRow、`InstVar(inst, slot)`、`GGet` / `GSetReal` / `GSetStr`（全局二维数组）。

### 4.2 数据驱动的内容
- 全局表：职业表 **G35**，技能表 **G20**，物品表 **G78**。
- 新内容的做法：先复制原版模板行（`CopyRow` / `CopyItem`），再改字段。
- 写入前必须先确认目标 id 是空位（`IsPlaceholder`），不是空位就降级、不写入。
- **id 上限**：职业循环被常量 -108 卡住。做法是修补循环指令里引用这个常量的地址，改指向 DLL 自己的常量。共享常量本身不改，因为 `EligableForClass` 里还有 `==108` 的比较。
- **每个职业最多 3 个技能**（字段 8/9/10）。
  - 第二排技能用"伴随职业"实现：id 124–131 等，表 `kComp` 在 `features.cpp`。
  - **职业线**：字段 6 相同的职业会互相替换。我们的职业字段 6 都设成自己，所以一律叠加、不替换。
  - 职业点是字段 22，每级成长是字段 40–47（顺序 CON DEF STR ENG DEX SPD INT CHM）。
- **技能等级**：用 `PlayerClassSlotRank(cls, slot)` 读取（`main.cpp`）。
  - 读的是玩家实例变量 485，一个二维数组，每行格式是 `[classId, r0, r1, r2]`。
  - 实测示例：`63 2 1 0`、`112 1 1 1`。
  - 第二排技能的等级用 `KitRank(ab)` 读，它查的是伴随职业那一行。

### 4.3 职业与技能 id

**职业**：
- 魔法少女 63（开局职业）。
- 分支：奈叶 112、圆 113、焰 108、菲特 109。
- 魔女化 110、半魔女化 111（两者互斥，互斥判断挂在 `EligableForClass`）。
- 进阶：究极圆 115、恶魔焰 116、救济的魔女 117、胡桃夹子的魔女 118、Exceed 114、Sonic 119。
- 永久魔女种族用 33。

**技能**：
- 魔法少女：303 变身，304 共鸣（被动），305 灵魂宝石之躯（被动）。
- 奈叶：194–196 神圣射击 / 神圣砲击 / 星光破坏者。
- 圆：306–308。焰：309 时停，310 盾中武器，311 回溯。菲特：312–314。
- 魔女化：315–317。半魔女化：318–320。
- 进阶：321–332。Exceed：336–338。Sonic：339–341。
- 魔女种族被动：333–335。变装：342、343。
- 第二排技能（kits）：344–379。完整清单见 `kits.cpp` 里的 `kKits`，文本见 `src/lang/CN@Ability_Strings.ini`。

### 4.4 伤害流水线
- 统一在 `main.cpp` 的 `Damage` 钩子里处理。参数是 `(attacker, target, amount, type, source, dir, ...)`。
- **持续伤害**：`argc <= 6`（原版 Buff_* 每跳调用时只传 6 个参数）。
- **法术**：source 是自己法术生成的实例（`IsSpellSource`、`SpellSourceAbility`），或者 `g_curCastAb >= 0`。
- **玩家的箭**一律算武器伤害（`WpnIsPlayerArrow`）。箭的对象 index 是 131，变量 447 记录射手。
- **乘倍率的顺序**：
  1. `StatusDamageMul`
  2. 魔女种族
  3. 灵魂宝石之躯
  4. 污浊
  5. `AdvDamageMul`
  6. 诅咒
  7. 使魔
  8. `KitDamageMul`
  9. `WpnDamageMul`
  10. `KitIncoming`（玩家受伤：护盾、闪避、无尽轮回）
- 之后在 `DamageInner` 里叠加魔女 / 半魔女形态的倍率和扣血（"grief"），以及 ENG 法术强度。
- **光束防重复计伤**：光束每帧都会调用 Damage，靠挂 `HasBeenHit` 去重。

### 4.5 速度
- **坑**：`PersonalTimeFactor`（变量 1210）每帧都会被游戏覆盖，写它没用。
- **做法**：挂 `gml_Script_GetSpeed`，对玩家的返回值乘 `g_playerSpeedMul`（`advanced.cpp`）。`Movement_Step` 每帧都调用 GetSpeed 刷新 `GetSpeedCache`。
- **减速**：减速状态写在变量 1422（Slow）。Axel Fin 开启时把它清零。

### 4.6 武器（`weapons.cpp`）
- 物品 id：306 旭日之心（法杖），307 玫瑰之弓，308 时之盾，309 雷光战斧。
- **物品字段**：

  | 字段 | 含义 |
  |---|---|
  | 135 | 双手（盾为 0，其余为 1） |
  | 89 | 挥动帧数 |
  | 96–102 | 属性加成（CON DEF ENG STR DEX SPD INT） |
  | 113 | 攻击距离 |
  | 18 / 20 / 35 | 贴图 |
  | 86 | 法杖脚本 |

- **属性加成**：
  - 法杖、弓、战斧：75% ENG + 25% INT；战斧另加 STR、DEX、SPD 各 15%。
  - 盾必须保留模板的加成（100% DEF）：原版的格挡值 `BlockAmount` 就是按这几个字段算的，改成 ENG 会让格挡失常（2026-12-05 修复）。
  - 武器的额外伤害统一用 `Pow()` 自己计算，不读这些字段。
- **战斧三形态**，用"武器形态"键切换，保存在随存档的模组状态 ini 的 `[Weapons] BardicheForm`（`AdvSave`）：

  | 形态 | 模板 | 挥动帧数 | 特点 |
  |---|---|---|---|
  | 0 镰刀 | 145 | 60 | 法术 +20%、普攻 -10%、40% 几率追加雷击、命中回 2% 能量 |
  | 1 双剑 | 133 | 24 | 副手轮流补一刀 35%，20% 雷击 |
  | 2 斩舰刀 | 145 | 80 | 普攻 +40%、横扫 60%、法术 -10% |

- **出售与遗失**：
  - 挂 `CalculateItemWorth` 返回 0，商店就会显示不可出售。
  - 遗失后自动补发：要求连续两次检查都不在、间隔 1 秒，而且不在换层后 120 帧内。
- **"持有"判断**：每 10 帧扫描一次物品实例的 `Equipped`（变量 718）。只靠 Wield 回调判断会漏掉大多数情况。
- **法杖能量消耗**：挂 `Staff_Script_Arcane`，持有旭日之心时消耗上限为最大能量的 10%。

### 4.7 提示框与 UI
- **用户要求所有新提示都照搬原生提示的样式。**
- 职业树悬停时调用原生的 `GenerateAbilityTooltip(ab, rank, x, y, w, h, column, slot)`（`tree.cpp`）。
  - 原版的 SimpleTooltip（global 172）直接用不了。
  - 自制的 `TreeTipGui` 已停用。
- 改键页有 6 个按键（`girlkeys.cpp`），第 6 个是"武器形态"。
- 自动施法序列（`autocast.cpp`）：序列播放中再按一次序列键会停止；已经打开的开关会跳过。
- **文本换行**：游戏只在空格处换行，`lang.cpp` 会自动在中文标点后、以及每 13 个中文字插入断点。字体里缺「·」等字符，不要用。

### 4.8 能量与污浊（`magic.cpp`）
- 每消耗 1 点能量，污浊增加 0.5%。魔女形态下 ×1.5，魔女化二级为 ×1.3。击杀敌人会净化一部分。
- **形态**：`MagicForm()` 返回 0 普通 / 1 魔女 / 2 半魔女。
  - 半魔女形态需要污浊至少 50%，低于 25% 自动解除（二级为 15%）。
  - 学了魔女化且污浊满了，就永久化为魔女：种族改为 33，受到的治疗减半。
- `MagicFormRank()` 返回当前形态技能的等级。
- 二级效果：魔女化伤害 ×1.7；半魔女化伤害 ×1.3、每 5 次命中扣 1 生命。

### 4.9 其他踩坑
- **自动测试的鼠标**：`mouse` 命令前要先 `click` 一次，否则坐标无效。
- **参数不同**：`Ability_*` 脚本（不是 `Incantation_`）参数不同，乱传参数会卡死游戏。
- **未赋值报错**：原版 Twinkle 对象的 Direction 没赋值会报 "REAL argument is unset"，`vfx.cpp` 里有守卫；光束的 Follow 指向飞弹也会报同样的错。
- **读档**：读档不走 `SetUp_Caster`，所以玩家实例由 `Character_Step` 识别。
- **`save` 命令**会写进用户的真实存档目录，测完要删掉 `dredmodtest` 存档。
- **贴图 index**：新贴图只能追加在 `SPRITES` 列表末尾，否则已有贴图的 index 会变。
- **音效**：每个片段按最响 100ms 的 RMS 归一到 `[Sound] Loudness`（默认 0.10）。

---

## 5. 自动测试（首选的验证手段）

```sh
timeout 200 sh tools/at_win.sh tests/final1.txt      # 窗口化 1280x720，最小化运行，跑完会还原全屏设置
# 也可以直接用 PowerShell：
# powershell -ExecutionPolicy Bypass -File tools/autotest.ps1 -Script tests/spells.txt [-Save mg_witch_lv4] [-Timeout 300]
```

- **工作原理**：
  - 脚本会被复制到 `work/test/DredMod/autotest.txt`，由 DLL 逐行执行。
  - 默认存档 `work/testsaves/mg_witch_lv4` 会放进 autosave 槽位（用户原来的存档会先备份、跑完还原）。
- **看结果**：
  - 日志在 `work/test/DredMod/log.txt`，本次运行从最后一个 `DredMod boot` 开始。
  - 测试输出是以 `AT:` 开头的行。
  - 截图在 `%LOCALAPPDATA%\Dredgers\DredMod\`。
- 截取本次日志：
  ```sh
  L=work/test/DredMod/log.txt; n=$(grep -n "DredMod boot" $L | tail -1 | cut -d: -f1); tail -n +$n $L | grep "AT:"
  ```
- **常用命令**（完整列表见 `src/dll/autotest.cpp` 文件开头和中间的 if-else 链，以及 `tests/README.md`）：
  - 流程：`load`、`unpause`、`wait N`（60 帧 = 1 秒）、`timeout 秒`、`quit`
  - 施法：`cast <ab>`、`castall a b`、`rank N`、`power N`、`nocd 1`
  - 测试目标：`rat N`、`rathp N`、`ratspot`、`aimrat 1`
  - 形态与等级：`magic 污浊% 形态`、`magiclog`、`kitrank N`（强制所有第二排技能为 N 级，0 表示用真实等级）、`kittog <ab>`、`kitlog`、`classrank <cls> <slot>`
  - 读写变量：`dumparr <变量槽>`（例如 485 是职业数组）、`setvar <槽> <值>`、`gset`、`peek`、`ifind <key子串|*> <字段...>`（查物品表，最多 8 个字段）
  - 武器：`wpngive 0..3`、`wpnform <w> <f>`、`wpnattack`、`wpnhit`、`wpndrop`、`wpncycle`、`wpnlog`
  - 角色与界面：`pos`、`exp`、`hudvar 1007 1`（打开职业树）、`click x y`、`mouse x y`、`shot 名字`
  - 调试：`trace 1`（报错时记录正在执行的 GML 调用栈）
- **限制**：自动测试里的按键不会让角色移动；测试存档里也没有商店。移速和出售只能在真实游戏里确认。

---

## 6. 逆向方法

```sh
PYTHONIOENCODING=utf-8 py -3 src/re/yydis.py gml_Script_GetSpeed 400        # 反汇编一个函数（第二个参数是行数），标注变量名和脚本名
PYTHONIOENCODING=utf-8 py -3 src/re/varref.py 815                           # 列出使用实例变量 815 的函数
```

- **查表规则**：
  - `research/varnames.txt`：第 L 行就是变量 L-1。
  - `research/dump/SCPT.txt`、`OBJT.txt`、`SPRT.txt`：行号减 1 就是 index。
  - `research/dis_*.txt`：已经导出的关键函数反汇编。
- **常用变量号**：

  | 变量 | 含义 |
  |---|---|
  | 485 | 职业数组 |
  | 698 / 705 | 能量 / 能量上限 |
  | 710 | ENG |
  | 1528 | STR |
  | 624 | DEX |
  | 1446 | SPD |
  | 944 | INT |
  | 861 | 生命 |
  | 732 | 朝向 |
  | 1210 | PersonalTimeFactor |
  | 1422 | Slow |
  | 718 | 物品 Equipped |
  | 815 | GetSpeedCache |

- **研究原版字段的办法**：用 `ifind` / `dumparr` 导出原版的行做对照，比如 Shiner 那条进阶线的字段写法。

---

## 7. 文档索引
- `HANDOFF.md`：精简版交接文档。
- `docs/设计_v3.md`：职业树和引擎限制，必读。
- `docs/设计_六技能位.md`：第二排技能（kits）的设计。
- `docs/设计_沙耶香与人鱼魔女.md`：美树沙耶香、人鱼的魔女、圆环使者设计。
- `docs/设计_无尽尖塔模式.md`：无尽尖塔闯关肉鸽模式设计、10 类节点、42 遗物、16 精英词缀与独立存档机制。
- `docs/平衡表.md`、`docs/伤害表.md`：数值。
- `research/技术可行性报告.md`：最初的逆向报告。
- `tests/README.md`：自动测试说明。

---

## 8. 当前状态与待办（2026-12-07）

**最近完成的**：
- 新增无尽闯关肉鸽模式 **「无尽尖塔 · 结界回廊」(Endless Spire)**（`src/dll/spire.h`、`spire.cpp`、`spire_map.cpp`、`spire_arena.cpp`、`spire_relics.cpp`、`spire_events.cpp`，设计文档见 `docs/设计_无尽尖塔模式.md`）：
  - **双入口与独立存档**：主菜单右下角面板（支持「切换无尽尖塔开局」/「继续无尽存档」/进阶 `Lv.0–10`）+ 普通 1 层裂隙门（走近按 `E` 确认进入）；独立槽位 `spire_save` + `DredMod/saves/spire_save.ini`，绝不修改原版 `autosave`；死亡时经典肉鸽结算写入 `DredMod/spire_records.ini` 并停用当次 `spire_save`。
  - **杀戮尖塔 12–18 层浮动 DAG + 10 类节点**：普通战、大房间团战（`28×18` 3 波双倍奖励 + 4 选 1 遗物）、精英战、大精英团战（`30×18` 3–4 波双精英 + 双宝箱 + 连选 2 遗物 + 1 免费附魔）、幕底 Boss（原版 `Boss_King/Smiles/Priest` 或魔女领主）、旅商军械房（原版 `Peddler` + 4 原版装备货架 + 3 遗物 + 刷新/净化/属性点）、铁匠附魔工坊（原版 `Anvil/Workbench` + 持久装备强化 `+15%/级` + `GivePrefix` 原生正向附魔 + 50 金 3 选 1 打造原版装备）、营火 4 选 1、16 奇遇事件、宝藏房；且商店货架与铁匠列表严格过滤非装备杂项（排除货币、宝石、矿石、药膏、材料）。
  - **原位密闭房间雕刻 + 双主题 + 42 遗物 + 16 精英词缀**：通过 `World` 实例调用 `ChangeWall` + `Floor_Data (66)` + `UpdateFloor` 在 live `148×148` 世界 `< 2 ms` 雕刻 14 套房间地形，完整复用 6 大原版生态 + 魔女结界幕；全职业（原版职业与魔法少女全分支）兼容；`src/art/spire_art.py` 新增 4 套 7Soul 风格像素图（`1036..1039`，总计 90 贴图）；`src/sfx/gen_sfx.py` 新增 9 个合成音效（总计 92 WAV）。
  - **验证结果**：`sh build.sh && sh tools/deploy_test.sh` 成功；`tests/spire_endless.txt`（840 帧）与 `tests/sayaka_oktavia.txt`（2148 帧）均零报错、零缺音效通过；9 张界面与房间截图（路线图/选卡/普通房/大房间/魔女房/商店/铁匠铺/营火/事件）均已目视检查确认布局清晰、无缺字。
- 新增近战向角色 **美树沙耶香**（132）、魔女进阶 **人鱼的魔女**（133）、非魔女进阶 **圆环使者**（134）及对应伴随职业（135–137），共 18 个新技能（380–397）、专属单手高速剑 **西洋军刀 / 圆环圣剑 / 命运车轮剑**（物品 310，`W_CUTLASS`）、新状态 `ST_PAINLESS`（痛觉屏蔽）、**深海乐团**使魔（`mgfam_orchestra`）、沙耶香换装外观（`girl_sayaka_spr`）、12 个新增贴图（追加至 `1024..1035`，图集页升级至 `1024x1024`）、10 个原创合成音效与中/德双语文本；设计文档见 `docs/设计_沙耶香与人鱼魔女.md`。
  - 关键特性：`流水剑舞`（389）按 `15%ENG+10%INT`（2 级 `25%ENG+15%INT`）动态提升 `STR/DEF/SPD/CON`（直读实例变量 `V_ENG/V_INT` 避免 `GetCON` 递归），并挂钩 `GetItemStat(item, 113)` 延长所有近战武器攻击范围（`+6/+10`）；`命运之轮`（383）允许穿墙；`终曲 狂想怒涛`（394）为 16 段大范围轰击；`CapsInit(138, 398)`，物品上限升至 `311`。
  - `tests/sayaka_oktavia.txt` 自动测试零报错通过，日志与截图确认 12 主动技、3 开关技、`389` 四维换算与范围延长、`383` 穿墙 6 段、`394` 16 段、深海乐团使魔、`ST_PAINLESS`、西洋军刀伤害合并与形态切换；并修复了自动测试 `wpnform` 数组越界（4→5）及 `wpndmg` 需传物品实例 id 的问题。
- 修复专属武器附加攻击（`WpnDeal`）重复乘算 `MagicSpellPowerMul` 与 `Growth` 导致实际伤害远超面板的 bug（面板 71 → 实打 292）；在灵魂宝石共鸣（304）描述中动态追加当前法术/武器倍率与属性公式说明；补齐女神之弓 / 救济之弓独立简介与专属光箭/命中特效（白金圣光 / 暗紫绯红悲叹），修正救济弓 `2%%` 笔误与雷光战斧描述一致性。
- 修复旭日之心（306）奥术弹仍一次耗尽储存能量的问题（改为在 `ExpendEnergy` 钩子中限制 `Staff_Script_Arcane` 的消耗参数不超过能量上限 10%）；统一四把专属武器面板伤害格式（玫瑰之弓 / 雷光战斧隐藏无效的"使用 X 能量造成 X 伤害"行，所有专属武器面板动态显示实时伤害数值）。
- 修复雷光战斧双剑形态（Riot Zamber）动画与判定：移除字段 18 双刃图标覆盖改用单刃 `wpn_bd_scythe`；副手剑改为仅在反手挥砍 10 帧出现（待机不再浮在头顶）；补齐 `reach=22`；副手斩击 `MgWeaponCut` 扩大至 2.5 格 / ±66° 且贴脸 22px 内必中。
- 修复圆的玫瑰之弓（及女神之弓 / 救济之弓）与雷光战斧因 `GetItemPhysicalDamage` 不计算 ENG/INT 且武器存储能量为 0 导致显示"属性过低不造成伤害" / 能量攻击不生效的 bug（挂钩 `GetItemPhysicalDamage` 合并 `GetItemEnergyDamage`）。
- 修复玫瑰之弓贯穿开关（347）：施放光之箭（306，对象 `137 EnergyArrow`）时写入 `Pierces = 99`（穿敌不穿墙），并补齐 +50% 能量消耗。
- 调整污浊度平衡：`GainPerEnergy` 0.5 → 0.25，`KillPurify` 1.5% → 3.0%（按被击杀敌人最大生命值相对玩家最大生命值缩放 0.6×–5×，Boss 额外 ×2），每秒净化上限 4% → 25%，并同步更新中文提示文本与 `config.ini`。
- 修复 `Incantation_Arrows`（306 光之箭）因 `args[4]` 传命中计数而非实例 id 导致吃不到法强/共鸣/Exceed/玫瑰之弓加成的 bug（改为同时检查 `self` 实例 `IsSpellInst` / `SpellInstAbility`）。
- 真实等级（`kitrank 0`）实测确认共鸣 304、Exceed 337、第二排 kits（354 电系亲和、360 边缘）伤害倍率全部生效。
- 实测确认魔女化二级（×1.7）与半魔女化二级（×1.3、20% 维持 / 10% 低于 15% 解除）。
- 污浊槽与诅咒槽提示框统一改为原生 `gml_Script_DrawSimpleTooltip`（截图确认）；Buff 栏、武器、职业树均为原生样式。
- 清理：删除 `tree.cpp` 中停用的 `TreeTipGui`；`main.cpp` 的 `HIT:` 日志限定仅调试模式输出；删除 `tests/cr.txt`、`tests/sh2.txt`；自动测试新增 `learnclass` / `wpndmg` 命令及无前台窗口时 DirectSound 防崩溃兜底。

**待办**（按优先级）：
1. **请用户进游戏确认**（自动测试测不了）：
   - 无尽尖塔：主菜单无尽入口点击、1 层裂隙门走近按 `E`、路线图滚轮与节点交互、16 精英词缀与 42 遗物实战体验、原版旅商交易、铁匠强化与 `GivePrefix` 附魔效果、9 个新音效听感、死亡结算 `spire_records.ini` 与读档续玩。
   - 美树沙耶香 `流水剑舞`（389）延长近战距离与西洋军刀三形态实际挥砍手感、沙耶香换装外观、10 个新音效听感、职业树滚动到底部查看沙耶香/人鱼魔女/圆环使者悬停提示。
   - 移速开关（Axel Fin 344、闪击 377、音速状态）的实际效果，免疫减速（含痛觉屏蔽）。
   - 商店里专属武器（含西洋军刀 310）是否不可出售。
   - 双手武器的显示。
   - 双剑轮流挥动时副手贴图的位置。
   - 时间回溯的传送。
   - 时之盾修好后的格挡数值。
2. **平衡**：根据用户反馈调整，数值写进 `config.ini` 或 `docs/平衡表.md`。

---

## 9. 美术制作规范（必须贴合原游戏风格）

所有美术都用 Python 代码生成，不复制任何原版或外部素材。原版风格是 7Soul 式的暗色地牢像素风：硬像素、1px 深色描边、光从左上方来、低饱和、偏暗。

### 9.1 流程
1. **写生成函数**：在 `src/art/` 的对应模块里写一个函数，每个贴图帧一个函数，函数前面一行注释写清楚画的是什么。
   - 模块分工：`gen_art.py`（入口、调色板、基础图元）、`icons_v4.py`（技能图标）、`class_icons_v4.py`（职业图标）、`weapons.py`（武器）、`circles.py`（魔法阵、粒子）、`fx2.py`（特效）、`familiars.py`（使魔）、`girls.py`（角色换装）。
2. **登记到贴图列表**：格式是 `(名字, (originX, originY), [帧函数...], "对照的原版贴图名")`。新贴图**只能追加在列表末尾**，插在中间会让后面所有贴图的 index 错位。
3. **生成并检查**：运行 `py -3 src/art/gen_art.py`，输出在 `build/art/`。
   - `frames/名字_n.png` 是单帧。
   - `atlas.png` + `atlas.json` 是打包后的图集。
   - `preview.png` 是 4 倍放大预览，新图在上、原版参考图在下。**画完一定要打开 preview.png 和原版对比**，再用 Read 工具看图。
4. **注入游戏**：运行 `sh build.sh`。UTMT 脚本 `src/utmt/add_sprites.csx` 会把图集加进 data.win。
   - 尺寸和原版贴图一致的，会复制原版的碰撞框和遮罩（所以飞弹能正常命中）。
   - 部署后在 `DredMod/sprite_ids.txt` 能看到每个贴图拿到的 index。
5. **DLL 里使用**：
   - `NanohaSprite("名字")` 取得贴图 index。返回 -1 表示没找到，代码要能处理。
   - 画出来：`FxSprite(spr, x, y, xs, ys, rot, dur, top)`；武器的贴图写进物品字段 18 / 20 / 35。

### 9.2 风格规则
- **尺寸和原点与原版同类贴图保持一致**：
  - 技能图标 16×16，咏唱图标 8×8，职业图标 13×16。
  - 法杖 16×16，原点 (4,12)；弓、盾 16×16，原点 (8,8)；斧类 24×24，原点 (0,24)，2 帧，第 2 帧是挥动时的发光。
  - 飞弹 16×16，原点 (8,8)，朝右画，游戏会按角度旋转；光束 16×9，3 帧（炮口 / 可重复的中段 / 尖端），原点 (0,4)。
- **调色板**：只用 `PAL` 或 `RAMPS` 里的颜色。新颜色要做成 5 级明暗梯度，从暗到亮，再加进去。描边统一用 (20,14,18)，这是原版贴图里最常见的暗色。
- **技能图标**参照原版的施法者 / 光系图标：
  - 发光的特效图形：白热的核心，颜色向外逐级变暗，图形占满 16×16 格。
  - 要么不加黑描边，要么用这个图标自己最暗的色做 1px 描边。
  - `icons_v4.py` 的做法：分层强度函数，每像素 4×4 超采样，再映射到 5 级梯度，可选一块深色底板。
- **职业图标**：和原版一样是白色剪影。
- **武器和角色**：手工像素网格（字符画）。`_img()` 会自动加 1px 描边，光从左上，最亮的点不超过两三个像素。
- **每个角色有自己的主色**：

  | 角色 | 主色 |
  |---|---|
  | 奈叶 | 粉 + 金（Raising Heart） |
  | 圆 | 粉白 |
  | 焰 | 紫 + 银灰 |
  | 菲特 | 黑 + 金黄电光 |
  | 魔女 | grief、abyss 等暗紫暗红梯度 |

- **找原版参照**：
  - 原版贴图已导出一部分在 `research/sprites/`。
  - 要导出更多，用 `src/utmt/export_sprites.csx`：环境变量 `DREDMOD_EXPORT=贴图名,...`、`DREDMOD_EXPORT_DIR=输出目录`，运行 `tools/utmtcli/UndertaleModCli.exe load work/data.win -s src/utmt/export_sprites.csx`。
  - 贴图名可以在 `research/dump/SPRT.txt` 查。
- **用户的审美反馈**：要"帅"，轮廓要清晰。双剑要能拆开、合体。弓箭是粉色光箭，带拖尾。不满意就重画，不要只微调。

### 9.3 运行时特效（`fx.cpp`）
- 接口：`FxGlow`、`FxRing`、`FxSparks`、`FxBeam`、`FxPart`、`FxCircleAt`（魔法阵）、`FxSprite`、`FxWorld`。
- 参数里的 `dur` 和 `delay` 单位是帧（60 帧 = 1 秒）。
- **颜色是 BGR 格式**（GameMaker 的规矩），例如 `K_PINK = 0xC878FF`。常用颜色常量在 `kits.cpp` 和 `weapons.cpp` 开头。
- 特效要有层次：起手（魔法阵、聚光）、主体、收尾（光环扩散、火花落下），时长和原版法术相近，不要满屏闪。

---

## 10. 音效制作规范

所有音效都在 `src/sfx/gen_sfx.py` 里用 numpy 从零合成。不采样原版或任何外部音频。

### 10.1 流程
1. **写合成函数**，用装饰器登记名字：
   ```python
   @snd('my_sound')
   def _():  # 一句话描述听起来是什么（例：快速的电击"pew"，外面裹一层噼啪声）
       return reverb(mix(...), size, wet, tail)
   ```
2. **生成试听**：`py -3 src/sfx/gen_sfx.py build/sfx my_sound`，只生成指定的几个；不带名字就全部生成。
   - 格式是 44.1kHz、16 位、单声道 WAV。
   - 输出时会先做峰值归一化（`norm`，峰值 0.8）。
3. **DLL 里播放**：`SfxPlay("my_sound", 增益, 音高, 随机音高)`，例如 `SfxPlay("spark", 0.6, 1.0, 0.1)`。
   - 同一个音效 25ms 内不会重复播放。
   - 名字写错了会在日志里出现 `SFX: no sound '名字'`。
4. **完整构建**（`sh build.sh`）会把音效生成到 `DredMod/sfx/`。只想更新音效时，生成到 `build/stage/DredMod/sfx` 再 deploy 也可以。

### 10.2 风格规则
- **可用的积木**：
  - 振荡器：sine、saw、square、tri、fm、noise、sweep。
  - 包络：env_exp、env_adsr、env_lin。
  - 滤波：lowpass、lp2、highpass、bandpass、svf_band。
  - 效果：drive、comb、reverb、echo。
  - 乐器：bell、chime、pluck、pad_voice、choir、whoosh、crackle、thump、sparkle、gliss、tick、metal。
  - 音高：用 `N(midi)` 把 MIDI 音符号换成频率。
- **按角色定音色**：

  | 角色 | 音色 |
  |---|---|
  | 圆 | 钟声、合唱、竖琴 |
  | 焰 | 钟表齿轮、滴答、枪械金属声 |
  | 菲特 | 噼啪电流、短促雷击（不要长的隆隆尾音） |
  | 奈叶 | 厚重的魔力炮、上行的琶音 |
  | 魔女 | 失谐的低音嗡鸣、玻璃碎裂、低语 |

- **要贴合原游戏**：原版音效短、干、复古。普通命中和开关类控制在 0.1–0.4 秒；大招最多 1–2 秒。混响适量，不要盖过游戏音乐。
- **响度**：`sfx.cpp` 会把每个片段按最响 100ms 的 RMS 自动归一到 `[Sound] Loudness`（默认 0.10），所以不用手动调音量。但高频刺耳的声音要用 lowpass 压一压。
- **用户反馈过的**：雷击要清脆、不要长的隆隆声；音效整体不能比原版响。

---

## 11. 测试规范

- **每个改动都要有可验证的证据**：
  - 优先写一个自动测试脚本 `tests/xxx.txt`（命令见第 5 节）。
  - 在代码里加 `DLog(...)` 打印关键数值（例如伤害倍率、状态、等级），然后到 log 里用 grep 查。
- **测试脚本的模板**：
  ```
  timeout 200
  load
  wait 60
  unpause
  （设置：rank / kitrank / magic / wpngive / rat / rathp ...）
  （动作：cast / wpnattack / kittog ...）
  wait 120
  unpause
  （记录：kitlog / magiclog / classrank / ifind / dumparr / shot 名字）
  quit
  ```
- **看结果**：截取本次运行的日志（命令在第 5 节），`grep "AT:\|你的DLog前缀"`；截图用 Read 工具打开查看。
- **UI 改动要截图**：
  - 职业树：先 `exp`、`click 1060 227`，再 `hudvar 1007 1` 打开。
  - 鼠标悬停前先 `click` 一次，再 `mouse x y`，然后 `shot`。
- **回归**：大改后跑一遍 `tests/final1.txt`、`tests/spells.txt`、`tests/forms.txt`，确认日志里没有新的 GML 报错。用 `trace 1` 可以看到报错时的调用栈。
- **自动测试测不了的**（角色移动、商店、实际手感），在回复里明确列出来，请用户进游戏确认。不要宣称已经验证过。
- **临时测试脚本**用完就删，或者改成有意义的名字留下。

---

## 12. 代码风格（照着现有代码写）

### 12.1 C++（`src/dll/`）
- C++17，i686，用 `-Wall` 编译。不用异常，不用 RTTI，不引入新的第三方库（只有 MinHook）。
- **一个系统一个文件**：Wpn* 在 `weapons.cpp`，Kit* 在 `kits.cpp`，Adv* 在 `advanced.cpp`，Magic* 在 `magic.cpp`，Fx* 在 `fx.cpp`，Sfx* 在 `sfx.cpp`，Status* 在 `status.cpp`。对外的函数名带上这个前缀。
- **命名**：

  | 前缀 | 用途 |
  |---|---|
  | `s_` | 文件内的静态变量 |
  | `c_` | 从 config.ini 读出的配置值 |
  | `g_` | 跨文件的全局变量 |
  | `k` 开头的大驼峰 | 常量表（`kKits`、`kW`） |
  | `V_` | 实例变量号的 enum 常量 |
  | `C_` | 职业 id |
  | `ST_` | 状态 |
  | `K_` | 颜色 |

- **跨文件调用**：常见写法是在使用的地方就地写 `extern` 声明（例如 `{ extern double KitDamageMul(...); ... }`），不建公共头文件。**声明要放在使用之前**，这里踩过编译错误。
- **钩子写法**：`DECL_HOOK(Name)` 或者 `static RValue* __cdecl h_X(void* self, void* other, RValue* res, int argc, RValue** args)`，再调用原函数 `o_X(...)`。
  - 先检查参数的个数和类型：`(v->kind & 0xFFFFFF) == VALUE_REAL`。
  - 不要原地修改调用者传进来的 RValue，要复制一份再改（参见 Damage 钩子）。
- **失败安全**：所有查找（FindScript、NanohaSprite、InstVar、GGet）都要判空。失败时写一次日志就跳过，不能崩溃，也不能刷屏（用 `static int n; if (n++ < 20)` 限制次数）。
- **日志**：
  - `Log()` 记重要事件（启动、定义、失败降级），总是会写。
  - `DLog()` 记调试细节。每帧都会触发的日志一定要限频。
  - 日志前缀统一用 `WPN:`、`KIT:`、`ADV:`、`MAGIC:`、`SFX:`、`AT:`。
- **数值**：
  - 用户可能想调的数放进 `config.ini`。用 `Cfg(ini, 段, 键, 默认, 最小, 最大)` 或 `GetPrivateProfile*` 读，并做范围钳制。
  - 技能的平衡数值改了以后，要同步改技能描述文本，以及 `docs/平衡表.md`。
- **注释**：用英文写。说明"为什么"和游戏的隐藏规则（例如"变量 1210 每帧会被覆盖，所以挂 GetSpeed"），不要复述代码在做什么。
- **格式**：4 空格缩进；短的 if 和 for 可以写在一行。保持和周围代码一样紧凑，单个函数不要拆成很多小文件。

### 12.2 文本
- **新技能**：
  - 在 `features.cpp` 的 `kAbils` 里写英文的名字、描述、rank1、rank2。
  - 在 `src/lang/CN@Ability_Strings.ini` 加同名小节，写中文的 name、description、rank1、rank2。德文 `DE@` 可以先放英文占位。
- **格式**：
  - 描述里用 `#` 换行；数值写成 `60%INT`、`x1.5`、`+20%`。
  - 不要用字体里缺的字符（「·」、全角引号等）。
  - 描述要和实际数值一致，用户会逐条核对。
- **原生提示框**：新增的提示一律调用游戏原生的提示框（`GenerateAbilityTooltip`，或者原版的绘制路径），不要自己画框。

### 12.3 Python（美术 / 音效）
- 一个贴图或一个音效对应一个函数，前面写一行注释描述外观或听感。
- 保持可重复生成：随机数用固定种子（音效用 `rng = default_rng(20261205)`）。不要依赖外部文件，原版参考图只用来做 preview 对比。

---

## 13. 新增一个角色（职业）的完整流程，以及所有玩家能看到的东西

以"新增一个魔法少女分支 X"为例。照这个清单逐项做，漏掉任何一项，玩家就会看到空白图标、英文占位或者错位。

### 13.1 先分配 id（最容易出错）
- **已用的 id**：
  - 职业：63、108–137（120–131、135–137 是伴随职业；132 沙耶香、133 人鱼的魔女、134 圆环使者）。
  - 技能：194–196、303–397（380–397 为沙耶香/人鱼魔女/圆环使者 18 个技能）。
  - 专属武器物品：306–310（310 为西洋军刀，物品上限 `-311.0`）。
  - 贴图索引：950–1039（`gen_art.py` 共 90 个贴图，含无尽尖塔 4 套 `1036–1039`，图集页 1024×1024）。
- **id 上限**：`main.cpp` 里的 `CapsInit(138, 398)` 设定职业循环 < 138、技能循环 < 398。
  - 新 id 超出这个范围时，要把这两个数改大，改成最大 id + 1；
  - 并确认 `caps.cpp` 的日志打印 `CAPS: class loops < N, ability loops < M`，不能出现 `unexpected bytes`。
- **确认是空位**：新 id 必须是原版的空位。用 `tests/dump.txt` 或 `ifind` / `getstr` 确认那一行是 `UninitialisedStringID` 或越界。`IsPlaceholder` 检查不过时会自动降级并写日志，要看日志确认。
- **一个分支需要**：主职业 1 个 id + 3 个技能 id；如果要第二排技能，再加伴随职业 1 个 id + 3 个技能 id。

### 13.2 代码（`src/dll/`）
1. **`features.cpp`**：
   - 在 enum 里加 `C_X = 新id`。
   - 在 `kClasses` 里加一行 `ClassDef`，字段依次是：
     - `{id, 模板职业, rank(1 = 分支, 2 = 进阶), 前置职业, 分支序号, 开局可选,`
     - `key, 英文名, 5 字符代码, 英文描述, {技能×3}, {各技能最高等级 例如 2,2,1}, 职业图标贴图名, 职业点(5), 成长字段, 成长量}`
     - 职业点要等于各技能最高等级之和，这样正好点满。
   - 在 `kAbils` 里为 3 个技能各加一行 `AbilityDef`：
     - `{id, 模板技能, key, 英文名, 描述, rank1, rank2, -1, -1, 冷却秒, custom}`
     - `custom = true` 表示效果由 DLL 实现；`false` 表示复用模板技能的脚本。
     - 技能 id ≥ 303 时，图标帧号会自动按 id 推算（见 13.3），所以前两个 `-1` 保持不变。
   - 被动技能：在 `DefineClass` 里给 `GSetReal(G_CLASS, 14 + i, ...)` 那一行的被动列表加上新 id。
   - 第二排技能：在 `kComp` 里加 `{C_X, 伴随职业id, {技能×3}}`；同时在 `kits.cpp` 的 `kKits` 里加 `{技能, C_X, 槽位}`。
2. **`IsMagicalGirlBranch`**（`features.cpp`）：如果 X 是分支，把它加进去，这样魔女化 / 半魔女化会把它当作前置条件。
3. **互斥 / 前置条件**：在 `main.cpp` 的 `EligableForClass` 钩子里加规则，参照已有的 um / dh / kg / hl。
4. **技能效果**：
   - 主动技能写在 `mgspells.cpp`（参照已有技能：入口 switch、伤害用 `DealDamage`、状态用 `StatusApply`）。
   - 开关 / 被动写在 `kits.cpp`（`KitTick` / `KitDamageMul` / `KitIncoming`）。
   - 有职业整体效果的写在 `advanced.cpp`。
5. **特效**：
   - 施法魔法阵在 `fx.cpp`：`Family(ab)` 决定用哪族魔法阵；需要新的一族时，在 `kFam` 里加，并在 `circles.py` 画对应的阵。
   - 技能本身的特效用 Fx* 接口组合，规范见第 9.3 节。
6. **音效**：每个技能至少一个起手音效，开关技能要有 on / off 音效。规范见第 10 节，播放时调用 `SfxPlay`。
7. **相关系统**：
   - 专属武器：`weapons.cpp` 的 `kW`，以及 `Owns(p, C_X)` 的进化判断。
   - 使魔外观：`familiar.cpp` 里按分支选使魔。
   - 自动施法和改键：通常不用改，新技能会自动出现在列表里；要确认一下。

### 13.3 图标与美术（`src/art/`）——玩家看到的部分
| 东西 | 在哪里画 | 规格 | 怎么关联 |
|---|---|---|---|
| 职业图标（职业树、开局菜单） | `class_icons_v4.py` 新写 `ci_x`，并在 `gen_art.py` 的 SPRITES 追加 `("mg_icon_x", (0,0), [ci_x], "caster_icon_spr")` | 13×16 白色剪影，参照原版 caster_icon_spr | ClassDef 的 icon 字段填 `"mg_icon_x"` |
| 技能图标 16×16 | `icons_v4.py` 写 `i_x_*`，并按 id 顺序加进 `ICONS` | 分层发光图形，5 级梯度，见第 9.2 节 | 帧号由 id 自动推算：303–335 → 帧 id-303，≥336 → 帧 id-302（帧 33 是星光破坏者）。**`ICONS` 列表的顺序必须和 id 一一对应**，中间不能空也不能错位 |
| 咏唱图标 8×8 | 由同一个 `ICONS` 自动生成小尺寸 | 同上 | 同上 |
| 第二排技能图标 | 同样在 `ICONS` 里（id 344 起） | 同上 | 同上 |
| 新的角色主色 | 在 `icons_v4.py` 的 `RAMPS` 里加一组 5 级颜色 | 由暗到亮 | 图标层里引用梯度名 |
| 施法魔法阵 | `circles.py`（`CIRCLE_SPRITES`） | 64×64，原点 (32,32) | `fx.cpp` 的 `kFam` / `Family` |
| 飞弹、光束、粒子 | `fx2.py`（`FX2_SPRITES`）、`circles.py`（`PARTICLE_SPRITES`） | 和对应原版贴图同尺寸同原点 | `NanohaSprite("名字")` 或在 `vfx.cpp` 里替换 |
| 使魔 | `familiars.py`（`FAMILIARS`） | 原点 (9,17)，4 帧，模板 human_spr | `familiar.cpp` |
| 角色换装外观 | `girls.py`（`GIRL_NAMES`） | 原点 (8,15)，21 帧，和人类贴图同布局 | `girl.cpp` |
| 专属武器 | `weapons.py`（`WEAPON_SPRITES`） | 见第 9.2 节 | `weapons.cpp` 的 `kW` |

- 所有新贴图都只能追加到 SPRITES 的末尾。
- 画完运行 `py -3 src/art/gen_art.py`，检查 `build/art/preview.png` 和 `build/art/frames/`；然后 `sh build.sh`，再 `sh tools/deploy_test.sh`。

### 13.4 文本（`src/lang/`）——玩家看到的部分
- `CN@Class_Strings.ini` 加 `[Key]` 小节：`name="中文名"`，`description="背景一句#玩法一句#前置/互斥条件"`。
- `CN@Ability_Strings.ini` 为每个技能加 `[Key]` 小节：`name`、`description`、`rank1`、`rank2`（最高 1 级的技能不写 rank2）。
- `DE@*.ini` 同样加上，可以先放英文。
- 规则：
  - 用 `#` 换行；数值要和代码一致；写清楚前置和互斥条件。
  - 不要用字体里缺的字符。
  - 角色名用常见的中文译名（例如"鹿目圆"、"晓美焰"）。

### 13.5 职业树位置
- 职业树由原版的 `DrawClassAndChildren` 按前置关系（字段 18）递归绘制：分支挂在魔法少女下面，进阶职业挂在对应分支下面。
- 例外：魔女化 / 半魔女化在 `tree.cpp` 里被特殊安排到魔法少女下方的左列。
- 有第二排技能的职业，卡片会变高，下面画 3 个第二排技能的图标（`tree.cpp` 的六格卡片）。
- 职业树放不下时，要在 `tree.cpp` 调整布局。改完必须截图确认：
  ```
  exp
  click 1060 227
  hudvar 1007 1
  wait 30
  shot tree_x
  ```
  还要悬停到每个新图标上截图，确认提示框是原生样式、内容正确。

### 13.6 验收清单（做完逐条确认，截图 / 日志为证）
1. 日志：`LANG:` 行里的类数 / 技能数增加了；没有 `not free`、`unexpected bytes`、`SFX: no sound`、GML 报错。
2. 职业树：新职业的位置正确；职业图标、技能图标、第二排技能图标都显示了（不是空白或错图）；悬停提示是中文且数值正确。
3. 学习：满足条件时能学，不满足时学不了（互斥规则正确）；学完后原有职业不会被替换。
4. 施法：每个技能用 `cast <id>` 测一遍。有命中、伤害数值合理、魔法阵和特效出现、音效响起（日志里没有 `SFX: no sound`）。
5. 存读档：学了新职业以后存档（用 `save` 命令，测完删掉 `dredmodtest`），读档后职业和等级都还在。
6. 构建、部署、提交 git，然后告诉用户可以用 `play_mod.bat` 进游戏体验，并列出自动测试没覆盖到的部分。

### 13.7 其他玩家能看到的东西（改动时别忘了）
- **Buff 栏图标与提示**（`buffui.cpp`）：新的状态或开关要有图标和中文提示。
- **污浊槽及其提示**（`magic.cpp`）：形态相关的文本。
- **改键页的按钮名**（`girlkeys.cpp`，文本键 `key_*`）。
- **玩家看得到的文字**：要么写进语言文件，要么用 `ModText(key, fallback)` 取中文。`magic.cpp` 里的 `Announce()` 只写日志，玩家看不到。
- **开局菜单**：只有 `startable = 1` 的职业会出现；描述里写明开局加成。
- **物品名称和描述**（`weapons.cpp` 的 `SetText`）：中文直接写在代码里，英文写在 field 32。
- **所有新提示框**都要用原生样式，不要自己画框。
