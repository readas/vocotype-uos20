# VoCoType UOS/X11 验证与交付记录

## 平台基线

- UOS Desktop 20 Professional，x86_64，X11
- Fcitx 4 保持系统默认，不安装或替换输入法框架
- GCC 8.3、GTK 3、PortAudio、X11/XTest

## 已验证功能

- `F9` 按住录音、松开离线识别并恢复原目标窗口粘贴
- 流式 Paraformer 预览与最终 Paraformer/VAD/标点模型同时就绪
- `Shift+F9` 可选 AI 润色；未配置 SLM 时安全降级为原转写
- `Ctrl+F9` 仅允许回车、Tab、退格、取消命令
- `Escape` 取消、单实例、目标窗口消失保护、终端 `Ctrl+Shift+V`
- 剪贴板条件恢复，识别文字在无法粘贴时仍可找回
- 用户级 systemd 服务、登录自启动、安装与保留数据的卸载流程

## 自动验证命令

```bash
vocotype-uos-daemon --doctor
ctest --test-dir build/uos-x11 --output-on-failure
./packaging/scripts/build-uos-worktree-deb.sh dist/uos
```

`--doctor` 必须同时报告 X11、XTest、录音器、核心、配置、离线模型、
流式模型、VAD 与标点模型为 `ok`。

## 人工 X11 应用矩阵

在浏览器文本框、Deepin Terminal、GTK 文本框和常用编辑器中分别执行：

1. 按住 `F9` 说“这是 VoCoType 输入测试”，松开并确认文字进入最初的窗口。
2. 录音中切换窗口，确认最终文字仍回到录音开始时的窗口。
3. 录音中按 `Escape`，确认不提交文字。
4. 关闭目标窗口后松开，确认不向其他窗口误粘贴且结果保留在剪贴板。
5. 在终端确认使用 `Ctrl+Shift+V`，普通应用确认使用 `Ctrl+V`。

## 安装包说明

UOS 工作树预览包为未签名内部构建。使用 Deepin 包安装器时可能要求开发者模式
或安全确认；正式分发应使用可信仓库或组织签名。安装包不内置约 1.4 GB 的模型，
模型由 `vocotype-model-manager` 下载并按项目固定 SHA-256 校验。卸载默认保留
`~/.config/vocotype` 和 `~/.cache/modelscope`。
