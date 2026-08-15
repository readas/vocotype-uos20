# User Dictionary Design QA

- Source visual truth: `/Users/alex/.codex/generated_images/019eec7a-6940-7800-b576-51bb8f41ecbf/exec-d5ef9fb9-ef1e-4998-9f14-79bc47f33f82.png`
- Implementation screenshot: `/Users/alex/Documents/语音输入法vocotype/ui-audit/2026-08-15-user-dictionary-structured/10-final-1180.png`
- Combined comparison: `/Users/alex/Documents/语音输入法vocotype/ui-audit/2026-08-15-user-dictionary-structured/11-comparison-1180.png`
- Responsive evidence: `/Users/alex/Documents/语音输入法vocotype/ui-audit/2026-08-15-user-dictionary-structured/08-final-qa.png`
- Source pixels: 1504 x 1024
- Implementation pixels / GTK window: 1180 x 804, X11 density determined by the UOS desktop session
- Responsive GTK window checked at: 1000 x 760
- State: user dictionary, first term selected, free entitlement, light theme

## Full-view comparison

The implementation keeps the selected master-detail structure, compact toolbar, free quota, activation entry, dictionary/protected-phrase switch, searchable list and structured editor. It intentionally uses the product's existing native GTK typography, sidebar and header rather than reproducing image-generated desktop chrome.

At 1000 px the status columns collapse into one readable two-line status field (`热词：开/关`, `防改写：开/关`). This differs from the wider mock but preserves the meaning without icons, horizontal overflow or hidden actions.

## Focused comparison

The focused master-detail region was checked in the combined image. Standard spelling, alias entry and state text remain readable. No text shadows, nested cards or ambiguous flame/shield symbols remain. The real dictionary contains two entries, while the mock contains twelve; this is a data difference, not a layout defect.

## Required fidelity surfaces

- Fonts and typography: native Noto/Source Han CJK stack is consistent with the installed application; headings and body copy remain readable. Long copy wraps instead of forcing the window wider.
- Spacing and layout: hierarchy matches the mock. The implementation uses a narrower master panel and vertically stacked form fields to support the 1000 px breakpoint.
- Colors and tokens: existing UOS light surfaces, blue primary actions, gray separators and 6-10 px radii are preserved.
- Image quality and assets: only the existing application logo and system symbolic navigation icons are used; no generated or placeholder artwork is required for this operational screen.
- Copy and content: status labels are more explicit than the source mock. Quota, aliases, ASR hotword and rewrite protection descriptions use user-facing Chinese.

## Comparison history

1. P1: the first implementation forced a 1284 px minimum window and squeezed right-side labels into vertical text. Fixed by reducing the master minimum width and changing text fields to vertical label/input/help groups.
2. P2: four status columns clipped at 1000 px. Fixed by replacing them with a two-line text status cell and shorter explicit labels.
3. Post-fix evidence: `08-final-qa.png` and `10-final-1180.png` show stable 1000/1180 px windows without forced resize or ambiguous icon-only status.

## Remaining polish

- P3: aliases use a comma-separated native entry instead of removable token chips. The interaction is still structured and validated, but a custom GTK token editor would improve large alias sets.
- P3: the narrower 1000 px view requires vertical scrolling to reach all editor actions; this is expected responsive behavior and no persistent control is hidden.

## Verification

- GTK page launch and 1000/1180 px resize checked on the real UOS X11 session.
- Automatic selection populated the editor from the real `terms.yaml`.
- Add/update/delete, protected phrase removal, import validation and free quota were covered by backend tests.
- No GTK runtime errors were emitted during capture.

final result: passed
