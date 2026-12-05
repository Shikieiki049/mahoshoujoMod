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
- 7 个以上新职业，约 75 个新技能；
- 4 把专属武器；
- 能量 / 污浊 / 魔女化系统；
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
- `docs/平衡表.md`、`docs/伤害表.md`：数值。
- `research/技术可行性报告.md`：最初的逆向报告。
- `tests/README.md`：自动测试说明。

---

## 8. 当前状态与待办（2026-12-05，接手后先做第 1、2 条）

**最近完成的**：
- 三形态都是双手武器，形态差别拉大；双剑轮流挥动。
- 弓箭命中触发特效；移速改用 GetSpeed 钩子。
- 盾恢复 DEF 加成，修好格挡；盾的描述补上了伤害数值。
- 魔女化 / 半魔女化二级效果。
- 时间回溯、无尽轮回重做；INT 减冷却。
- 音效响度归一化；职业树改用原生提示框。

**待办**（按优先级）：
1. **请用户进游戏确认**（自动测试测不了）：
   - 移速开关（Axel Fin 344、闪击 377、音速状态）的实际效果，免疫减速。
   - 商店里专属武器是否不可出售。
   - 双手武器的显示。
   - 双剑轮流挥动时副手贴图的位置。
   - 时间回溯的传送。
   - 时之盾修好后的格挡数值。
2. **伤害类被动**（共鸣 304、Exceed / Sonic 被动、kits）：读等级的逻辑已核对正确。用户之前反馈"没效果"，需要再验证一次。
   - 做法：在 `Damage` 钩子里临时打印每一步的倍率，用真实等级（`kitrank 0`）加 `classrank` 跑一次测试。
3. **魔女化 / 半魔女化二级**：刚实现，未跑测试。用 `tests/forms.txt` 测，再加一个用二级存档或 `setrank` 的场景。
4. **提示框统一成原生样式**：检查 Buff 栏、污浊槽（gaugetip）、武器提示等是否还在用自制样式。
5. **清理**：
   - 删掉 `tree.cpp` 里已停用的 `TreeTipGui`。
   - `main.cpp` 里每次命中打印的 `HIT:` 日志改成只在调试模式输出。
   - 删掉临时测试脚本 `tests/cr.txt`、`tests/sh2.txt`。
6. **平衡**：根据用户反馈调整，数值写进 `config.ini` 或 `docs/平衡表.md`。
