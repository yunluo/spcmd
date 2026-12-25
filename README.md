# SPCMD - System Power Command Tool

SPCMD是一个功能强大的Windows系统命令行工具，提供了多种系统管理和用户交互功能。

## 版本

**当前版本: 7.9.1.0**

## 功能特性

## 命令接口全集（表格形式）

下面以表格形式列出 `spcmd` 的主要命令、必需项、常用选项与备注，便于查阅与脚本集成。

| 命令 | 必需项 | 常用选项 | 备注 |
|---|---|---|---|
| `screenshot` | 无 | <code>--save=path&#124;base64</code>, <code>--format=png&#124;bmp&#124;jpg</code>, <code>--quality=1-100</code>, <code>--base64=file</code> | 不带参数时保存为 `screenshot.jpg`；`--save=base64` 输出含 data URI 的 Base64 文本 |
| `shortcut` | <code>--target</code> | <code>--name</code>, <code>--desc</code>, <code>--icon</code>, <code>--workdir</code> | 创建桌面快捷方式 |
| `autorun` | <code>--target</code>（创建）或 <code>--name</code>（移除时推荐） | <code>--name</code>, <code>--args</code>, <code>--workdir</code>, <code>--remove</code> | `--remove` 根据 `--name` 或 `--target` 移除自启项 |
| `infoboxtop` | <code>--message</code>, <code>--title</code> | 无 | 在顶部显示信息窗口 |
| `qboxtop` | <code>--message</code>, <code>--title</code>, <code>--program</code> | 无 | 确认后执行 `--program` |
| `window` | <code>--text</code> | <code>--title</code>, <code>--width</code>, <code>--height</code>, <code>--fontsize</code>, <code>--bgcolor</code>, <code>--textcolor</code>, <code>--bold</code>, <code>--modal</code>, <code>--nodrag</code>, <code>--onclick</code>, <code>--encoding=utf8&#124;gbk&#124;big5&#124;auto</code> | `--onclick` 可执行点击确认后的命令 |
| `process` | 视 <code>--action</code> 而定（<code>run</code> 需 <code>--exec</code>; <code>check</code>/<code>kill</code> 可用 <code>--name</code> 或 <code>--pid</code>；<code>check</code> 额外支持 <code>--keyword</code>） | <code>--action=run&#124;check&#124;kill</code>, <code>--exec</code>, <code>--name</code>, <code>--keyword</code>, <code>--pid</code>, <code>--workdir</code> | `check` 找到返回退出码 0，未找到返回 1；`--keyword` 仅用于 check，不支持 kill |
| `task` | <code>--name</code>, <code>--exec</code>（创建） | <code>--trigger=daily&#124;weekly&#124;monthly</code>, <code>--starttime=HH:MM</code>, <code>--startdate=YYYY-MM-DD</code>, <code>--remove</code> | `--remove` 删除任务 |
| `restart` | <code>--path</code> | <code>--workdir</code> | 重启指定进程 |
| `kill_restart` | <code>--pid</code>, <code>--path</code>, <code>--app-dir</code>, <code>--staging-dir</code> | <code>--tmp-dir</code>, <code>--workdir</code>, <code>--log</code>, <code>--wait-timeout</code>, <code>--no-restart</code> | 等旧进程退出(超时强杀)→切换 app 目录→启动新进程→清理；退出码区分阶段 |
| `notify` | <code>--title</code>, <code>--message</code> | <code>--icon=info&#124;warning&#124;error</code>, <code>--timeout=1-60</code> | 系统通知 |
| `config` | <code>--file</code> | <code>--action=get&#124;set&#124;del</code>, <code>--section</code>, <code>--key</code>, <code>--value</code> | 示例：`spcmd config --file=app.ini --action=set --section=User --key=Name --value=Alice` |
| `tray` / `floating` | 无（默认监控 python.exe） | <code>--process</code>, <code>--title</code>, <code>--icon</code>, <code>--path</code>, <code>--menu="name,command"</code> | `--menu` 可重复；若提供 <code>--path</code> 则从路径提取图标/名称 |
| `timesync` | 无 | <code>--server=ntp_server</code> | NTP时间同步，需要管理员权限 |
| `ipc` | <code>--port</code>, <code>--value</code> | <code>--host</code> | TCP Socket发送数据 |
| `getenv` | <code>环境变量名</code>（位置参数） | 无 | 获取环境变量值 |
| `get_hwnd_by_exe` | `<exe_name>`（位置参数） | 无 | 输出匹配的窗口句柄（十六进制），找到返回 0，未找到返回 1 |

---


- **屏幕截图**: 捕获屏幕截图并保存为多种格式
- **快捷方式创建**: 创建桌面快捷方式
- **开机自启配置**: 配置程序开机自动启动
- **信息弹窗**: 显示各种类型的信息弹窗
- **自定义窗口**: 创建具有高级功能的自定义窗口（支持点击确认后执行命令）
- **程序执行**: 执行应用程序并指定工作目录
- **计划任务**: 创建Windows计划任务
- **进程重启**: 重启指定的进程
- **系统通知**: 显示系统通知
- **配置文件管理**: 管理INI配置文件（支持UTF-8 BOM编码）
- **进程管理**: 检查和终止系统进程
- **系统托盘图标**: 创建系统托盘图标
- **浮动图标**: 创建浮动图标监控进程
- **时间同步**: 通过NTP同步系统时间
- **TCP通信**: 通过TCP Socket发送数据
- **环境变量**: 获取环境变量值

## 安装

```bash
# 克隆项目
git clone git@gitee.com:yunluo/spcmd.git

# 使用构建脚本编译
build_final.bat
```

## 使用方法

### 基本语法
```bash
spcmd <command> [parameters]
```

> **输出可见性**：交互式运行（未重定向输出）时，命令输出会附加显示到调用它的控制台；输出重定向到文件/管道（脚本用法）行为不变。`window`/`tray`/`floating` 为常驻命令，进入消息循环后会自动脱离控制台，不随控制台关闭而退出。

### 主要命令

#### 屏幕截图
```bash
spcmd screenshot [--save=path|base64] [--format=png|bmp|jpg] [--base64=file] [--quality=value]
```

参数说明:
- `--save=path` - 保存截图到指定路径，默认保存为当前目录的 screenshot.jpg
- `--save=base64` - 将截图以 Base64 编码文本输出到控制台
- `--format=png|bmp|jpg` - 保存格式，默认为 jpg
- `--base64=file` - 保存为 Base64 编码数据到指定文件
- `--quality=value` - 图片质量（1-100），默认为 100；小于100时会等比缩小图像尺寸以减小文件大小（对所有格式生效）

示例:
```bash
# 默认截图，保存为 screenshot.jpg
spcmd screenshot

# 保存到指定路径
spcmd screenshot --save=C:\screenshots\screen.png

# 输出 Base64 到控制台
spcmd screenshot --save=base64

# 指定格式为 png
spcmd screenshot --format=png

# 指定格式为 jpg
spcmd screenshot --format=jpg

# 保存为 Base64 文件
spcmd screenshot --base64=screenshot.b64

# 指定图片质量
spcmd screenshot --quality=80

# 组合使用参数
spcmd screenshot --save=screen.jpg --format=jpg --quality=90
spcmd screenshot --save=base64 --format=jpg --quality=90
```
> 需要自己加：data:image/jpeg;base64,
#### 创建快捷方式
```bash
spcmd shortcut --target=path [--name=name] [--desc=description] [--icon=iconpath] [--workdir=dir]
```

参数说明:
- `--target=path` - 目标程序路径（必需）
- `--name=name` - 快捷方式名称，默认为程序名称
- `--desc=description` - 快捷方式描述
- `--icon=iconpath` - 图标路径
- `--workdir=dir` - 工作目录

示例:
```bash
spcmd shortcut --target=C:\Windows\notepad.exe
spcmd shortcut --target=C:\Windows\notepad.exe --name=Notepad --desc=Open Notepad program
```

#### 开机自启配置
```bash
spcmd autorun --target=path [--name=name] [--args=args] [--workdir=dir] [--remove]
```

参数说明:
- `--target=path` - 目标程序路径（必需）
- `--name=name` - 任务名称，默认为程序名称
- `--args=args` - 程序参数
- `--workdir=dir` - 工作目录
- `--remove` - 移除自启配置

示例:
```bash
spcmd autorun --target=C:\MyApp\myapp.exe
spcmd autorun --target=C:\MyApp\myapp.exe --name=MyApp --args="/silent" --workdir=C:\MyApp
spcmd autorun --target=C:\MyApp\myapp.exe --remove
```

#### 信息弹窗
```bash
spcmd infoboxtop --message=message --title=title
spcmd qboxtop --message=message --title=title --program=command
```

参数说明:
- `--message=message` - 要显示的消息文本（必需）
- `--title=title` - 弹窗标题（必需）
- `--program=command` - 确认后要执行的程序（qboxtop必需）

示例:
```bash
spcmd infoboxtop --message="Hello World" --title="Greeting"
spcmd qboxtop --message="Do you want to run the calculator?" --title="Question" --program="calc.exe"
```

#### 自定义窗口
```bash
spcmd window --text=message [--title=title] [--width=width] [--height=height] [--fontsize=size] [--bgcolor=color] [--textcolor=color] [--bold] [--modal] [--nodrag] [--onclick=command] [--encoding=utf8|gbk|big5|auto]
```

参数说明:
- `--text=message` - 窗口显示文本（必需）
- `--title=title` - 窗口标题，默认为"SYSTEM INFORMATION"
- `--width=width` - 窗口宽度（像素），默认为600，范围100-2000
- `--height=height` - 窗口高度（像素），默认为400，范围100-2000
- `--fontsize=size` - 字体大小，默认为18，范围8-72
- `--bgcolor=color` - 背景颜色，可以是颜色名称（white,black,red,green,blue,yellow,cyan,magenta,gray,orange,purple,pink,lightblue,lightgreen,lightgray）或RGB值（r,g,b），默认为白色
- `--textcolor=color` - 文字颜色，可以是颜色名称或RGB值，默认为黑色
- `--bold` - 设置文本为粗体
- `--modal` - 设置窗口为模态窗口（阻塞其他窗口直到关闭并启用强制交互）
- `--nodrag` - 禁止窗口拖拽
- `--onclick=command` - 点击确认按钮后执行的命令
- `--encoding=type` - 文本编码：utf8, gbk, big5, auto（默认：utf8）。注意：命令行参数始终以UTF-8解码，通常保持默认utf8即可；gbk/big5仅当窗口内文本确实为对应编码时使用

示例:
```bash
spcmd window --text="Hello World"
spcmd window --text="Line 1\nLine 2\nLine 3呃呃呃" --title="Multi-line Text版本" --width=500 --height=300
spcmd window --text="Red background window" --bgcolor=red --fontsize=20
spcmd window --text="Blue text on yellow background" --bgcolor=yellow --textcolor=blue
spcmd window --text="Bold text example" --bold
spcmd window --text="Modal window with forced interaction" --modal
spcmd window --text="你好，世界！" --fontsize=24
spcmd window --text="你好，世界！" --textcolor=blue
spcmd window --text="确认后打开计算器" --onclick="calc.exe"
spcmd window --text="确认后执行备份" --onclick="backup.bat"
```

#### 程序执行
```bash
spcmd process --action=run --exec=command [--workdir=working_directory]
```

参数说明:
- `--action=run` - 执行程序的操作
- `--exec=command` - 要运行的应用程序及可选的命令行参数（必需）
- `--workdir=working_directory` - 应用程序的工作目录

示例:
```bash
spcmd process --action=run --exec=calc.exe --workdir="C:\Windows\System32"
spcmd process --action=run --exec="notepad.exe test.txt" --workdir=C:\temp
```

#### 计划任务
```bash
spcmd task --name=task_name --exec=program_path [--trigger=daily|weekly|monthly] [--starttime=HH:MM] [--startdate=YYYY-MM-DD]
```

参数说明:
- `--name=task_name` - 任务名称（必需）
- `--exec=program_path` - 要执行的程序（必需）
- `--trigger=schedule` - 触发器类型：daily, weekly, monthly（默认：daily）
- `--starttime=HH:MM` - 开始时间（24小时格式，默认：09:00）
- `--startdate=YYYY-MM-DD` - 开始日期（默认：今天）- 仅在Windows Vista及更高版本上可用

示例:
```bash
spcmd task --name="Daily Backup" --exec="C:\Windows\system32\cmd.exe" --trigger=daily
spcmd task --name="Weekly Cleanup" --exec="C:\temp\cleanup.bat" --trigger=weekly --starttime=22:00
spcmd task --name="Monthly Report" --exec="C:\reports\generate.exe" --trigger=monthly --starttime=08:00 --startdate=2025-12-01
```

#### 进程重启
```bash
spcmd restart --path=process_path [--workdir=working_directory]
```

参数说明:
- `--path=process_path` - 进程可执行文件路径（必需）
- `--workdir=working_dir` - 进程的工作目录（可选）

示例:
```bash
spcmd restart --path="C:\Windows\notepad.exe"
spcmd restart --path="C:\Program Files\MyApp\myapp.exe"
spcmd restart --path="C:\MyApp\myapp.exe" --workdir="C:\MyApp"
```

#### 更新切换重启（kill_restart）

用于 pyd 编译部署后的外部更新：由独立进程等待旧进程退出，完成 `app` 目录切换后再拉起新进程。

```bash
spcmd kill_restart --pid=<pid> --path=<exe_path> --app-dir=<dir> --staging-dir=<dir>
                   [--tmp-dir=<dir>] [--workdir=<dir>] [--log=<file>]
                   [--wait-timeout=<seconds>] [--no-restart]
```

参数说明:
- `--pid` - 旧进程 PID（必需，正整数）
- `--path` - 新进程可执行文件路径（必需，文件必须存在）
- `--app-dir` - 当前 `app` 目录（必需；不存在时直接把暂存目录顶上）
- `--staging-dir` - 暂存的新版本 `app` 目录（必需，必须存在且为目录）
- `--tmp-dir` - 切换成功后要清理的临时目录（可选；不能是盘根，不能包含 `app-dir`/`--path`，也不能位于 `app-dir`/`staging-dir` 内；须与 `app-dir` 同卷；若包含 `staging-dir` 则必须恰好是其直接父目录）
- `--workdir` - 新进程工作目录（可选；默认取 `--path` 所在目录；不得位于 `app-dir`/`staging-dir`/`tmp-dir` 内）
- `--log` - 日志文件路径（可选，UTF-8 追加，自动创建父目录；不传只输出到 stdout）
- `--wait-timeout` - 等待旧进程退出的秒数（默认 30，范围 1-3600，非法值告警后按 30）
- `--no-restart` - 只切换目录不启动新进程
- 未识别的参数会直接报错退出（退出码 1），避免拼写错误被静默忽略

参数安全校验（任一不通过 → 退出码 1；指定 `--log` 时错误同时写入日志）:
- 路径统一规范化为绝对路径（去尾随 `\`、展开相对路径、去 `\\?\` 前缀、展开 8.3 短名）
- 拒绝设备命名空间路径（`\\.\`、`\??\`、`\\?\Volume{...}` 等），避免绕过路径重叠比较
- `app-dir` 不得是盘根/UNC 共享根，且不得与 `--path`/`--staging-dir` 重叠
- `staging-dir` 与 `app-dir` 必须在同一卷；`--tmp-dir` 也须与 `app-dir` 同卷
- `--pid` 不得等于自身 PID
- 同一 `app-dir` 同时只允许一个 `kill_restart` 运行（按目录名 hash 的命名互斥量）
- 清理目录时递归删除**不跟随** junction/符号链接（只删链接本身，不会越界删除目标内容）

执行流程:
1. 校验参数；`--path` 文件不存在或不可访问、`--staging-dir` 缺失、`--app-dir` 存在但不是目录 → 退出码 1
2. 处理旧进程：
   - PID 不存在或已退出 → 视为旧进程已退出，继续
   - 映像路径与 `--path` 规范化后不一致（PID 被复用）→ 不杀该进程，视为旧进程已退出，继续
   - 取不到映像路径（无法校验）→ 中止，退出码 2
   - 每 500ms 等待，超时后用 `TerminateProcess` 强杀，再等 3 秒确认；仍存活 → 退出码 2
3. 目录切换：`app-dir` 改名为 `app.old_<时间戳>` → `staging-dir` 改名为 `app-dir`；
   顶上失败自动回滚旧目录；`app-dir` 不存在时直接顶上
4. 启动新进程（`CreateProcessW`，无参数，工作目录 `--workdir` 或 exe 所在目录）；
   启动失败不回滚目录（保留新版本和 `app.old` 供人工恢复），退出码 5
5. 启动新进程后延迟 1 秒清理 `app.old_*` 与 `--tmp-dir`；清理失败只写日志不影响退出码

退出码:

| 退出码 | 含义 |
|---|---|
| 0 | 成功 |
| 1 | 参数/路径校验失败 |
| 2 | 旧进程处理失败（无法校验/强杀后仍存活） |
| 3 | 旧 app 目录改名失败 |
| 4 | 暂存目录顶上失败（已尝试回滚） |
| 5 | 新进程启动失败（目录已切换，不回滚） |

适用场景（由调用方以 `DETACHED_PROCESS` 启动，避免调用方进程与 spcmd 互相等待）:

```bash
spcmd kill_restart --pid=1234 --path="C:\App\blank_gui.exe" --app-dir="C:\App\app" --staging-dir="C:\App\bak\tmp\app" --tmp-dir="C:\App\bak\tmp" --log="C:\App\bak\update.log"
```

#### 系统通知
```bash
spcmd notify --title=title --message=message [--icon=info|warning|error]
```

参数说明:
- `--title=title` - 通知标题（必需）
- `--message=message` - 通知内容（必需）
- `--icon=type` - 图标类型：info, warning, error（默认：info）

示例:
```bash
spcmd notify --title="System Update" --message="Your system has been updated successfully."
spcmd notify --title="Warning" --message="Disk space is low." --icon=warning
spcmd notify --title="Error" --message="Application failed to start." --icon=error --timeout=10
```

#### 配置文件管理
```bash
spcmd config --file=path [--action=get|set|del] [--section=section] [--key=key] [--value=value]
```

参数说明:
- `--file=path` - INI文件路径（必需）
- `--action=action` - 操作：get, set, del（默认：get）
- `--section=section` - 配置节（get/set/del操作必需）
- `--key=key` - 配置键（get/set/del操作必需）
- `--value=value` - 配置值（set操作必需）

示例:
```bash
spcmd config --file="C:\config.ini" --action=get --section="Settings" --key="Username"
spcmd config --file="C:\config.ini" --action=set --section="Settings" --key="Username" --value="JohnDoe"
spcmd config --file="C:\config.ini" --action=del --section="Settings" --key="TempKey"
```

#### 进程管理
```bash
spcmd process [--action=check|kill] [--name=process_name] [--keyword=fuzzy_keyword] [--pid=process_id]
```

参数说明:
- `--action=action` - 操作：check, kill（默认：check）
- `--name=process_name` - 进程名称（精确匹配，大小写不敏感）
- `--keyword=fuzzy_keyword` - 进程关键字（模糊匹配，大小写不敏感，子串匹配，仅用于 check）
- `--pid=process_id` - 进程ID

示例:
```bash
spcmd process --name=notepad.exe
spcmd process --keyword=note
spcmd process --pid=1234
spcmd process --action=kill --name=notepad.exe
```

注意：当使用 check 操作时，找到进程返回退出码 0，未找到返回退出码 1。`--keyword` 仅用于 check 操作，kill 操作必须使用 `--name` 精确匹配，以防止误杀。

#### 系统托盘图标
```bash
spcmd tray [--process=process_name] [--title=title] [--icon=icon_path] [--path=process_path] [--menu="name,command"]
```

参数说明:
- `--process=process_name` - 要监控的进程名称，默认为 python.exe
- `--title=title` - 托盘图标标题，默认为"SPCMD Tray"
- `--icon=icon_path` - 图标文件路径
- `--path=process_path` - 进程路径（可自动检测进程名和图标）
- `--menu="name,command"` - 菜单项定义，格式为"名称,命令"，可多次使用以添加多个菜单项

说明:
- 如果指定了`--path`参数，程序将自动从路径中提取进程名称和图标
- 菜单项将在右键点击托盘图标时显示
- 当监控的进程退出时，托盘图标也会自动消失
- 兼容用法：不带`--`前缀的位置参数会被视为图标路径

示例:
```bash
spcmd tray --process=notepad.exe
spcmd tray --process=myapp.exe --title="My Application" --icon="C:\MyApp\icon.ico"
spcmd tray --path="C:\MyApp\myapp.exe"
spcmd tray --process=python.exe --menu="Open Notepad,notepad.exe" --menu="Open Calculator,calc.exe"
spcmd tray --process=explorer.exe --menu="Open Logs,explorer.exe .\logs" --menu="Open Command Prompt,cmd.exe"
```

#### 浮动图标
```bash
spcmd floating [--process=process_name] [--title=title] [--icon=icon_path] [--path=process_path] [--menu="name,command"]
```

参数说明:
- `--process=process_name` - 要监控的进程名称，默认为 python.exe
- `--title=title` - 浮动图标标题，默认为"SPCMD Floating"
- `--icon=icon_path` - 图标文件路径
- `--path=process_path` - 进程路径（可自动检测进程名和图标）
- `--menu="name,command"` - 菜单项定义，格式为"名称,命令"，可多次使用以添加多个菜单项

说明:
- 浮动图标会在屏幕中央显示一个图标，实时监控指定进程的状态
- 如果指定了`--path`参数，程序将自动从路径中提取进程名称和图标
- 菜单项将在右键点击浮动图标时显示
- 当监控的进程退出时，浮动图标也会自动消失

示例:
```bash
spcmd floating --process=notepad.exe
spcmd floating --process=myapp.exe --title="My Application" --icon="C:\MyApp\icon.ico"
spcmd floating --path="C:\MyApp\myapp.exe"
spcmd floating --process=python.exe --menu="Open Notepad,notepad.exe" --menu="Open Calculator,calc.exe"
spcmd floating --process=explorer.exe --menu="Open Logs,explorer.exe .\logs" --menu="Open Command Prompt,cmd.exe"
```

#### 时间同步
```bash
spcmd timesync [--server=ntp_server]
```

参数说明:
- `--server=ntp_server` - NTP服务器地址（默认：time.windows.com）

示例:
```bash
spcmd timesync
spcmd timesync --server=time.windows.com
spcmd timesync --server=192.168.1.1
```

#### TCP Socket通信
```bash
spcmd ipc --host=ip --port=port --value=data
```

参数说明:
- `--host=ip` - 目标IP地址（默认：127.0.0.1）
- `--port=port` - 目标端口（必需）
- `--value=data` - 要发送的数据（必需）

示例:
```bash
spcmd ipc --host=127.0.0.1 --port=9999 --value=hello
spcmd ipc --host=192.168.1.100 --port=8080 --value=test
```



#### 获取环境变量
```bash
spcmd getenv 环境变量名
```

参数说明:
- 环境变量名 - 要获取的环境变量名称（必需）

示例:
```bash
spcmd getenv PATH
spcmd getenv WINDIR
spcmd getenv USERNAME
```

#### 根据可执行文件名获取窗口句柄
```bash
spcmd get_hwnd_by_exe <exe_name>
```

参数说明:
- `<exe_name>` - 要查找的可执行文件名（例如 notepad.exe, explorer.exe）

示例:
```bash
# 获取记事本窗口句柄
spcmd get_hwnd_by_exe notepad.exe

# 获取资源管理器窗口句柄
spcmd get_hwnd_by_exe explorer.exe

# 获取帮助
spcmd get_hwnd_by_exe --help
```

备注：
- 命令枚举所有匹配进程的顶级可见窗口
- 输出格式为 0xXXXXXXXX 的十六进制值
- 找到任何窗口则退出码为 0，否则为 1

#### 系统变量替换

所有命令参数均支持系统变量替换，格式为 `[%变量名%]`，未识别的变量保持原样输出：

| 变量 | 含义 |
|---|---|
| `[%folder.desktop%]` | 当前用户桌面目录 |
| `[%folder.programs%]` | 当前用户"程序"菜单目录 |
| `[%folder.start_menu%]` | 当前用户开始菜单目录 |
| `[%folder.startup%]` | 当前用户开机自启目录 |
| `[%folder.appdata%]` | 当前用户 Application Data 目录 |
| `[%folder.mydocuments%]` | 当前用户"我的文档"目录 |
| `[%folder.windows%]` | Windows 目录 |
| `[%folder.system%]` | System32 目录 |
| `[%folder.programfiles%]` | Program Files 目录 |
| `[%sys.环境变量名%]` | 任意环境变量的值，如 `[%sys.TEMP%]` |

示例:
```bash
spcmd window --text="桌面路径: [%folder.desktop%]"
spcmd process --action=run --exec="notepad.exe [%sys.WINDIR%]\\win.ini"
```

## 示例

```bash
# 创建屏幕截图
spcmd screenshot --save=screenshot.png --format=png

# 创建记事本快捷方式
spcmd shortcut --target=C:\Windows\notepad.exe --name=Notepad

# 显示信息弹窗
spcmd infoboxtop --message="Hello World" --title="Greeting"

# 创建自定义窗口
spcmd window --text="Welcome to SPCMD!" --title="SPCMD Window" --bgcolor=lightblue --textcolor=blue --bold

# 创建窗口并点击确认后执行命令
spcmd window --text="确认后打开计算器" --onclick="calc.exe"

# 执行程序
spcmd process --action=run --exec="notepad.exe test.txt" --workdir=C:\temp

# 检查进程是否存在
spcmd process --name=notepad.exe

# 杀死进程
spcmd process --action=kill --name=notepad.exe

# 创建系统托盘图标
spcmd tray --process=notepad.exe --title="Notepad Monitor"

# 创建浮动图标
spcmd floating --process=notepad.exe --title="Notepad Monitor"

# 时间同步
spcmd timesync --server=time.windows.com

# TCP通信
spcmd ipc --host=127.0.0.1 --port=9999 --value=hello


# 获取环境变量
spcmd getenv PATH
```

## 构建

使用提供的构建脚本一次性构建两个架构的可执行文件：

```bat
build_final.bat
```

输出到 `build/` 目录：
- `build/spcmd.exe` - 32位（gcc-xp / MinGW GCC 5.3），兼容 Windows XP
- `build/spcmd64.exe` - 64位 x86_64（llvm-mingw）

工具链路径在脚本开头的 `X86_TOOLCHAIN` / `X64_TOOLCHAIN` 变量中配置，如安装位置不同请按需修改。

## 系统要求

- Windows XP或更高版本
- 支持32位和64位系统

## 许可证

MIT License

Copyright (c) 2025 SPCMD Project

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## 更新日志

### v7.9.1.0 (2026-12-26)
- **Bug修复**
  - config：`set`/`del` 改为按行编辑，保留注释、空行、无法解析的行、原始换行风格与 BOM；修复写入重复 BOM 导致 `get` 解析失败
  - autorun/shortcut：规范化 `.lnk` 后缀，避免出现 `.lnk.lnk`；`autorun --remove` 支持仅凭 `--name` 移除
  - task：实现 `--remove` 删除任务；严格校验 `--trigger`、`--starttime`（HH:MM/H:MM）与 `--startdate`（合法日历日期）
  - process：`check` 使用 `GetExitCodeProcess` 区分已退出 PID（仍被句柄引用时不再误报存在）；严格解析 `--pid`；`run` 支持 Unicode 路径；`kill` 失败不再误报成功
  - getenv：改用宽字符 API 读取并转 UTF-8 输出，修复 Unicode 环境变量值乱码
  - window/qboxtop：`--onclick`/`--program` 支持 `.bat`/`.cmd`（经 `cmd.exe /d /s /c` 执行）；`--fontsize` 默认值修正为文档约定的 18
  - screenshot：修复 BitBlt 失败路径位图句柄泄漏；Base64 保存与临时文件创建失败补齐退出码
  - tray/floating：修复创建失败路径内存泄漏；`floating` 补齐失败退出码
- **Unicode 与路径**
  - shortcut/autorun/restart/process/截图/托盘图标/系统变量目录解析统一使用宽字符 API（`IShellLinkW`、`CreateProcessW`、`PROCESSENTRY32W`、`STBIW_WINDOWS_UTF8` 等），修复中文与含空格路径失败
  - 系统变量 `[%folder.*%]` 解析修复未初始化路径问题
- **CLI 健壮性**
  - 各命令拒绝未知参数，拼写错误不再被静默忽略或意外触发 UAC/常驻窗口
  - 各命令统一通过 `g_cmd_rc` 返回失败退出码；autorun/task 等校验失败返回 1
  - shortcut/autorun 名称校验拒绝路径分隔符、冒号与 `.`/`..`，防止路径穿越

### v7.9.0.0 (2026-12-24)
- **新功能**
  - 新增 `kill_restart` 命令：外部更新切换重启（替代 utils 的 update_updater.vbs 流程）——等待旧进程退出（超时 `TerminateProcess` 强杀，映像路径校验防 PID 复用误杀）→ `app` 目录改名让位 → 暂存目录顶上（失败自动回滚）→ `CreateProcessW` 拉起新进程 → 清理 `app.old_*` 与 `--tmp-dir`
  - 显式全参数：`--pid`、`--path`、`--app-dir`、`--staging-dir` 必需；可选 `--tmp-dir`、`--workdir`、`--log`、`--wait-timeout`（默认30，范围1-3600）、`--no-restart`
  - 分级退出码：0 成功 / 1 参数路径校验失败 / 2 旧进程处理失败 / 3 旧 app 改名失败 / 4 暂存顶上失败（已尝试回滚）/ 5 新进程启动失败（不回滚）
  - UTF-8 追加日志：`--log` 自动创建父目录，校验失败、告警与全过程日志均写入
- **安全加固**
  - 路径统一规范化（去尾随分隔符、相对路径、`\\?\` 前缀、展开 8.3 短名），拒绝 `\\.\`、`\??\`、`\\?\Volume{...}` 等设备命名空间与未识别参数
  - 防误删校验：app/staging/tmp/exe/workdir/log 的盘根与重叠检查、同卷检查、`--tmp-dir` 包含 staging 时仅允许直接父目录；递归清理不跟随 junction/符号链接，并保留真实失败错误码
  - 同一 app 目录使用命名互斥量防并发；`--pid` 不得为自身
- **构建与文档**
  - 32/64 位构建命令追加 `-lpsapi`（XP 回退 `GetModuleFileNameExW`）
  - README 新增 `kill_restart` 详细文档；test.bat 增加 `kill_restart --h` 用例

### v7.8.1.0 (2026-10-18)
- **Bug修复**
  - ini：行缓冲 `INI_MAX_LINE` 200→320——此前节名/键名上限提到 256 但行缓冲未同步，超过约197字节的行仍会被判为"过长"丢弃
  - autorun：主保存路径补 `MultiByteToWideChar` 返回值检查（失败时不再写未初始化栈内存）
- **行为改进**
  - screenshot：未指定 `--format` 时从文件名扩展名推断格式（`--save=x.png` 保存PNG内容，不再覆盖为jpg）；显式 `--format` 仍最优先；未知/无扩展名维持 jpg 默认
- **功能性验证**
  - 全部17个命令逐项功能检查通过（含 tray/floating 目标退出自动消失、ipc 端到端收发、timesync NTP 解析、config 闭环与 UTF-8 BOM）

### v7.8.0.0 (2026-09-02)
- **安全修复**
  - task：schtasks 参数白名单校验（拒绝引号/管道/重定向等注入字符），修复经提权路径的命令注入漏洞；改用 `_wsystem` 执行，修复中文任务名/路径乱码
- **新功能**
  - 全部命令支持 `--h`/`--help` 查看用法（此前 `screenshot --h` 等会直接执行命令）
- **Bug修复**
  - screenshot：修复宽度非4倍数（如1366x768）截图时颜色逐行错乱（DIB行填充与stb stride不一致）
  - screenshot：文件名扩展名改为按最后一个扩展名精确匹配（`a.png.bak` 不再被误判）；base64 控制台输出改用 `%TEMP%` 唯一临时文件，不再污染当前目录，失败路径同样清理
  - screenshot：修复错误路径误删调用方 HBITMAP；补 `GlobalAlloc`/`GlobalLock` 判空
  - infoboxtop/qboxtop：改用 `MessageBoxW` 显示，修复简繁中文在 GBK/Big5 代码页下乱码
  - notify：修复中文标题/消息乱码（参数按UTF-8解码，误用CP_ACP）
  - process run：修复不带 `--workdir` 时 CreateProcess 必败（空字符串目录，错误码123）
  - tray/floating：修复多次 `--menu` 仅最后一个生效及内存泄漏；格式错误的 `--menu` 现在明确告警；菜单命令执行失败打印错误；窗口改用 `DestroyWindow` 正确销毁
  - config：ini 节名/键名上限 50→256（长名称不再截断）；写入时去重相邻节头；补 `fclose` 返回值检查（v7.7.0.0 声称已修，实际仅覆盖del路径）；系统目录提权判断增加路径分隔符校验，避免前缀误判触发多余UAC
  - window：颜色名未知/RGB 格式错误时告警并保留默认色，`--textcolor` 拼写错误不再导致白底白字
  - get_hwnd_by_exe：进程快照失败时明确报错，不再误报 "No process found"
  - WinMain：修复 CommandLineToArgvW 失败路径 `free()` 字符串字面量导致的堆损坏
  - 未知命令退出码改为1，便于脚本判断
- **截图可靠性**
  - 检查 `BitBlt` 返回值，失败时报告 Win32 错误码
  - Vista+ 启用 `CAPTUREBLT` 包含分层窗口（XP 跳过以避免鼠标闪烁）
  - 检测全黑画面并输出诊断提示（锁屏/UAC安全桌面/断开RDP/非交互会话），quiet 模式保持静默
- **代码清理**
  - 移除无调用方的 `srand` 死代码
- **文档勘误与更新**
  - 勘误：v7.7.0.0 中 UUID v4/v7 相关修复条目对应的 uuid 命令已在后续提交中整体移除，条目仅作存档
  - README：移除已删除的 time/date 命令文档；新增 `[%...%]` 系统变量替换说明；notify 参数表补充 `--timeout`；补充 `--quality` 缩放行为与 `--encoding` 说明；tray 位置参数兼容用法
  - scripts/spcmd_examples.ps1：移除不存在的 `restart --wait` 参数
  - test.bat：移除 time/date/screen 空转用例

### v7.7.0.0 (2026-04-26)
- **安全修复**
  - UUID v4/v7 使用 CryptGenRandom 替代 rand() 生成加密安全随机数
  - 修复 WindowWndProc onClick 命令注入漏洞（移除 cmd /c 包装）
  - cmd_ipc 添加 inet_addr 返回值验证
- **Bug修复**
  - 修复 cmd_screenshot 函数结构错乱问题
  - 修复 free_pid_list 重复定义问题
  - 修复 BGR 交换循环边界检查问题
  - 修复 cmd_config ini_parse 错误处理一致性问题
  - 修复 UUID v4/v7 随机数生成的位运算溢出问题
  - 修复 UUID v7 时间戳位布局错误（uint16_t 溢出导致 timestamp 截断）
  - 修复 handle_command() 中使用 exit() 导致资源泄漏
  - 修复 get_pids_by_exe_name() 重复 NULL 检查
  - 修复 cmd_uuid 使用 atoi 改为 safe_strtoi
  - 修复 cmd_config fclose 返回值未检查
- **兼容性改进**
  - CoInitialize() 改为 CoInitializeEx() 明确 STA 模型
  - srand() 种子改进为 time() ^ clock() 增加熵
  - 窗口类名 "WindowClass" 改为 "SPCMDWindowClass_v1" 避免冲突
  - GetMessage() 循环正确处理 -1 返回值
- **代码优化**
  - 初始化随机数种子 srand(time(NULL))
  - 改进边界检查，使用64位计算防止溢出
- **编码改进**
  - 改进 window 命令中文编码处理

### v7.6.0.0 (2026-01-25)
- **文档与示例更新**
  - 将命令接口改为 Markdown 表格形式，修复包含 `|` 导致的表格分裂问题
  - 在 `scripts/spcmd_examples.ps1` 中添加 PowerShell 示例脚本，涵盖常用命令与退出码示例
  - 在 README 中补充详细命令接口说明与构建示例
  - 其它小的文档格式修复与说明增强

### v7.5.0.0 (2026-01)
- **代码精简**
  - 完全移除剪贴板功能及相关代码
  - 清理所有剪贴板相关引用
  - 移除random随机数生成命令
  - 移除logrotate日志轮转命令


### v7.4.0.0 (2026-01)
- **新增IPC进程间通信功能**
  - 环境变量方式（setenv/getenv）
  - 命名管道方式（pipe）
  - TCP Socket方式（send）
- **自定义窗口新增--onclick参数**
  - 点击确认按钮后执行自定义命令
  - 命令静默执行，不显示黑窗口
- **INI配置文件支持UTF-8 BOM编码**
- **修复多项Bug**
  - 修复开机自启权限提升卡死问题
  - 修复窗口创建失败资源泄漏
  - 修复各种潜在内存泄漏
- **代码优化**
  - 清理死代码
  - 修复编译警告
- **文档更新**
- **功能精简**
  - 移除剪贴板功能（避免安全软件误报）
  - IPC通信简化为纯TCP方式

### v7.3.0.0
- 初始版本发布
- 基础功能完善
