# Third-party speech models

VoCoType does not redistribute speech-model weights in the UOS DEB. The
graphical model manager downloads the selected files directly from the official
ModelScope repositories into the current user's cache and verifies every file
against a pinned SHA-256 digest before it is used.

Model sources:

- `iic/speech_paraformer-large-contextual_asr_nat-zh-cn-16k-common-vocab8404-onnx`
- `iic/speech_paraformer-large_asr_nat-zh-cn-16k-common-vocab8404-online-onnx`
- `iic/speech_fsmn_vad_zh-cn-16k-common-onnx`
- `iic/punc_ct-transformer_zh-cn-common-vocab272727-onnx`

Each model remains subject to the terms shown on its ModelScope model card.
Anyone redistributing model weights separately from VoCoType must review and
comply with those terms. Removing VoCoType does not remove the user's model
cache; this preserves downloaded data across upgrades and reinstalls.
