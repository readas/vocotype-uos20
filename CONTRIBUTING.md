# 参与贡献

感谢参与 VoCoType UOS 20 适配版开发。本仓库保留上游 VoCoType-linux 的 Git 历史，并遵循 GPL-3.0-or-later 许可证。

## 开发约定

1. 从 `master` 创建功能分支，提交应聚焦单一问题。
2. 不要提交模型权重、录音、构建目录、用户配置、API Key 或其他凭据。
3. UOS 相关代码应继续兼容 UOS Desktop 20、X11 和 Fcitx 4 独立 daemon 方案。
4. 修改 C++ 后至少运行：

   ```bash
   cmake --build build/uos-x11 --parallel 2
   ctest --test-dir build/uos-x11 --output-on-failure
   ```

5. 涉及麦克风、全局快捷键或跨应用上屏时，请在合并请求中记录真实环境测试结果。

## 提交问题

请提供系统版本、桌面会话类型、输入法版本、复现步骤和相关日志。不要上传包含隐私的录音或完整识别历史。
