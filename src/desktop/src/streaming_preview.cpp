#include "vocotype/desktop/streaming_preview.hpp"

#include <algorithm>
#include <cctype>
#include <vector>

namespace vocotype::desktop {
namespace {

bool ascii_space(unsigned char value) noexcept {
  return std::isspace(value) != 0;
}

bool utf8_boundary(std::string_view value, std::size_t index) noexcept {
  return index == 0 || index == value.size() ||
         (static_cast<unsigned char>(value[index]) & 0xc0U) != 0x80U;
}

std::size_t common_utf8_prefix(std::string_view left,
                               std::string_view right) noexcept {
  const std::size_t limit = std::min(left.size(), right.size());
  std::size_t index = 0;
  while (index < limit && left[index] == right[index])
    ++index;
  while (index > 0 && !utf8_boundary(left, index))
    --index;
  return index;
}

std::size_t utf8_prefix_without_tail(std::string_view text,
                                     std::size_t tail_characters) noexcept {
  std::vector<std::size_t> boundaries{0};
  for (std::size_t index = 1; index <= text.size(); ++index) {
    if (utf8_boundary(text, index))
      boundaries.push_back(index);
  }
  const std::size_t characters = boundaries.size() - 1;
  if (characters <= tail_characters)
    return 0;
  return boundaries[characters - tail_characters];
}

std::size_t last_sentence_boundary(std::string_view text) noexcept {
  std::size_t result = 0;
  for (const std::string_view punctuation :
       {std::string_view("。"), std::string_view("！"),
        std::string_view("？"), std::string_view("；"),
        std::string_view("!"), std::string_view("?"),
        std::string_view(";"), std::string_view("\n")}) {
    std::size_t position = 0;
    while ((position = text.find(punctuation, position)) !=
           std::string_view::npos) {
      result = std::max(result, position + punctuation.size());
      position += punctuation.size();
    }
  }
  return result;
}

} // namespace

bool preview_text_is_blank(std::string_view text) noexcept {
  return std::all_of(text.begin(), text.end(), [](char value) {
    return ascii_space(static_cast<unsigned char>(value));
  });
}

std::string trim_preview_text(std::string_view text) {
  std::size_t begin = 0;
  while (begin < text.size() &&
         ascii_space(static_cast<unsigned char>(text[begin]))) {
    ++begin;
  }
  std::size_t end = text.size();
  while (end > begin &&
         ascii_space(static_cast<unsigned char>(text[end - 1]))) {
    --end;
  }
  return std::string(text.substr(begin, end - begin));
}

std::string merge_preview_text(std::string_view prefix,
                               std::string_view current) {
  if (prefix.empty())
    return std::string(current);
  if (current.empty())
    return std::string(prefix);
  if (current.compare(0, prefix.size(), prefix) == 0)
    return std::string(current);
  if (prefix.size() >= current.size() &&
      prefix.compare(prefix.size() - current.size(), current.size(), current) == 0)
    return std::string(prefix);

  const std::size_t maximum = std::min(prefix.size(), current.size());
  std::size_t overlap = 0;
  for (std::size_t candidate = maximum; candidate > 0; --candidate) {
    const std::size_t prefix_start = prefix.size() - candidate;
    if (!utf8_boundary(prefix, prefix_start) ||
        !utf8_boundary(current, candidate)) {
      continue;
    }
    if (prefix.substr(prefix_start) == current.substr(0, candidate)) {
      overlap = candidate;
      break;
    }
  }
  std::string result(prefix);
  result.append(current.substr(overlap));
  return result;
}

std::string reconcile_final_transcript(std::string_view streaming,
                                       std::string_view offline) {
  const std::string live = trim_preview_text(streaming);
  const std::string final = trim_preview_text(offline);
  if (live.empty())
    return final;
  if (final.empty())
    return live;

  const auto characters = [](std::string_view value) {
    std::size_t count = 0;
    for (std::size_t index = 0; index < value.size(); ++index) {
      if ((static_cast<unsigned char>(value[index]) & 0xc0U) != 0x80U)
        ++count;
    }
    return count;
  };
  const std::size_t live_characters = characters(live);
  const std::size_t final_characters = characters(final);
  if (final_characters * 4 >= live_characters * 3)
    return final;

  if (live.find(final) != std::string::npos)
    return live;

  const std::size_t prefix_bytes = common_utf8_prefix(live, final);
  const std::size_t prefix_characters = characters(
      std::string_view(live).substr(0, prefix_bytes));
  const std::size_t shorter = std::min(live_characters, final_characters);
  if (shorter > 0 && prefix_characters * 5 >= shorter * 3)
    return live;
  return final;
}

void StreamingPreviewTranscript::reset() {
  committed_.clear();
  session_.clear();
  display_.clear();
}

void StreamingPreviewTranscript::begin_recovery() {
  committed_ = display_;
  session_.clear();
}

std::optional<std::string>
StreamingPreviewTranscript::update_session_text(std::string_view text) {
  if (preview_text_is_blank(text))
    return std::nullopt;
  std::string normalized = trim_preview_text(text);
  if (normalized.empty())
    return std::nullopt;
  session_ = std::move(normalized);
  std::string next = merge_preview_text(committed_, session_);
  if (next == display_)
    return std::nullopt;
  display_ = std::move(next);
  return display_;
}

const std::string &StreamingPreviewTranscript::display_text() const noexcept {
  return display_;
}

bool StreamingPreviewTranscript::has_text() const noexcept {
  return !display_.empty();
}

void LiveCommitTranscript::reset() {
  previous_.clear();
  committed_.clear();
}

std::optional<std::string>
LiveCommitTranscript::update_partial(std::string_view text) {
  std::string current = trim_preview_text(text);
  if (current.empty())
    return std::nullopt;
  if (previous_.empty()) {
    previous_ = std::move(current);
    return std::nullopt;
  }

  const std::size_t common_size = common_utf8_prefix(previous_, current);
  previous_ = std::move(current);
  const std::string_view stable(previous_.data(), common_size);
  if (stable.size() < committed_.size() ||
      stable.compare(0, committed_.size(), committed_) != 0) {
    return std::nullopt;
  }

  std::size_t safe_end = last_sentence_boundary(stable);
  const std::size_t lagged_end = utf8_prefix_without_tail(stable, 4);
  if (lagged_end > committed_.size())
    safe_end = std::max(safe_end, lagged_end);
  if (safe_end <= committed_.size())
    return std::nullopt;

  std::string chunk(stable.substr(committed_.size(),
                                  safe_end - committed_.size()));
  committed_.append(chunk);
  return chunk;
}

std::optional<std::string>
LiveCommitTranscript::final_suffix(std::string_view final_text) const {
  if (final_text.compare(0, committed_.size(), committed_) != 0)
    return std::nullopt;
  return std::string(final_text.substr(committed_.size()));
}

const std::string &LiveCommitTranscript::committed_text() const noexcept {
  return committed_;
}

bool LiveCommitTranscript::has_committed_text() const noexcept {
  return !committed_.empty();
}

} // namespace vocotype::desktop
