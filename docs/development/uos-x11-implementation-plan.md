# VoCoType UOS/X11 桌面语音输入方案

> 文档状态：待评审
>
> 目标平台：当前 UOS Desktop 20、Deepin、X11、Fcitx 4 会话
>
> 基线工程：`LeonardNJU/VocoType-linux`
>
> 本文是工程实施规范，不包含功能代码。

## 1. 文档目的

本文定义 VoCoType 在当前 UOS 系统上的产品范围、技术架构、模块接口、运行状态机、配置格式、异常策略、工程任务、测试矩阵和验收标准。工程师应能依据本文完成开发，不需要重新决定基础架构。

如实现中必须偏离本文的“已确定决策”，应先提交 ADR，说明原因、替代方案、兼容影响和迁移办法，经评审后再修改实现。

## 2. 已确定需求

### 2.1 产品目标

实现一个面向当前 UOS 系统的桌面语音输入工具。用户在任意普通文本输入场景中按住全局快捷键说话，浮窗实时显示识别内容；松开快捷键后执行最终离线识别并把文字插入录音开始时的目标窗口。

### 2.2 必须提供的功能

- 独立浮窗，不抢占输入焦点；
- 按住说话，松开识别并提交；
- 实时转写预览；
- 最终离线识别；
- 向录音开始时的活动窗口插入文字；
- 用户词典、aliases、ASR 热词和保护词；
- 可选的 OpenAI-compatible AI 润色；
- 本轮识别草稿编辑与安全语音命令；
- 系统托盘；
- 登录后自动启动；
- GTK 图形设置中心；
- 模型下载、校验和麦克风测试；
- 快捷键录制与冲突检测；
- 取消、超时、故障降级和结果找回。

### 2.3 “语音编辑”的范围

本版本不读取目标应用全文、选区或 surrounding text。因此“语音编辑”限定为：

- 修改本轮尚未提交的识别草稿；
- 执行 allowlist 中的安全动作：`Enter`、`Tab`、`Backspace`；
- 执行控制命令：取消、重新录音；
- 通过 aliases 或显式草稿替换修正本轮文本。

不支持修改目标应用中已经存在的正文，例如“删除上一段”“把第二段翻译成英文”。这类能力需要输入法上下文或辅助功能接口，属于后续独立项目。

### 2.4 非目标

- 不开发 Fcitx 4 输入法插件；
- 不要求迁移到 Fcitx 5；
- 不实现 IBus Engine；
- 不支持 Wayland；
- 不支持 Windows 构建；
- 不支持其他 Linux 发行版；
- 不实现跟随文本 caret 的浮窗；
- 不逐字符模拟中文键盘输入；
- 不默认上传音频或识别文本；
- 不重写 FunASR 推理算法。

## 3. 平台基线和约束

目标机器已确认：

| 项目 | 当前环境 |
|---|---|
| 操作系统 | UOS Desktop 20 Professional |
| 桌面 | Deepin |
| 显示协议 | X11 |
| 当前输入法 | Fcitx 4 |
| 编译器 | GCC 8.3 |
| Python | 3.7.3，不作为正式运行时 |
| UI | GTK 3 |
| 音频 | PortAudio，底层使用系统音频服务 |
| 文本提交 | X11 Clipboard + XTest 粘贴快捷键 |

实现必须保持现有 Fcitx 4 可用，不得修改全局 `GTK_IM_MODULE`、`QT_IM_MODULE` 或用户现有输入法配置。

GCC 8 不完整支持 C++20 库 API。新增 UOS 模块使用 C++17；复用 Core 时保留已有兼容层，不得依赖 `std::string::starts_with`、`ends_with`、容器 `contains` 或未链接的 `std::filesystem`。

## 4. 架构决策

### 4.1 总体架构

```text
┌───────────────────────────┐
│ vocotype-settings (GTK 3) │
│ 配置、词典、模型、麦克风   │
└─────────────┬─────────────┘
              │ config.json / uos.json / terms.yaml
              ▼
┌──────────────────────────────────────────────────┐
│              vocotype-uos-daemon                 │
│                                                  │
│ GlobalHotkey ─ SessionController ─ OverlayWindow │
│                       │                          │
│              RecorderProcess                    │
│                       │                          │
│                  CoreClient                      │
│                       │                          │
│ TargetWindowTracker ─ TextInjector ─ Clipboard  │
│                       │                          │
│                  TrayController                  │
└───────────────────────┬──────────────────────────┘
                        │ Unix socket JSON
                        ▼
┌──────────────────────────────────────────────────┐
│                  vocotype-core                   │
│ Offline ASR / Streaming ASR / terms / ITN / SLM  │
└──────────────┬──────────────────────┬────────────┘
               │                      │
               ▼                      ▼
 vocotype-offline-worker   vocotype-streaming-worker
```

### 4.2 复用与新增边界

直接复用：

- `src/core`：ASR、术语、ITN、AI 润色和异步任务；
- `src/workers/funasr`：最终与实时 FunASR worker；
- `src/desktop` 中的音频、配置、IPC、录音器和设置中心能力；
- `src/common`：术语 YAML 与 POSIX 工具；
- 现有模型管理器和模型 revision/SHA-256 逻辑。

新增：

```text
src/integrations/uos_x11/
├── CMakeLists.txt
├── include/vocotype/uos/
│   ├── active_window.hpp
│   ├── clipboard.hpp
│   ├── command_parser.hpp
│   ├── daemon.hpp
│   ├── global_hotkey.hpp
│   ├── overlay.hpp
│   ├── paste_rules.hpp
│   ├── session_controller.hpp
│   ├── text_injector.hpp
│   └── tray.hpp
├── src/
│   ├── active_window.cpp
│   ├── clipboard.cpp
│   ├── command_parser.cpp
│   ├── daemon.cpp
│   ├── global_hotkey.cpp
│   ├── main.cpp
│   ├── overlay.cpp
│   ├── paste_rules.cpp
│   ├── session_controller.cpp
│   ├── text_injector.cpp
│   └── tray.cpp
└── tests/
```

新增的运行文件：

- `vocotype-uos-daemon`：用户会话常驻进程；
- `vocotype-uos.service`：用户级 systemd 服务；
- `io.github.LeonardNJU.VoCoType.UOS.desktop`：应用菜单和自启动回退入口；
- `~/.config/vocotype/uos.json`：UOS/X11 专属配置。

不得复制另两个 Python 项目的运行时代码。可以参考其交互语义，但正式实现保持 C++ 原生运行时。

## 5. 进程职责

### 5.1 `vocotype-uos-daemon`

唯一负责：

- 单实例；
- 注册和释放全局快捷键；
- 记录录音开始时的活动窗口；
- 管理一次语音会话的完整生命周期；
- 驱动录音器、Core 和浮窗；
- 执行草稿命令；
- 安全文本提交；
- 托盘菜单和通知；
- 配置热重载；
- 故障恢复和最近结果保留。

Daemon 不直接执行 ASR，不加载 ONNX 模型，不自行解析术语 YAML。

### 5.2 `vocotype-core`

继续作为唯一识别和文本处理后端。UOS Daemon 通过现有 Unix socket JSON 协议调用：

- `ping`；
- `capabilities`；
- `asr_prepare`；
- `asr_preview_start/feed/close`；
- `transcribe` 或 `transcribe_start/polish_poll/polish_cancel`；
- `normalize_text`；
- `polish_text`。

第一版不调用 `edit_start/edit_poll`，因为其语义是修改目标应用上下文。

### 5.3 `vocotype-audio-recorder`

复用现有子进程协议。Daemon 通过 `RecorderProcess` 启动，消费 JSON lines：

| `type` | 用途 |
|---|---|
| `recording` | 第一块音频到达，浮窗转为正在聆听 |
| `partial` | 更新实时转写 |
| `preview_recovering` | 显示实时识别恢复中 |
| `preview_recovered` | 恢复实时预览 |
| `preview_unavailable` | 降级为仅最终识别 |
| `audio` | 得到最终 WAV 路径 |
| `error` | 录音失败 |

关闭子进程 stdin 表示正常停止；取消时发送 `SIGTERM`，250ms 后仍未退出才允许 `SIGKILL`。取消后必须删除临时 WAV。

## 6. 会话状态机

### 6.1 状态定义

```text
Idle
Preparing
Recording
Finalizing
Polishing
CommandApplying
Committing
Succeeded
Cancelled
Failed
```

Daemon 内同时只能存在一个活动会话。每个会话具有不可复用的 `session_id`，所有异步回调必须先比对 `session_id`，过期回调只能清理资源，不得更新 UI 或提交文本。

### 6.2 主要转换

| 当前状态 | 事件 | 下一状态 | 行为 |
|---|---|---|---|
| Idle | 快捷键按下 | Preparing | 保存目标窗口，显示浮窗，异步 `asr_prepare` |
| Preparing | 录音首块到达 | Recording | 更新浮窗状态 |
| Recording | 快捷键释放 | Finalizing | 停止录音，取得 WAV |
| Finalizing | 最终识别成功 | Polishing/CommandApplying/Committing | 根据模式分流 |
| Polishing | 润色成功或降级 | CommandApplying | 保留原文和最终文 |
| CommandApplying | 普通文本 | Committing | 准备提交 |
| CommandApplying | 安全命令 | Succeeded | 执行动作或取消 |
| Committing | 粘贴成功 | Succeeded | 隐藏浮窗，保存历史 |
| 任意活动状态 | Escape | Cancelled | 取消任务、删除临时音频 |
| 任意活动状态 | 致命错误 | Failed | 显示可恢复结果或错误 |
| Succeeded/Cancelled/Failed | UI 超时 | Idle | 完成资源清理 |

### 6.3 快捷键边界

- 忽略 X11 auto-repeat 产生的重复按下；
- 只有启动本轮的同一快捷键释放事件才能结束录音；
- 在 Finalizing、Polishing 或 Committing 中再次按普通识别快捷键，先取消旧会话，再启动新会话；
- `Escape` 始终只取消 VoCoType 当前会话，不向目标应用转发；
- Daemon 暂停时不得抓取语音快捷键；
- 设置中心重新保存快捷键后，Daemon 原子地完成“校验新键—注册新键—释放旧键”。注册失败时保留旧键。

## 7. 全局快捷键设计

### 7.1 实现方式

使用 X11 `XGrabKey` 注册全局快捷键，并在独立 X11 事件线程中接收 `KeyPress`/`KeyRelease`。事件通过线程安全队列投递到 GTK 主循环；业务逻辑不得在 X11 线程执行。

注册时同时处理 NumLock、CapsLock、ScrollLock 的掩码组合。快捷键比较前必须去除这些锁定掩码。

### 7.2 默认快捷键

| 动作 | 默认值 | 行为 |
|---|---|---|
| 普通识别 | `F9` | 离线识别后直接提交 |
| AI 润色识别 | `Shift+F9` | 离线识别后可选润色再提交 |
| 草稿命令 | `Ctrl+F9` | 识别为本轮草稿命令或安全按键动作 |
| 取消 | `Escape` | 仅活动会话期间临时抓取 |

如果产品评审决定不暴露第三个模式，`Ctrl+F9` 可默认禁用，但配置结构和状态机必须保留。

### 7.3 冲突检测

复用现有设置中心的安全校验，并增加真实 `XGrabKey` 探测。禁止裸字母、数字、标点、系统保留组合和三组动作之间重复。

## 8. 活动窗口和焦点安全

### 8.1 目标窗口快照

快捷键按下时保存：

```text
window_id
process_id（若可获得）
WM_CLASS
窗口标题的 SHA-256 摘要（日志中不保存明文）
capture_monotonic_time
```

不得把浮窗、设置中心或 Daemon 自己的窗口作为目标窗口。

### 8.2 提交前检查

提交必须同时满足：

- 原目标 X11 Window 仍存在；
- Window 未被标记为输入禁止目标；
- 目标进程未发生 PID 替换；
- 当前不存在新的 VoCoType 会话；
- 识别结果非空；
- 会话未取消；
- 结果长度不超过配置上限。

默认行为是重新激活录音开始时的窗口，而不是向识别结束时的当前窗口提交。若用户在录音期间主动切换窗口，浮窗显示“将输入到原窗口”；可在设置中启用 `require_target_still_active`，启用后窗口一旦切换就只复制、不自动粘贴。

目标窗口不可用时：

1. 不向其他窗口输入；
2. 把最终结果留在 Clipboard；
3. 浮窗显示“目标窗口已关闭，文字已复制”；
4. 托盘“最近结果”可以再次复制。

## 9. 文本提交

### 9.1 提交机制

正式实现使用 X11 Clipboard 和 XTest，不调用外部 `xdotool` 作为运行依赖。

提交步骤：

1. 获取当前 Clipboard 所有可恢复的文本目标，至少保存 UTF-8 文本；
2. 将最终文本设为 Clipboard owner；
3. 激活目标窗口并等待 X11 焦点确认，最长 500ms；
4. 按匹配规则发送粘贴组合键；
5. 保持 Clipboard owner 至少 500ms，或直到收到一次 SelectionRequest；
6. 在 2 秒内恢复原文本 Clipboard；
7. 无法确认粘贴时不重复发送，避免双重提交。

第一版只承诺恢复文本 Clipboard。图片、文件列表和应用私有 MIME 数据无法可靠序列化时，提交前应检测；若检测到非文本 Clipboard，可根据配置选择不恢复并给出一次性提示。

### 9.2 粘贴规则

按 `WM_CLASS` 大小写不敏感匹配，第一条命中生效：

```json
{
  "paste_rules": [
    {
      "wm_class": ["deepin-terminal", "org.gnome.Terminal", "konsole"],
      "shortcut": "Ctrl+Shift+V"
    }
  ],
  "default_shortcut": "Ctrl+V"
}
```

允许用户在设置中心添加规则，但只允许由 `Ctrl`、`Shift`、`Alt` 和单个非修饰键组成的粘贴快捷键。不得从配置执行 shell 命令。

### 9.3 安全动作

允许的非文本动作：

- `Enter`；
- `Tab`；
- `Backspace`，单次最多 20 个；
- 取消；
- 重新录音。

不得允许任意按键组合、应用启动、文件操作或 shell 命令。

## 10. 浮窗规范

### 10.1 窗口行为

GTK 3 无边框窗口，必须满足：

- `decorated=false`；
- `resizable=false`；
- `skip_taskbar_hint=true`；
- `skip_pager_hint=true`；
- `keep_above=true`；
- 不接受键盘焦点；
- 不改变当前 active window；
- 默认屏幕底部居中；
- 多屏时显示在目标窗口所在屏幕；
- 避开工作区边缘 24px；
- 文本最大显示 4 行，超出后显示末尾内容；
- 不展示隐私文本历史，只展示当前会话。

### 10.2 状态展示

| 状态 | 主文案 | 颜色 |
|---|---|---|
| Preparing | 正在准备本地识别… | 中性灰 |
| Recording | 正在聆听 | 蓝色 |
| Finalizing | 正在完成识别… | 黄色 |
| Polishing | 正在润色… | 紫色 |
| Succeeded | 已输入 | 绿色 |
| Cancelled | 已取消 | 灰色 |
| Failed | 错误摘要/结果已复制 | 红色 |

实时预览仅用于展示，不得直接提交。最终识别结果到达时覆盖预览文本。

### 10.3 时间要求

- 快捷键按下后 150ms 内显示浮窗；
- 第一块音频到达后 100ms 内切换到 Recording；
- 实时文字更新节流为 50ms，避免频繁重排；
- 成功状态显示 600ms 后隐藏；
- 取消状态显示 300ms 后隐藏；
- 错误状态默认显示 4 秒，可点击复制详情。

## 11. ASR 和文本处理链

### 11.1 音频

- 单声道 PCM16；
- 默认 16kHz；
- 20ms block；
- 使用设备稳定名称重新解析 PortAudio device ID；
- 最短有效录音默认 600ms，可配置；
- 最长录音默认 120 秒；
- 超过上限自动停止并进入最终识别；
- 临时 WAV 权限 `0600`；
- 成功、取消或错误结束后删除临时 WAV。

### 11.2 实时识别

实时 worker 不可用时自动降级：

- 继续录音；
- 浮窗显示“实时预览不可用，录音仍在继续”；
- 松键后照常执行最终离线识别；
- 不把实时失败视为整轮失败。

### 11.3 最终处理顺序

```text
Contextual Paraformer + native hotwords
    ↓
标点恢复
    ↓
alias → canonical
    ↓
ITN
    ↓
canonical / protect 恢复
    ↓
可选 AI 润色
    ↓
再次执行术语保护与确定性规范化
    ↓
草稿命令解析
    ↓
文本提交
```

AI 润色后必须再次执行术语保护，避免专有名词被模型改写。若现有 Core 尚未在润色后执行该步骤，应通过 Core API 增加明确的 `normalize_text` 二次调用，不在 Daemon 中复制术语算法。

## 12. 用户词典

继续使用 `~/.config/vocotype/terms.yaml`，格式和语义保持现有文档定义：

```yaml
terms:
  - canonical: OpenAI
    aliases: [open ai, 欧喷艾]
    hotword: true
    protect: true

protect:
  - 三体问题
```

必须满足：

- Core 与设置中心共用解析器；
- 写入前验证；
- 原子替换；
- 无效新文件不覆盖旧文件；
- aliases 最长优先、单次替换、不级联；
- ASCII alias 使用单词边界；
- 支持旧 `replace` 格式；
- Core 热重载；
- 最多 1000 个原生热词，并遵守 FunASR 长度限制。

## 13. AI 润色

### 13.1 隐私和降级

- 默认关闭；
- 只有使用“AI 润色识别”快捷键时才调用远端；
- UI 明确提示文本会发送至用户配置的服务；
- 不上传原始音频；
- API 失败、超时或返回空文本时提交本地原文；
- 不因 AI 故障丢失识别结果；
- 日志不得记录 API key、Authorization header 或完整用户文本。

### 13.2 API key

优先读取用户指定环境变量；如设置中心允许直接保存，文件必须为 `0600`，并与普通 `config.json` 分离。不得把明文 key 写入支持包。

### 13.3 任务取消

使用现有 `transcribe_start`、`polish_poll` 和 `polish_cancel`。新会话开始、用户按 Escape、目标窗口关闭或 Daemon 退出时必须取消任务。

## 14. 草稿命令解析

命令解析在最终文本规范化后执行，采用确定性规则，不调用 shell。

最低命令集合：

| 识别文本 | 动作 |
|---|---|
| 取消、不要输入 | 取消本轮 |
| 重新说、重新录音 | 取消并启动新录音 |
| 换行、新的一行 | `Enter` |
| 制表、Tab | `Tab` |
| 退格、删除一个字 | 单次 `Backspace` |

普通识别模式中，只有整段文本完全匹配命令才执行动作，避免“请写下换行这个词”被误判。草稿命令模式可以接受更宽松的显式命令语法。

aliases 修正属于 Core 术语处理，不属于命令解析器。

## 15. 托盘和自启动

### 15.1 托盘菜单

- 状态：就绪、录音中、暂停、错误；
- 开始普通语音输入；
- 取消当前输入；
- 暂停/恢复全局快捷键；
- 复制最近一次结果；
- 打开设置；
- 打开用户词典所在目录；
- 退出。

托盘退出必须：取消活动任务、停止录音器、释放 XGrabKey、隐藏浮窗并正常关闭 Core 子进程所有权；不得遗留抓键。

### 15.2 systemd 用户服务

```ini
[Unit]
Description=VoCoType UOS X11 Voice Input
After=graphical-session.target
PartOf=graphical-session.target

[Service]
Type=simple
ExecStart=%h/.local/bin/vocotype-uos-daemon
Restart=on-failure
RestartSec=3
StartLimitIntervalSec=60
StartLimitBurst=5

[Install]
WantedBy=default.target
```

安装器应在确认用户会话 systemd 可用后启用服务；不可用时安装 XDG autostart desktop 文件作为回退。两者不得同时启用。

## 16. 配置规范

### 16.1 文件职责

| 文件 | 内容 |
|---|---|
| `config.json` | 音频、ASR、ITN、AI 和共享 UI 设置 |
| `uos.json` | UOS 快捷键、浮窗、粘贴规则和 Daemon 设置 |
| `terms.yaml` | 用户术语、aliases、热词和保护词 |
| `secrets.json` | 可选 API key，权限 `0600` |

### 16.2 `uos.json` 初始结构

```json
{
  "schema_version": 1,
  "hotkeys": {
    "transcribe": "F9",
    "polish": "Shift+F9",
    "command": "Ctrl+F9",
    "command_enabled": true
  },
  "overlay": {
    "enabled": true,
    "position": "bottom-center",
    "opacity": 0.92,
    "font_size": 18,
    "max_lines": 4,
    "click_through": false
  },
  "input": {
    "require_target_still_active": false,
    "restore_text_clipboard": true,
    "maximum_commit_chars": 10000,
    "default_shortcut": "Ctrl+V",
    "paste_rules": [
      {
        "wm_class": ["deepin-terminal", "org.gnome.Terminal", "konsole"],
        "shortcut": "Ctrl+Shift+V"
      }
    ]
  },
  "recording": {
    "minimum_ms": 600,
    "maximum_ms": 120000
  },
  "daemon": {
    "start_paused": false,
    "recent_result_retention_seconds": 600
  }
}
```

配置读取规则：未知字段忽略，错误类型回退默认值并记录脱敏警告；不允许因单个错误字段导致 Daemon 无法启动。设置中心写入使用临时文件、`fsync` 和原子 rename。

## 17. 设置中心改造

在现有 GTK 设置中心增加“UOS 桌面输入”页面：

- Daemon 安装、服务和运行状态；
- 三组快捷键录制；
- 浮窗启用、位置、透明度、字号预览；
- 目标窗口切换策略；
- Clipboard 恢复策略；
- 粘贴规则列表；
- 开机启动；
- 立即重启 Daemon；
- 测试浮窗；
- 测试当前窗口粘贴；
- Doctor 检查。

现有 Fcitx/IBus 安装页面在 UOS 构建中不删除，但默认折叠为“其他输入法集成”，避免用户误装。

设置中心与 Daemon 不共享内存状态。保存配置后通过 Unix socket 控制消息或 `SIGHUP` 通知 Daemon；Daemon 完整校验新配置，失败时继续使用旧配置。

## 18. 单实例和 IPC

Daemon 使用 `$XDG_RUNTIME_DIR/vocotype-uos/daemon.sock` 和文件锁保证单实例。目录权限 `0700`，socket 权限 `0600`。

控制协议最低支持：

```json
{"type":"ping"}
{"type":"status"}
{"type":"start","mode":"transcribe"}
{"type":"cancel"}
{"type":"pause"}
{"type":"resume"}
{"type":"reload_config"}
{"type":"show_overlay_test"}
{"type":"copy_recent_result"}
{"type":"shutdown"}
```

只有同 UID 客户端可以连接。`shutdown` 仅供托盘和卸载流程使用。协议响应均包含 `success`；错误包含稳定机器码和本地化消息。

## 19. 日志、隐私和诊断

### 19.1 日志

默认写 systemd journal，字段包括：

- session ID 的随机短标识；
- 状态转换；
- 耗时；
- 音频设备标识摘要；
- Core/worker 错误码；
- 目标应用 `WM_CLASS`；
- 是否降级；
- 提交结果。

不得记录：

- 原始音频；
- 完整识别文本；
- Clipboard 内容；
- 窗口标题明文；
- API key 和请求 header。

### 19.2 Doctor

增加检查：

- X11 会话可用；
- XTest 扩展可用；
- Daemon 单实例；
- 全局快捷键注册；
- 浮窗可创建且不抢焦点；
- Clipboard selection 可读写；
- systemd 用户服务；
- UOS 配置权限；
- Core socket；
- recorder、worker 和模型；
- 临时目录权限；
- 最近一次错误码。

支持包必须继续脱敏。

## 20. 构建、安装和卸载

### 20.1 构建依赖

除现有依赖外新增：

- X11 headers；
- XTest headers；
- GTK 3；
- 托盘实现所需的 AppIndicator 或 UOS 可用替代库，构建时探测；
- 新版 `nlohmann/json` 通过 vendored、FetchContent 固定版本或完整源码包提供，不依赖 UOS 的 3.5 系统包。

不得在正式构建中依赖 `/tmp` 中的头文件。

### 20.2 FunASR 构建兼容

当前 UOS Git 不支持 `git sparse-checkout`。构建脚本必须：

1. 探测 `git sparse-checkout`；
2. 支持时走现有稀疏检出；
3. 不支持时执行固定 commit 的普通 clone/checkout；
4. 始终校验 ONNX Runtime SHA-256；
5. 发布包优先使用 CI 生成并审计的 portable worker bundle。

### 20.3 用户级安装路径

```text
~/.local/bin/vocotype-uos-daemon
~/.local/bin/vocotype-settings
~/.local/lib/vocotype-native/
~/.local/lib/vocotype-streaming/
~/.local/share/applications/
~/.local/share/icons/
~/.config/systemd/user/vocotype-uos.service
~/.config/vocotype/
```

升级必须保留 `config.json`、`uos.json`、`terms.yaml`、secrets 和模型缓存。

卸载默认保留配置和模型；提供显式 `--purge-user-data`，执行前必须二次确认并列出精确路径。

## 21. 工程工作包

### WP0：基线整理

输出：

- 建立 UOS 开发分支；
- 固定新版 nlohmann/json 依赖；
- 完成 GCC 8/C++17 兼容；
- 修复旧 Git 的 FunASR 构建回退；
- Core、desktop、worker 可重复构建。

完成条件：全新工作区按文档命令可构建，不依赖 `/tmp` 或人工复制文件。

### WP1：UOS 配置与 CMake 骨架

输出：`uos.json` 类型定义、默认值、原子读写、校验、CMake target 和空 Daemon。

完成条件：Daemon 单实例启动、读取配置、响应 `ping/status`。

### WP2：X11 快捷键

输出：`GlobalHotkey`、锁定掩码处理、auto-repeat 抑制、冲突探测和热重载。

完成条件：F9 按下/释放各产生一次可靠事件，不影响 Fcitx 4 普通输入。

### WP3：目标窗口和文本提交

输出：活动窗口快照、WM_CLASS、焦点恢复、Clipboard 保存/恢复、XTest 粘贴和规则匹配。

完成条件：在 Deepin 编辑器、浏览器、VS Code 和终端中分别正确提交，不向错误窗口提交。

### WP4：浮窗

输出：GTK Overlay、状态主题、多屏定位、节流更新、不抢焦点和测试入口。

完成条件：浮窗显示期间目标输入框焦点不变，快捷键和提交不受影响。

### WP5：会话控制器

输出：完整状态机、RecorderProcess 接入、CoreClient、取消、超时、过期回调隔离和结果保留。

完成条件：连续 100 次短录音无重复提交、崩溃、遗留 WAV 或僵尸子进程。

### WP6：词典、AI 和草稿命令

输出：复用 Core 术语链、润色异步任务、失败降级、二次规范化和确定性命令解析。

完成条件：热词、alias、protect 在普通和润色模式中保持一致；AI 断网仍提交原文。

### WP7：设置中心

输出：UOS 页面、快捷键录制、浮窗预览、粘贴规则、服务控制和 Doctor。

完成条件：普通用户无需编辑 JSON/YAML 即可完成首次配置和词典维护。

### WP8：托盘、自启动和打包

输出：托盘菜单、systemd 用户服务、XDG 回退、用户级安装/升级/卸载脚本。

完成条件：重新登录后自动运行；升级不丢配置、词典和模型。

### WP9：系统验证

输出：自动测试、人工兼容矩阵、性能报告、隐私检查和发布清单。

完成条件：满足第 23 节全部验收标准。

## 22. 测试方案

### 22.1 单元测试

- 状态机合法和非法转换；
- stale session 回调；
- 快捷键解析、掩码和 auto-repeat；
- 粘贴规则优先级；
- WM_CLASS 大小写匹配；
- 草稿命令整句匹配；
- 配置默认值、错误类型和迁移；
- Clipboard 文本保存/恢复；
- 目标窗口关闭和 PID 替换；
- 最大文本长度；
- AI 失败降级。

### 22.2 集成测试

使用 Xvfb 或嵌套 X Server 创建：

- 假目标输入窗口；
- 假 Clipboard owner；
- 假 Core socket；
- 假 Recorder JSON-lines 子进程；
- 快捷键按下/释放；
- 浮窗焦点检查；
- Ctrl+V 和 Ctrl+Shift+V 注入；
- 取消时任务和临时文件清理。

### 22.3 真实应用矩阵

| 应用类型 | 最低测试对象 | 预期 |
|---|---|---|
| GTK | Deepin 文本编辑器/gedit | `Ctrl+V` 正常 |
| Qt | Deepin 系统应用或 Kate | `Ctrl+V` 正常 |
| Chromium | Chrome/Chromium | 普通输入正常 |
| Electron | VS Code | 普通输入正常 |
| 终端 | Deepin Terminal | `Ctrl+Shift+V` 正常 |
| Codex/ChatGPT | 当前桌面客户端 | 普通输入正常 |

每个应用验证：中文、英文、混合文本、多行、窗口切换、取消、Clipboard 恢复、连续输入。

### 22.4 故障注入

- 麦克风被占用；
- Core 未启动；
- worker 启动失败；
- 模型缺失或校验失败；
- 实时 worker 中途退出；
- AI DNS/连接/超时/非 JSON 错误；
- 目标窗口关闭；
- Clipboard owner 不响应；
- Daemon 在 Recording/Polishing 中收到 SIGTERM；
- 配置写入一半进程崩溃；
- 快捷键被其他程序抢占。

## 23. 验收标准

### 23.1 功能

- 登录后 Daemon 自动运行；
- F9 按下 150ms 内出现浮窗；
- 按住期间持续录音并尽力显示实时结果；
- 松开后使用最终离线结果提交；
- 实时失败不影响最终识别；
- 用户词典和 aliases 生效；
- 热词送入最终识别；
- protect 不被 ITN 和 AI 破坏；
- Shift+F9 润色失败时提交本地原文；
- Escape 可在所有活动阶段取消；
- 目标窗口关闭时不误投其他窗口；
- 托盘可暂停、恢复、复制结果、打开设置和退出；
- 重启和升级不丢配置、词典和模型。

### 23.2 稳定性

- 连续 100 次录音无崩溃、死锁、重复提交或僵尸进程；
- 取消后无遗留 WAV；
- Daemon 崩溃后不遗留 X11 抓键；
- 配置损坏时可使用默认值启动并报告问题；
- Core/worker 异常后下一轮可恢复。

### 23.3 性能

- 浮窗出现：P95 ≤ 150ms；
- 快捷键释放到进入 Finalizing：P95 ≤ 100ms；
- 3 秒中文录音的本地最终结果：在目标机器上记录 P50/P95，P95 目标 ≤ 2.5 秒；
- 空闲 Daemon（不含 Core/worker）RSS 目标 ≤ 80MiB；
- 实时预览开启时不造成可感知桌面卡顿；
- GTK 主线程不得执行网络、ASR 或阻塞式 socket 调用。

### 23.4 隐私与安全

- 默认不联网；
- 普通识别不上传音频或文本；
- API key 不出现在日志和支持包；
- 临时音频权限 `0600` 并及时删除；
- Daemon socket 只允许当前 UID；
- 配置不能执行命令；
- 非文本动作受 allowlist 限制。

## 24. 风险和处理

| 风险 | 处理 |
|---|---|
| UOS Git 过旧 | FunASR 构建提供普通 clone 回退 |
| UOS nlohmann/json 过旧 | 固定新版头文件，不依赖系统 3.5 |
| GCC 8 C++20 不完整 | UOS 模块使用 C++17，保留兼容层 |
| 中文逐键输入不可靠 | 统一 Clipboard + 粘贴 |
| Clipboard 原内容复杂 | 第一版承诺文本恢复，非文本内容提示 |
| 目标窗口切换导致误投 | 保存原窗口并在提交前校验 |
| 实时 ASR 不稳定 | 自动降级到最终识别 |
| AI 服务不可用 | 无条件保留并提交本地结果 |
| 托盘协议差异 | 构建时探测 UOS 可用实现，Daemon 功能不依赖托盘 |
| X11 未来迁移 Wayland | 本项目明确只支持当前 X11，不做抽象过度设计 |

## 25. 交付物

工程完成时必须交付：

- 源码和构建文件；
- 用户级安装、升级和卸载脚本；
- systemd 用户服务与 desktop 文件；
- 默认配置和迁移代码；
- 自动测试；
- 真实应用兼容性报告；
- 性能报告；
- 隐私与安全检查表；
- 用户安装与使用文档；
- 开发者架构和协议文档；
- 已知限制清单；
- 可重复构建的本机安装包或 source bundle。

## 26. 开发顺序与并行边界

推荐主路径：

```text
WP0 → WP1 → WP2 → WP3 → WP5 → WP6 → WP9
                    └→ WP4 ─┘
WP1 → WP7
WP1 → WP8
```

可并行：

- WP4 浮窗可在 WP3 之后与 WP5 并行；
- WP7 设置中心可在 WP1 配置格式冻结后并行；
- WP8 打包可在 Daemon 空壳稳定后开始。

不可并行决定：

- `uos.json` schema 未冻结前不得分别实现设置中心和 Daemon 配置；
- 状态机未冻结前不得独立实现托盘、浮窗和快捷键业务逻辑；
- 文本提交安全规则未通过评审前不得接入真实用户会话。

## 27. 评审检查表

开始开发前必须确认：

- [ ] 产品接受“不修改目标应用已有正文”的语音编辑边界；
- [ ] 产品接受默认固定底部居中浮窗；
- [ ] 产品接受文本 Clipboard 的恢复承诺边界；
- [ ] 产品接受录音期间切换窗口时默认提交到原窗口；
- [ ] `uos.json` schema 已冻结；
- [ ] 快捷键、状态机和命令 allowlist 已冻结；
- [ ] FunASR 模型 revision 和 worker bundle 来源已冻结；
- [ ] UOS 构建依赖和安装路径已验证；
- [ ] 真实应用验收矩阵已确定。

以上项目完成后，工程团队可按 WP0—WP9 顺序直接实施。
