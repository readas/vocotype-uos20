# VoCoType UOS Settings Design QA

- source visual truth: `/var/folders/8v/5vn6nx7s75v5ng61pwl2k8fh0000gn/T/codex-clipboard-29ab85ef-9d5b-4372-942f-25e427aeb0c5.png`
- implementation screenshot: `/Users/alex/Documents/语音输入法vocotype/ui-audit/2026-08-14-settings-redesign/23-overview-qa-final.png`
- compact screenshot: `/Users/alex/Documents/语音输入法vocotype/ui-audit/2026-08-14-settings-redesign/25-general-900-final5.png`
- combined comparison: `/Users/alex/Documents/语音输入法vocotype/ui-audit/2026-08-14-settings-redesign/26-final-reference-comparison.png`
- viewport: 1160 x 790 GTK client/window target; compact validation at 900 x 700
- pixels and density: source 1450 x 1092; implementation capture 1168 x 828 including UOS window decoration; compact capture 908 x 738 including decoration; desktop density 1x. Both comparison panels were proportionally resized and centered into 720 x 560 canvases before side-by-side inspection.
- state: UOS Desktop 20, X11, Fcitx 4 independent daemon, light theme, overview selected; compact evidence uses voice-input selected.

## Full-view comparison evidence

The final side-by-side comparison confirms the same four-item information architecture, white/light-gray surface system, pale-blue selected navigation with dark-blue text, green ready state, blue primary action, bordered grouped rows, and runtime summary. The native implementation keeps a visible Save action because settings are not auto-applied; this is an intentional functional difference from the reference menu affordance.

## Focused evidence

The compact 900 x 700 capture was inspected separately because the source has no compact state. Navigation remains readable, persistent controls stay visible, entries fit the available width, tool actions remain in one consistent row, and page content scrolls vertically without horizontal clipping.

## Required fidelity surfaces

- Fonts and typography: one CJK sans-serif stack; 25 px page title, 20 px ready state, 16 px section title, 15 px navigation, 14 px controls/body, and 12-13 px supporting copy. No unexplained large/small control-label drift remains.
- Spacing and layout rhythm: 238 px sidebar, 26/30 px page inset, 54 px navigation rows, 10 px selected radius, 10 px cards, and consistent 13/15 px row padding.
- Colors and tokens: white navigation/header/cards, `#f7f9fc` canvas, `#dcecff` selected fill, `#075fb8` selected text, `#2788f5` primary action, and semantic green status.
- Image and icon fidelity: real installed VoCoType app icon and system symbolic navigation icons are used. The app icon differs from the blue reference icon but is the shipped product asset, so this is an accepted product constraint.
- Copy and content: labels are Chinese and reduced to the four reference-level destinations. Advanced tools remain reachable from their parent pages.

## Comparison history

1. Initial implementation: P1 selected navigation text had insufficient contrast; P1 typography and navigation hierarchy were inconsistent; P1 900 x 700 resize was blocked at 1148 px; P2 overview contained excessive technical cards.
2. First fix: applied blue-on-pale-blue selection, shared typography and component tokens, but long controls and homogeneous GtkStack sizing still prevented true compact layout.
3. Second fix: disabled homogeneous stack sizing, constrained long combo/entry content, made rows responsive, reduced primary navigation to four destinations, and moved detailed model management into Model & AI. Post-fix evidence: `23-overview-qa-final.png` and `25-general-900-final5.png`.
4. Final comparison: no actionable P0/P1/P2 mismatch remains. The installed product icon and explicit Save action are accepted functional/product differences; minor source-to-native density differences are P3.

## Interaction and regression checks

- Four primary navigation rows switch pages.
- Voice Input exposes Microphone Test, Recognition History, and User Dictionary secondary destinations.
- Model & AI retains offline model management and collapses advanced AI settings.
- Save, restart, doctor, model validation/download, switches, entries, and compact scrolling remain native interactive controls.
- Remote CTest: 5/5 passed.
- `vocotype-uos.service`: active.
- Stable voice setting preserved: `asr_streaming.live_commit=false`; final auto-paste and clipboard behavior remain unchanged.

final result: passed
