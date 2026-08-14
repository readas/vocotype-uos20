#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace vocotype::desktop {

[[nodiscard]] bool preview_text_is_blank(std::string_view text) noexcept;
[[nodiscard]] std::string trim_preview_text(std::string_view text);
[[nodiscard]] std::string merge_preview_text(std::string_view prefix,
                                             std::string_view current);
// Prefer the complete streaming transcript when a significantly shorter
// offline final is clearly a truncated version of it. Otherwise the offline
// final remains authoritative because it has punctuation and full context.
[[nodiscard]] std::string reconcile_final_transcript(
    std::string_view streaming, std::string_view offline);

class StreamingPreviewTranscript {
public:
  void reset();
  void begin_recovery();
  [[nodiscard]] std::optional<std::string>
  update_session_text(std::string_view text);
  [[nodiscard]] const std::string &display_text() const noexcept;
  [[nodiscard]] bool has_text() const noexcept;

private:
  std::string committed_;
  std::string session_;
  std::string display_;
};

// Converts revisable cumulative ASR previews into append-only chunks suitable
// for committing to ordinary X11 text fields. A short tail is held back until
// it appears unchanged in a later preview; complete sentence boundaries are
// committed immediately.
class LiveCommitTranscript {
public:
  void reset();
  [[nodiscard]] std::optional<std::string>
  update_partial(std::string_view text);
  [[nodiscard]] std::optional<std::string>
  final_suffix(std::string_view final_text) const;
  [[nodiscard]] const std::string &committed_text() const noexcept;
  [[nodiscard]] bool has_committed_text() const noexcept;

private:
  std::string previous_;
  std::string committed_;
};

} // namespace vocotype::desktop
