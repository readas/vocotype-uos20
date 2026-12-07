# VoCoType UOS20

**English** | [中文](#中文说明)

## English

VoCoType UOS20 is an offline voice input tool built independently for UnionTech **UOS Desktop 20** (X11, Fcitx 4). It provides global push-to-talk via a standalone user service — it does **not** replace your existing Fcitx 4 input method.

> This is an independent derivative project. It is **not** the official UOS edition of VocoType-linux and is not supported by the upstream maintainers.

**Key features**

- Hold `F9` to record; release for on-device recognition and instant text insertion.
- Fully offline FunASR/ONNX recognition on x86_64 — no GPU, no cloud.
- Results are copied to the clipboard and kept in a local history.
- Live volume waveform and a bottom status capsule.
- Microphone test, offline model download/verification/repair, dictionaries, recognition history, and a Doctor tool.
- Optional OpenAI-compatible API polishing and safe voice editing.
- Native GTK 3 settings UI that follows UOS DPI and 1.5× scaling.

**Licensing & upstream** — GPL-3.0-or-later. Derived from [LeonardNJU/VocoType-linux](https://github.com/LeonardNJU/VocoType-linux) 5.0.0 (baseline commit [`6dfe8b4`](https://github.com/LeonardNJU/VocoType-linux/commit/6dfe8b44d5e0ccefc43369392a72b628c6115160)); upstream GPL notices, copyright and third-party notices are retained. Speech-model weights are **not** bundled — the settings UI downloads them from ModelScope and verifies each file against a pinned SHA-256 digest. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [docs/THIRD_PARTY_MODELS.md](docs/THIRD_PARTY_MODELS.md).

**Quick start**

```bash
git clone https://github.com/readas/vocotype-uos20.git
cd vocotype-uos20
bash scripts/install/uos/install.sh --download-models
```

After installing, hold `F9` in any text field and speak.

**Build the DEB** — `bash packaging/scripts/build-uos-worktree-deb.sh` (expected artifact: `vocotype-uos20_1.0.0-1uos1_amd64.deb`).

**Scope** — UOS Desktop 20 Professional, x86_64, X11 sessions, Fcitx 4. Upstream macOS / Fcitx 5 / IBus code is kept for core sync and GPL source-provision compliance, but is outside the 1.0.0 support scope.

## 中文说明

VoCoType UOS20 是面向统信 UOS Desktop 20、X11 和 Fcitx 4 环境独立开发的离线语音输入工具。它通过独立用户服务提供全局按住说话，不替换用户现有的 Fcitx 4 输入法。

> 本项目是独立的衍生项目，不是 VocoType-linux 的官方 UOS 版本，也不由上游维护者提供支持。

## 项目与上游

| 项目 | 地址 / 版本 |
|---|---|
| 本项目 | [readas/vocotype-uos20](https://github.com/readas/vocotype-uos20) |
| 当前版本 | **1.0.0** |
| 上游项目 | [LeonardNJU/VocoType-linux](https://github.com/LeonardNJU/VocoType-linux) |
| 上游基线 | **VocoType-linux 5.0.0**，基线提交 [`6dfe8b4`](https://github.com/LeonardNJU/VocoType-linux/commit/6dfe8b44d5e0ccefc43369392a72b628c6115160) |
| 许可证 | GNU GPL v3 or later |

本项目保留上游 GPL 许可证、版权和第三方声明，并对 UOS/X11/Fcitx 4 的新增与修改内容负责。详见 [LICENSE](LICENSE)、[packaging/debian/copyright](packaging/debian/copyright) 和 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。

## 主要功能

- `F9`：按住录音，松开后离线识别并自动上屏。
- 断网可用的 FunASR/ONNX 本地识别。
- 识别结果同步保存到剪贴板和本地历史。
- 实时音量波形与底部状态胶囊。
- 麦克风测试、离线模型下载/校验/修复、词典、识别历史和 Doctor。
- 可选 OpenAI-compatible API 润色与安全语音编辑。
- GTK 3 原生设置页，跟随 UOS 的 DPI 与 1.5 倍缩放。

## 支持范围

- UOS Desktop 20 Professional
- x86_64
- X11 会话
- Fcitx 4（独立 daemon 方案）

仓库中保留的上游 macOS、Fcitx 5 和 IBus 代码用于同步核心能力和遵守 GPL 源码提供要求，但不属于本项目 1.0.0 的 UOS 发布支持范围。

## 快速开始

```bash
git clone https://github.com/readas/vocotype-uos20.git
cd vocotype-uos20
bash scripts/install/uos/install.sh --download-models
```

安装后在任意文本输入框按住 `F9` 说话，松开即可输入。设置程序可从应用菜单的“VoCoType UOS20 设置”打开。

## 构建 DEB

```bash
bash packaging/scripts/build-uos-worktree-deb.sh
```

预期输出文件名：`vocotype-uos20_1.0.0-1uos1_amd64.deb`。模型权重不打包进 DEB，由设置页下载到用户缓存并进行 SHA-256 校验。

## 开发与测试

```bash
cmake --build build/uos-x11 -j2
ctest --test-dir build/uos-x11 --output-on-failure
```

完整发布边界见 [UOS 1.0.0 发布说明](docs/UOS-1.0.0-RELEASE.md)。

## 问题反馈

- 本项目问题：[GitHub Issues](https://github.com/readas/vocotype-uos20/issues)
- 上游通用问题：请先确认在未修改的 VocoType-linux 上也能复现，再按上游贡献规则提交。

维护者：杨超人 `<readas@126.com>`
