# Dredgers 魔法少女模组：开发交接文档

## 1. 项目目标与当前状态

**目标**：给 Dredgers（GameMaker Studio 1.4 YYC 编译的原生 exe）加一套魔法少女职业树。内容包括新职业、新技能、新武器、美术、音效和中文文本。实现方式是代理 DLL 加 GML 运行时钩子，原版 exe 不改。

**已完成的模块**：
- **加载链**：用 `d3dx9_43.dll` 代理 DLL 把 data.win 重定向到模组版（加了新贴图）；用 MinHook 挂 GML 脚本。
- **职业树**：
  - 魔法少女（开局职业）。
  - 四个分支：奈叶、圆、焰、菲特。
  - 魔女化 / 半魔女化（两者互斥）。
  - 进阶职业：究极圆、恶魔焰、救济的魔女、胡桃夹子的魔女、Exceed、Sonic。
  - 每个职业还有一个"伴随职业"，提供第二排 3 个技能（kits）。
- **技能**：
  - 约 60 个主动、开关、被动技能，大多由 DLL 自己实现（`mgspells.cpp`、`kits.cpp`、`advanced.cpp`）。
  - 状态系统（`status.cpp`）：麻痹、时停、减速、侵蚀、诅咒等。
  - 使魔（`familiar.cpp`）。
- **能量 / 污浊系统**（`magic.cpp`）：
  - 污浊槽、魔女形态、半魔女形态、永久魔女。
  - 能量上限受 CON、ENG、INT 影响。
- **专属武器**（`weapons.cpp`，物品 id 306–309）：
  - 旭日之心（法杖）、玫瑰之弓、时之盾、雷光战斧。
  - 雷光战斧有三形态：镰刀、双剑（轮流挥动）、斩舰刀。
  - 除盾牌外都是双手武器。
  - 无法出售，遗失后会回到背包。
  - 伤害按 75% ENG + 25% INT 计算；战斧另加 STR、DEX、SPD 各 15%。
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

**最近一轮（2026-12-05）的改动**：

| 改动 | 实测情况 |
|---|---|
| 三形态都是双手武器，形态之间差别拉大 | 已构建 |
| 双剑轮流挥动 | 已构建 |
| 弓箭命中触发特效 | 日志确认 |
| 移速被动改为挂 `GetSpeed` | 日志确认 ×1.25 |
| 时之盾恢复原版 DEF 加成，修好格挡 | 字段已确认 |
| 魔女化 二级：伤害 ×1.7、污浊积累 ×1.3 | 已构建 |
| 半魔女化 二级：伤害 ×1.3、每 5 次命中扣 1 生命、污浊低于 15% 才解除 | 已构建 |
| 时间回溯、无尽轮回重做 | 已实测 |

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
   - Axel Fin、闪击开关、音速状态的实际移速变化。
   - 免疫减速是否生效。
   - 商店里专属武器是否不可出售。
   - 双手武器的显示。
   - 双剑轮流挥动的副手贴图位置。
   - 时间回溯的传送。
   - 时之盾修好后的格挡数值。
2. **伤害类被动**（共鸣、Exceed / Sonic 被动、kits）：读等级的逻辑已核对，能正确读出已学等级（实测 dump 数组 485）。用户反馈"没效果"可能发生在修复以前，需要再实测一次。可以给 `Damage` 钩子加一行倍率日志，用 `kits_pas.txt` 加真实等级复测。
3. **魔女化 / 半魔女化二级**：刚实现，未跑形态测试（可用 `tests/forms.txt`）。
4. **提示框**：
   - 用户要求"所有新提示都照搬原生提示"。职业树已改好。
   - 其他自制提示（Buff 栏、污浊槽 gaugetip、武器）是否还在用自制样式，需要逐个检查，都改成 `GenerateAbilityTooltip` 或原版的绘制方式。
5. **清理**：
   - `tree.cpp` 里的 `TreeTipGui` 已停用，可以删掉。
   - 删除前要测：`main.cpp` 里每次命中打印的 "HIT:" 调试日志改成只在调试模式输出。
6. **平衡**：三形态和魔女的数值见 `docs/平衡表.md`，要跟着用户反馈调。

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
