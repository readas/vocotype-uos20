# VoCoType UOS 5.0.0 release candidate

## Product scope

- UOS Desktop 20 on X11, independent of the active Fcitx 4 input method.
- Hold-to-talk global shortcuts with a bottom-centred live waveform HUD.
- Optional online streaming recognition. Direct provisional replacement in
  third-party X11 text fields remains experimental and is disabled by default;
  the stable path commits the complete offline result when F9 is released.
- A compact real-audio waveform HUD that shows state only, plus safe
  cross-application final text commit. The final transcript remains in the
  clipboard as a recovery path when an application rejects synthetic paste.
- Local recognition history with selectable text, one-click copy and explicit
  clear control.
- Graphical settings, audio playground, terminology, AI endpoint, diagnostics,
  feedback and model management.

## Model lifecycle

The DEB contains the native FunASR/ONNX runtime but not model weights. On first
launch, open **VoCoType Settings → Overview and Installation → Offline speech
recognition models** and choose **Download / Repair**. The task reports live
progress, can be cancelled, resumes partial files, and verifies all 21 pinned
files with SHA-256 before use.

Models are stored under `~/.cache/modelscope/hub/models` and survive package
upgrade or removal. See `THIRD_PARTY_MODELS.md` for model sources and
redistribution notes.

## Installation

Internal testing:

```sh
sudo apt install ./vocotype-linux-uos_5.0.0-1uos1_amd64.deb
```

Local unsigned DEBs can require UOS developer mode or an explicit Security
Center approval. Public distribution should use a UnionTech/UOS signing
certificate or app-store submission.

## Acceptance status

- Native build and 5 desktop tests: passed.
- Built-package native payload and UOS layout audit: passed.
- Installed-package runtime/linkage audit: passed.
- Full model SHA-256 validation: 21/21 passed.
- Partial-file resume and repair in an isolated cache: passed.
- UOS user service, X11, XTest, recorder, core and four model groups: passed.
- Remaining release gate: human microphone/F9 and multi-application UX
  acceptance, plus official package signing for public distribution.
