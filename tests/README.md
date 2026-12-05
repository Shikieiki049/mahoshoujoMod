# 自动测试

不需要键鼠，也不抢焦点：游戏以最小化方式启动，由 DLL 读取 `DredMod\autotest.txt` 逐行执行，跑完自动退出。

```powershell
powershell -ExecutionPolicy Bypass -File tools\autotest.ps1 -Script tests\spells.txt
```

- `-Save`：选择 `work\testsaves\` 下的测试存档，默认 `mg_witch_lv4`。运行前会备份你自己的 autosave，跑完再还原。
- 输出 `AT:` 开头的结果行。完整日志在 `work\test\DredMod\log.txt`。
- 支持的命令见 `src\dll\autotest.cpp` 文件开头。

## 脚本一览

| 脚本 | 内容 |
|---|---|
| `spells.txt` | 每个技能施放一次，统计命中、伤害、回复 |
| `forms.txt` | 普通 / 魔女化 / 半魔女化三种形态下全部魔法少女技能，以及 2 级神圣砲击从光弹追加砲击 |
| `rank2.txt` | 2 级附带咒语与施法特效（普通、魔女化） |
| `permanent.txt` → `permanent_load.txt` | 污浊槽满变永久魔女（种族、治疗减半），存档后读档检查状态。会在存档目录建一个 `dredmodtest` 存档 |
| `tree.txt` | 打开职业树并悬停技能截图（截图在 `%LOCALAPPDATA%\Dredgers\DredMod\`） |

## 新增调试命令

| 命令 | 作用 |
|---|---|
| `rank N` | 之后施法用的技能等级 |
| `power N` | 之后施法用的威力（原版 = INT） |
| `magic 百分比 形态` | 设置污浊（占上限的百分比）和形态：0 普通 / 1 魔女 / 2 半魔女 |
| `magiclog` | 记录污浊、形态、生命 |
| `ownwitch 1` | 视为已学魔女化（测试永久魔女） |
| `save 名字` | 用游戏自己的流程存档（不要用 autosave，以免覆盖） |
| `click x y` / `mouse x y` | 在 1280×720 GUI 坐标点击 / 悬停（窗口在屏幕外，光标是模拟的） |
| `hudvar 槽位 值` | 设置 HUD 实例变量，`hudvar 1007 1` 打开职业树 |
| `shot 文件名` | 截图 |
| `trace 1` | 开启 GML 调用追踪：报错时记录正在执行的脚本 / 事件 |
| `fonts` | 列出游戏字体 |
| `setupmg` | 以魔法少女身份执行开局脚本（玩家需为 1 级，可先 `setvar 1016 1`），测试见 `setupmg.txt` |
| `menuvar 槽位 值 帧数` | 强制 Menu 变量（可同时 4 个）；`menuvar 1165 1 400` 打开按键绑定页 |
| `menulog 槽位...` | Menu 变量变化时写日志 |
| `girlbind 0/1` | 相当于点击按键绑定页上的「换装 / 装备显示」按钮 |
| `girldress` / `girlgear` | 相当于按下换装 / 装备显示键 |

用户开着全屏时，用 `sh tools/at_win.sh tests/xxx.txt [-NoSave]` 以 1280×720 窗口模式跑，跑完自动还原全屏设置。
模拟的键鼠输入进不了游戏的 keyboard_check / mouse_check（主菜单点击也无效），按键和点击要靠真人测试。
