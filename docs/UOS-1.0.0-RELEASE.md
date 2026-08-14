# VoCoType UOS20 1.0.0 发布说明

## 项目身份

VoCoType UOS20 是独立维护的 UOS 20 衍生项目，项目仓库为 <https://gitee.com/superyangchaoren/vocotype-uos20>。它不是上游 VocoType-linux 的官方 UOS 版本。

本版本的上游基线是 [LeonardNJU/VocoType-linux](https://github.com/LeonardNJU/VocoType-linux) 5.0.0，基线提交为 `6dfe8b44d5e0ccefc43369392a72b628c6115160`。

## 发布范围

- UOS Desktop 20 Professional、x86_64、X11。
- 与用户现有 Fcitx 4 输入法并行的独立用户服务。
- F9 按住说话、松开后完整离线识别和自动上屏。
- 剪贴板恢复、识别历史、实时音量波形和状态胶囊。
- 离线模型下载、断点续传、SHA-256 校验与修复。
- 跟随 UOS DPI/1.5 倍缩放的 GTK 3 设置中心。

## 稳定性边界

默认稳定路径是松开 F9 后将最终完整结果提交到当前光标，同时写入剪贴板和识别历史。在第三方 X11 输入框中边识别边反复改写已上屏文本仍为实验功能，默认关闭。

## 安装

```bash
sudo apt install ./vocotype-uos20_1.0.0-1uos1_amd64.deb
```

UOS 安装未签名的本地 DEB 可能需要开发者模式或安全中心确认。公开发布时应使用统信签名或应用商店流程。

## 模型

DEB 包含本地 FunASR/ONNX 运行时，不包含模型权重。模型由设置页下载到 `~/.cache/modelscope/hub/models`，并对 21 个锁定文件执行 SHA-256 校验。

## 已验证

- 原生构建与 5 项桌面回归测试通过。
- 模型完整性校验 21/21 通过。
- UOS 用户服务、X11、XTest、录音器和 Core 运行正常。
- 真实 F9 自动上屏与 Ctrl+V 剪贴板恢复已验收。

## 许可和声明

项目继续使用 GPL-3.0-or-later。上游代码、FunASR、ONNX Runtime、模型和其他依赖分别受各自许可证约束。
