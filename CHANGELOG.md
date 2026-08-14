# VoCoType UOS20 Changelog

本文件只记录独立项目 VoCoType UOS20 的变更。上游 VocoType-linux 历史见 [UPSTREAM_CHANGELOG.md](UPSTREAM_CHANGELOG.md)。

## 1.0.0 - 2026-08-14

- 基于 VocoType-linux 5.0.0 / `6dfe8b4` 建立独立的 UOS 20 产品线。
- 新增 UOS Desktop 20、X11 和 Fcitx 4 独立 daemon 集成。
- 实现 F9 最终离线识别、自动上屏、剪贴板恢复和识别历史。
- 实现真实音量波形、底部状态胶囊和托盘入口。
- 新增离线模型下载、断点续传、21 文件 SHA-256 校验与修复。
- 重新设计 GTK 3 设置中心，使用统一设计语言并跟随 UOS 1.5 倍 / 144 DPI 缩放。
- 重写 README、DEB 元数据、版本与维护者信息，明确独立项目和上游引用关系。
