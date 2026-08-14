#include "vocotype/desktop/config.hpp"
#include "vocotype/desktop/hotkey.hpp"
#include "vocotype/desktop/ipc.hpp"
#include "vocotype/desktop/recorder_process.hpp"
#include "vocotype/desktop/streaming_preview.hpp"
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XTest.h>
#include <X11/keysym.h>
#include <gdk/gdk.h>
#include <gtk/gtk.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <deque>
#include <filesystem>
#include <functional>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
using vocotype::desktop::Hotkey;
using vocotype::desktop::Json;
namespace {
constexpr int kMaximumCommitChars = 10000;
int captured_x11_error = 0;
int capture_x11_error(Display *, XErrorEvent *event) { captured_x11_error = event->error_code; return 0; }
class SingleInstance {
public:
  SingleInstance() {
    const char *xdg = std::getenv("XDG_RUNTIME_DIR");
    const std::filesystem::path directory = xdg && *xdg ? std::filesystem::path(xdg) / "vocotype-uos" : std::filesystem::path("/tmp") / ("vocotype-uos-" + std::to_string(getuid()));
    std::filesystem::create_directories(directory);
    std::filesystem::permissions(directory, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
    fd_ = open((directory / "daemon.lock").c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    if (fd_ < 0 || flock(fd_, LOCK_EX | LOCK_NB) != 0) throw std::runtime_error("another vocotype-uos-daemon instance is running");
  }
  ~SingleInstance() { if (fd_ >= 0) close(fd_); }
  SingleInstance(const SingleInstance &) = delete;
  SingleInstance &operator=(const SingleInstance &) = delete;
private:
  int fd_ = -1;
};
struct TargetWindow { Window id = None; std::string wm_class; };
struct IdleCall { std::function<void()> function; };
gboolean run_idle_call(gpointer data) { std::unique_ptr<IdleCall> call(static_cast<IdleCall *>(data)); call->function(); return G_SOURCE_REMOVE; }
void on_main(std::function<void()> function) { g_idle_add_full(G_PRIORITY_DEFAULT, run_idle_call, new IdleCall{std::move(function)}, nullptr); }
unsigned int x11_modifiers(const Hotkey &hotkey) {
  unsigned int result = 0; const guint value = static_cast<guint>(hotkey.modifiers);
  if (value & GDK_SHIFT_MASK) result |= ShiftMask;
  if (value & GDK_CONTROL_MASK) result |= ControlMask;
  if (value & GDK_MOD1_MASK) result |= Mod1Mask;
  if (value & GDK_SUPER_MASK) result |= Mod4Mask;
  return result;
}
std::string lowercase(std::string value) { std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); }); return value; }
TargetWindow active_window(Display *display) {
  TargetWindow target; const Atom atom = XInternAtom(display, "_NET_ACTIVE_WINDOW", False); Atom actual = None; int format = 0; unsigned long count = 0, remaining = 0; unsigned char *data = nullptr;
  if (XGetWindowProperty(display, DefaultRootWindow(display), atom, 0, 1, False, XA_WINDOW, &actual, &format, &count, &remaining, &data) == Success && data && count == 1) target.id = *reinterpret_cast<Window *>(data);
  if (data)
    XFree(data);
  if (target.id == None)
    return target;
  XClassHint hint{}; if (XGetClassHint(display, target.id, &hint) != 0) { if (hint.res_name) target.wm_class = hint.res_name; if (hint.res_class) { if (!target.wm_class.empty()) target.wm_class += '.'; target.wm_class += hint.res_class; } if (hint.res_name) XFree(hint.res_name); if (hint.res_class) XFree(hint.res_class); }
  return target;
}
bool window_exists(Display *display, Window window) { if (window == None) return false; XWindowAttributes attributes{}; return XGetWindowAttributes(display, window, &attributes) != 0; }
bool terminal_window(const std::string &wm_class) { const std::string value = lowercase(wm_class); return value.find("terminal") != std::string::npos || value.find("konsole") != std::string::npos; }
bool autorepeat_release(Display *display, const XEvent &event) { if (event.type != KeyRelease || XEventsQueued(display, QueuedAfterReading) == 0) return false; XEvent next{}; XPeekEvent(display, &next); if (next.type != KeyPress || next.xkey.keycode != event.xkey.keycode || next.xkey.time != event.xkey.time) return false; XNextEvent(display, &next); return true; }
struct ClipboardRestore { GtkClipboard *clipboard; std::string committed; std::string previous; };
gboolean restore_clipboard(gpointer data) { std::unique_ptr<ClipboardRestore> restore(static_cast<ClipboardRestore *>(data)); gchar *current = gtk_clipboard_wait_for_text(restore->clipboard); if (current && restore->committed == current) gtk_clipboard_set_text(restore->clipboard, restore->previous.c_str(), -1); if (current) g_free(current); return G_SOURCE_REMOVE; }
std::size_t common_utf8_prefix_bytes(const std::string &left,
                                     const std::string &right) {
  std::size_t offset = 0;
  while (offset < left.size() && offset < right.size()) {
    const char *left_current = left.c_str() + offset;
    const char *right_current = right.c_str() + offset;
    if (g_utf8_get_char(left_current) != g_utf8_get_char(right_current)) break;
    const std::size_t next = static_cast<std::size_t>(g_utf8_next_char(left_current) - left.c_str());
    if (next <= offset) break;
    offset = next;
  }
  return offset;
}
void install_default_config(const std::string &name) {
  const std::filesystem::path destination = vocotype::desktop::config_dir() / name;
  if (std::filesystem::is_regular_file(destination)) return;
  const std::filesystem::path source = std::filesystem::path("/usr/share/vocotype/uos") / name;
  if (!std::filesystem::is_regular_file(source)) return;
  std::filesystem::create_directories(destination.parent_path());
  std::error_code error;
  std::filesystem::copy_file(source, destination, std::filesystem::copy_options::none, error);
  if (error && !std::filesystem::is_regular_file(destination)) throw std::runtime_error("cannot install default configuration: " + name);
  std::filesystem::permissions(destination, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, std::filesystem::perm_options::replace);
}
bool json_bool(const Json &object, const char *key, bool fallback) {
  const auto value = object.find(key);
  if (value == object.end())
    return fallback;
  if (value->is_boolean())
    return value->get<bool>();
  if (value->is_number())
    return value->get<double>() != 0.0;
  return fallback;
}
std::filesystem::path model_cache_root() {
  if (const char *configured = std::getenv("MODELSCOPE_CACHE");
      configured && *configured)
    return std::filesystem::path(configured) / "models";
  return vocotype::desktop::home_path() / ".cache/modelscope/hub/models";
}
bool recognition_models_available() {
  const auto root = model_cache_root();
  return std::filesystem::is_regular_file(
             root / "iic/speech_paraformer-large-contextual_asr_nat-zh-cn-16k-common-vocab8404-onnx/model_quant.onnx") &&
         std::filesystem::is_regular_file(
             root / "iic/speech_paraformer-large_asr_nat-zh-cn-16k-common-vocab8404-online-onnx/model_quant.onnx") &&
         std::filesystem::is_regular_file(
             root / "iic/speech_paraformer-large_asr_nat-zh-cn-16k-common-vocab8404-online-onnx/decoder_quant.onnx") &&
         std::filesystem::is_regular_file(
             root / "iic/speech_fsmn_vad_zh-cn-16k-common-onnx/model_quant.onnx") &&
         std::filesystem::is_regular_file(
             root / "iic/punc_ct-transformer_zh-cn-common-vocab272727-onnx/model_quant.onnx");
}
void prewarm_streaming_worker(const std::string &socket) {
  const gint64 started_at = g_get_monotonic_time();
  try {
    const Json started = vocotype::desktop::unix_json_request(
        socket, {{"type", "asr_preview_start"}}, 45000);
    const std::string session = started.value("session_id", "");
    if (!started.value("success", false) || session.empty()) {
      std::cerr << "vocotype-uos-daemon: streaming prewarm unavailable\n";
      return;
    }
    (void)vocotype::desktop::unix_json_request(
        socket,
        {{"type", "asr_preview_close"}, {"session_id", session},
         {"flush", false}},
        5000);
    std::cerr << "vocotype-uos-daemon: streaming prewarm_ms="
              << (g_get_monotonic_time() - started_at) / 1000 << '\n';
  } catch (const std::exception &error) {
    std::cerr << "vocotype-uos-daemon: streaming prewarm failed: "
              << error.what() << '\n';
  }
}
enum class Mode { transcribe, polish, command };
void append_recognition_history(const std::string &text, Mode mode) {
  if (text.empty()) return;
  const std::filesystem::path path = vocotype::desktop::config_dir() / "history.jsonl";
  std::filesystem::create_directories(path.parent_path());
  std::ofstream output(path, std::ios::app);
  if (!output) return;
  const char *mode_name = mode == Mode::polish ? "polish" : mode == Mode::command ? "command" : "transcribe";
  output << Json{{"created_at", static_cast<std::int64_t>(std::time(nullptr))},
                 {"mode", mode_name}, {"text", text}}.dump() << '\n';
  output.close();
  std::ifstream input(path);
  std::deque<std::string> recent;
  std::string line;
  while (std::getline(input, line)) {
    if (!line.empty()) recent.push_back(std::move(line));
    if (recent.size() > 500) recent.pop_front();
  }
  input.close();
  std::ofstream compacted(path, std::ios::trunc);
  for (const std::string &entry : recent) compacted << entry << '\n';
  compacted.close();
  std::filesystem::permissions(path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, std::filesystem::perm_options::replace);
}
struct Binding { Hotkey hotkey; Mode mode; KeyCode code = 0; };
class Daemon {
public:
  Daemon(Display *display, std::array<Hotkey, 3> hotkeys,
         bool live_commit_enabled)
      : display_(display),
        socket_(vocotype::desktop::backend_socket_path()),
        live_commit_enabled_(live_commit_enabled) {
    bindings_ = {{{hotkeys[0], Mode::transcribe, 0}, {hotkeys[1], Mode::polish, 0}, {hotkeys[2], Mode::command, 0}}};
    overlay_ = gtk_window_new(GTK_WINDOW_POPUP); gtk_window_set_decorated(GTK_WINDOW(overlay_), FALSE); gtk_window_set_resizable(GTK_WINDOW(overlay_), FALSE); gtk_window_set_skip_taskbar_hint(GTK_WINDOW(overlay_), TRUE); gtk_window_set_skip_pager_hint(GTK_WINDOW(overlay_), TRUE); gtk_window_set_keep_above(GTK_WINDOW(overlay_), TRUE); gtk_window_set_accept_focus(GTK_WINDOW(overlay_), FALSE); gtk_window_set_type_hint(GTK_WINDOW(overlay_), GDK_WINDOW_TYPE_HINT_NOTIFICATION); gtk_widget_set_name(overlay_, "vocotype-overlay"); gtk_widget_set_app_paintable(overlay_, TRUE); if (GdkScreen *screen = gdk_screen_get_default()) { if (GdkVisual *visual = gdk_screen_get_rgba_visual(screen)) gtk_widget_set_visual(overlay_, visual); }
    GtkCssProvider *css = gtk_css_provider_new(); const char *style = "#vocotype-overlay { background-color: transparent; } #vocotype-hud { background-color: rgba(16, 20, 24, 0.95); border: 1px solid rgba(255,255,255,0.14); border-radius: 16px; } #vocotype-status { color: #f2f5f7; font-size: 14px; font-weight: 500; } #vocotype-transcript { color: #aeb7c2; font-size: 12px; border-top: 1px solid rgba(255,255,255,0.09); padding-top: 7px; }"; gtk_css_provider_load_from_data(css, style, -1, nullptr); gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION); g_object_unref(css);
    GtkWidget *frame = gtk_event_box_new(); gtk_widget_set_name(frame, "vocotype-hud"); gtk_container_add(GTK_CONTAINER(overlay_), frame);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0); gtk_widget_set_size_request(box, 272, -1); gtk_widget_set_margin_start(box, 16); gtk_widget_set_margin_end(box, 16); gtk_widget_set_margin_top(box, 9); gtk_widget_set_margin_bottom(box, 9); gtk_container_add(GTK_CONTAINER(frame), box);
    GtkWidget *main_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12); gtk_widget_set_size_request(main_row, -1, 36); gtk_box_pack_start(GTK_BOX(box), main_row, FALSE, FALSE, 0);
    wave_ = gtk_drawing_area_new(); gtk_widget_set_size_request(wave_, 178, 32); gtk_widget_set_valign(wave_, GTK_ALIGN_CENTER); gtk_box_pack_start(GTK_BOX(main_row), wave_, TRUE, TRUE, 0); g_signal_connect(wave_, "draw", G_CALLBACK(+[](GtkWidget *widget, cairo_t *context, gpointer data) { return static_cast<Daemon *>(data)->draw_wave(widget, context); }), this);
    label_ = gtk_label_new(""); gtk_widget_set_name(label_, "vocotype-status"); gtk_label_set_xalign(GTK_LABEL(label_), 1.0F); gtk_label_set_single_line_mode(GTK_LABEL(label_), TRUE); gtk_label_set_ellipsize(GTK_LABEL(label_), PANGO_ELLIPSIZE_END); gtk_box_pack_end(GTK_BOX(main_row), label_, FALSE, FALSE, 0);
    level_history_.assign(kWaveSamples, 0.035); wave_timer_ = g_timeout_add(33, +[](gpointer data) -> gboolean { auto *self = static_cast<Daemon *>(data); if (gtk_widget_get_visible(self->overlay_)) { if (g_get_monotonic_time() - self->last_waveform_us_ > 120000) self->sample_audio_level(); gtk_widget_queue_draw(self->wave_); } return G_SOURCE_CONTINUE; }, this); escape_code_ = XKeysymToKeycode(display_, XK_Escape);
    GtkIconTheme *icon_theme = gtk_icon_theme_get_default(); const char *tray_icon = icon_theme && gtk_icon_theme_has_icon(icon_theme, "vocotype") ? "vocotype" : "audio-input-microphone"; tray_ = gtk_status_icon_new_from_icon_name(tray_icon); gtk_status_icon_set_tooltip_text(tray_, "VoCoType UOS20 语音输入"); gtk_status_icon_set_visible(tray_, TRUE);
    g_signal_connect(tray_, "activate", G_CALLBACK(+[](GtkStatusIcon *, gpointer data) { static_cast<Daemon *>(data)->open_settings(); }), this);
    g_signal_connect(tray_, "popup-menu", G_CALLBACK(+[](GtkStatusIcon *icon, guint button, guint time, gpointer data) { static_cast<Daemon *>(data)->show_tray_menu(icon, button, time); }), this);
  }
  ~Daemon() { if (wave_timer_) g_source_remove(wave_timer_); cancel(false); if (tray_) g_object_unref(tray_); }
  bool running() const { return running_; }
  void grab_hotkeys() {
    captured_x11_error = 0; auto previous = XSetErrorHandler(capture_x11_error);
    for (Binding &binding : bindings_) {
      binding.code = XKeysymToKeycode(display_, static_cast<KeySym>(binding.hotkey.keyval));
      if (!binding.code) { XSetErrorHandler(previous); throw std::runtime_error("configured hotkey is unavailable in X11"); }
      for (const unsigned int lock : {0U, static_cast<unsigned int>(LockMask), static_cast<unsigned int>(Mod2Mask), static_cast<unsigned int>(LockMask | Mod2Mask)}) XGrabKey(display_, binding.code, x11_modifiers(binding.hotkey) | lock, DefaultRootWindow(display_), False, GrabModeAsync, GrabModeAsync);
    }
    XSync(display_, False); XSetErrorHandler(previous);
    if (captured_x11_error == BadAccess) throw std::runtime_error("one of the configured hotkeys is already used by another application");
    if (captured_x11_error != 0) throw std::runtime_error("failed to register configured X11 hotkeys");
  }
  void handle_event(const XEvent &event) {
    if (event.type == KeyPress && event.xkey.keycode == escape_code_ && state_ != State::idle) { cancel(true); return; }
    if (event.type == KeyPress && state_ == State::idle) {
      const unsigned int modifiers = event.xkey.state & (ShiftMask | ControlMask | Mod1Mask | Mod4Mask);
      for (std::size_t index = 0; index < bindings_.size(); ++index) {
        if (event.xkey.keycode == bindings_[index].code && modifiers == x11_modifiers(bindings_[index].hotkey)) { active_binding_ = static_cast<int>(index); active_mode_ = bindings_[index].mode; start_recording(); return; }
      }
    } else if (event.type == KeyRelease && state_ == State::recording && active_binding_ >= 0 && event.xkey.keycode == bindings_[static_cast<std::size_t>(active_binding_)].code) finish_recording();
  }
private:
  enum class State { idle, recording, finalizing };
  static constexpr std::size_t kWaveSamples = 24;
  void sample_audio_level() {
    double sample = 0.025;
    if (state_ == State::recording) {
      displayed_level_ += (target_level_ - displayed_level_) * 0.42;
      sample = std::max(0.025, std::min(1.0, displayed_level_));
      target_level_ *= 0.82;
    } else if (state_ == State::finalizing) {
      displayed_level_ *= 0.72;
      sample = std::max(0.025, displayed_level_);
    }
    level_history_.push_back(sample);
    while (level_history_.size() > kWaveSamples) level_history_.pop_front();
  }
  void append_waveform_samples(const std::string &payload) {
    try {
      const Json values = Json::parse(payload);
      if (!values.is_array()) return;
      for (const Json &value : values) {
        if (!value.is_number()) continue;
        level_history_.push_back(std::max(0.025, std::min(1.0, value.get<double>())));
        while (level_history_.size() > kWaveSamples) level_history_.pop_front();
      }
      last_waveform_us_ = g_get_monotonic_time();
    } catch (const std::exception &) {
    }
  }
  gboolean draw_wave(GtkWidget *widget, cairo_t *context) {
    const double width = static_cast<double>(gtk_widget_get_allocated_width(widget)); const double height = static_cast<double>(gtk_widget_get_allocated_height(widget));
    double red = 0.22, green = 0.84, blue = 0.55; if (active_mode_ == Mode::polish) { red = 0.65; green = 0.48; blue = 0.98; } else if (active_mode_ == Mode::command) { red = 0.25; green = 0.68; blue = 0.96; }
    cairo_set_source_rgba(context, red, green, blue, state_ == State::idle ? 0.55 : 0.95);
    cairo_arc(context, 9.0, height / 2.0, 5.0, 0.0, 2.0 * M_PI); cairo_fill(context);
    cairo_set_source_rgba(context, red, green, blue, 0.18); cairo_set_line_width(context, 2.0); cairo_arc(context, 9.0, height / 2.0, 9.0, 0.0, 2.0 * M_PI); cairo_stroke(context);
    const double start = 27.0; const double available = std::max(1.0, width - start - 2.0); const double spacing = available / static_cast<double>(kWaveSamples - 1);
    const auto [minimum_level, maximum_level] = std::minmax_element(level_history_.begin(), level_history_.end());
    const double observed_range = level_history_.empty() ? 0.0 : *maximum_level - *minimum_level;
    const double visual_range = std::max(0.045, observed_range);
    cairo_set_line_width(context, 3.0); cairo_set_line_cap(context, CAIRO_LINE_CAP_ROUND);
    for (std::size_t index = 0; index < level_history_.size(); ++index) {
      const double age = static_cast<double>(index + 1) / static_cast<double>(level_history_.size());
      const double adaptive_level = observed_range < 0.006 ? 0.035 : std::max(0.0, std::min(1.0, (level_history_[index] - *minimum_level) / visual_range));
      const double amplitude = std::sqrt(adaptive_level);
      const double bar_height = std::max(2.5, 2.5 + amplitude * (height - 7.0)); const double x = start + static_cast<double>(index) * spacing;
      cairo_set_source_rgba(context, red, green, blue, 0.34 + age * 0.62);
      cairo_move_to(context, x, (height - bar_height) / 2.0); cairo_line_to(context, x, (height + bar_height) / 2.0); cairo_stroke(context);
    }
    return FALSE;
  }
  void position_overlay() { GdkScreen *screen = gdk_screen_get_default(); if (!screen) return; GtkRequisition minimum{}, natural{}; gtk_widget_get_preferred_size(overlay_, &minimum, &natural); const int x = std::max(16, (gdk_screen_get_width(screen) - natural.width) / 2); const int y = std::max(16, gdk_screen_get_height(screen) - natural.height - 84); gtk_window_move(GTK_WINDOW(overlay_), x, y); }
  void set_transcript(const std::string &text) { transcript_text_ = text; }
  void show_tray_menu(GtkStatusIcon *icon, guint button, guint time) {
    GtkWidget *menu = gtk_menu_new(); GtkWidget *settings = gtk_menu_item_new_with_label("设置…"); gtk_menu_shell_append(GTK_MENU_SHELL(menu), settings); g_signal_connect(settings, "activate", G_CALLBACK(+[](GtkMenuItem *, gpointer data) { static_cast<Daemon *>(data)->open_settings(); }), this);
    GtkWidget *history = gtk_menu_item_new_with_label("识别历史"); gtk_menu_shell_append(GTK_MENU_SHELL(menu), history); g_signal_connect(history, "activate", G_CALLBACK(+[](GtkMenuItem *, gpointer data) { static_cast<Daemon *>(data)->open_settings("history"); }), this);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    GtkWidget *quit = gtk_menu_item_new_with_label("退出"); gtk_menu_shell_append(GTK_MENU_SHELL(menu), quit); g_signal_connect(quit, "activate", G_CALLBACK(+[](GtkMenuItem *, gpointer data) { static_cast<Daemon *>(data)->running_ = false; }), this);
    g_signal_connect_swapped(menu, "selection-done", G_CALLBACK(gtk_widget_destroy), menu); gtk_widget_show_all(menu); gtk_menu_popup(GTK_MENU(menu), nullptr, nullptr, gtk_status_icon_position_menu, icon, button, time);
  }
  void open_settings(const std::string &page = "") {
    const std::string executable = vocotype::desktop::find_executable("vocotype-settings", {vocotype::desktop::home_path() / ".local/bin/vocotype-settings", "/usr/bin/vocotype-settings"});
    if (executable.empty()) { show("设置中心未安装"); hide_after(2500); return; }
    gchar *arguments[] = {const_cast<gchar *>(executable.c_str()), nullptr}; GError *error = nullptr;
    gchar **environment = g_get_environ(); if (!page.empty()) environment = g_environ_setenv(environment, "VOCOTYPE_SETTINGS_PAGE", page.c_str(), TRUE);
    if (!g_spawn_async(nullptr, arguments, environment, G_SPAWN_SEARCH_PATH, nullptr, nullptr, nullptr, &error)) { show(std::string("无法打开设置：") + (error ? error->message : "unknown")); hide_after(3000); if (error) g_error_free(error); } g_strfreev(environment);
  }
  void show(const std::string &text) { gtk_label_set_text(GTK_LABEL(label_), text.c_str()); gtk_widget_show_all(overlay_); position_overlay(); g_idle_add(+[](gpointer data) -> gboolean { static_cast<Daemon *>(data)->position_overlay(); return G_SOURCE_REMOVE; }, this); }
  void hide_after(unsigned int ms) { using Request = std::pair<Daemon *, std::uint64_t>; g_timeout_add(ms, [](gpointer data) { std::unique_ptr<Request> request(static_cast<Request *>(data)); if (request->first->generation_.load() == request->second) gtk_widget_hide(request->first->overlay_); return G_SOURCE_REMOVE; }, new Request(this, generation_.load())); }
  void grab_escape(bool enabled) { if (!escape_code_) return; if (enabled) XGrabKey(display_, escape_code_, 0, DefaultRootWindow(display_), False, GrabModeAsync, GrabModeAsync); else XUngrabKey(display_, escape_code_, AnyModifier, DefaultRootWindow(display_)); XSync(display_, False); }
  void fail(const std::string &message) { ++generation_; if (recorder_) recorder_->cancel_async(); recorder_.reset(); if (!stream_live_text_.empty()) (void)replace_live_text(""); stream_live_text_.clear(); state_ = State::idle; target_level_ = 0.0; active_binding_ = -1; grab_escape(false); restore_stream_clipboard(); live_commit_.reset(); show(message); hide_after(4000); }
  void restore_stream_clipboard() {
    if (!stream_clipboard_captured_)
      return;
    GtkClipboard *clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    g_timeout_add(2000, restore_clipboard,
                  new ClipboardRestore{clipboard, stream_clipboard_value_,
                                       stream_previous_clipboard_});
    stream_clipboard_captured_ = false;
    stream_clipboard_value_.clear();
    stream_previous_clipboard_.clear();
  }
  bool paste_live_chunk(const std::string &text) {
    if (text.empty())
      return true;
    if (!window_exists(display_, target_.id) || !focus_target())
      return false;
    GtkClipboard *clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    if (!stream_clipboard_captured_) {
      gchar *old_text = gtk_clipboard_wait_for_text(clipboard);
      stream_previous_clipboard_ = old_text ? old_text : "";
      if (old_text)
        g_free(old_text);
      stream_clipboard_captured_ = true;
    }
    stream_clipboard_value_ = text;
    gtk_clipboard_set_text(clipboard, text.c_str(), -1);
    const KeyCode control = XKeysymToKeycode(display_, XK_Control_L);
    const KeyCode shift = XKeysymToKeycode(display_, XK_Shift_L);
    const KeyCode v = XKeysymToKeycode(display_, XK_V);
    const bool terminal = terminal_window(target_.wm_class);
    XTestFakeKeyEvent(display_, control, True, CurrentTime);
    if (terminal)
      XTestFakeKeyEvent(display_, shift, True, CurrentTime);
    XTestFakeKeyEvent(display_, v, True, CurrentTime);
    XTestFakeKeyEvent(display_, v, False, CurrentTime);
    if (terminal)
      XTestFakeKeyEvent(display_, shift, False, CurrentTime);
    XTestFakeKeyEvent(display_, control, False, CurrentTime);
    XFlush(display_);
    return true;
  }
  bool replace_live_text(const std::string &text) {
    if (text == stream_live_text_) return true;
    if (terminal_window(target_.wm_class)) {
      const auto chunk = live_commit_.update_partial(text);
      return !chunk || chunk->empty() || paste_live_chunk(*chunk);
    }
    if (!window_exists(display_, target_.id) || !focus_target()) return false;
    const std::size_t prefix = common_utf8_prefix_bytes(stream_live_text_, text);
    const std::string old_tail = stream_live_text_.substr(prefix);
    const std::string new_tail = text.substr(prefix);
    const glong old_characters = g_utf8_strlen(old_tail.c_str(), -1);
    const KeyCode shift = XKeysymToKeycode(display_, XK_Shift_L);
    const KeyCode left = XKeysymToKeycode(display_, XK_Left);
    for (glong index = 0; index < old_characters; ++index) {
      XTestFakeKeyEvent(display_, shift, True, CurrentTime);
      XTestFakeKeyEvent(display_, left, True, CurrentTime);
      XTestFakeKeyEvent(display_, left, False, CurrentTime);
      XTestFakeKeyEvent(display_, shift, False, CurrentTime);
    }
    XFlush(display_);
    if (new_tail.empty() && old_characters > 0) {
      const KeyCode backspace = XKeysymToKeycode(display_, XK_BackSpace);
      XTestFakeKeyEvent(display_, backspace, True, CurrentTime);
      XTestFakeKeyEvent(display_, backspace, False, CurrentTime);
      XFlush(display_);
    } else if (!new_tail.empty() && !paste_live_chunk(new_tail)) {
      return false;
    }
    stream_live_text_ = text;
    return true;
  }
  void cancel(bool notify) { ++generation_; if (recorder_) recorder_->cancel_async(); recorder_.reset(); if (!stream_live_text_.empty()) (void)replace_live_text(""); stream_live_text_.clear(); state_ = State::idle; target_level_ = 0.0; active_binding_ = -1; grab_escape(false); restore_stream_clipboard(); live_commit_.reset(); set_transcript(""); if (notify) { show("已取消"); hide_after(300); } else gtk_widget_hide(overlay_); }
  void start_recording() {
    if (!recognition_models_available()) {
      set_transcript("首次使用需要下载离线识别模型");
      show("请在设置的“概览与安装”中点击下载 / 修复");
      hide_after(5000);
      open_settings();
      active_binding_ = -1;
      return;
    }
    target_ = active_window(display_); if (target_.id == None) { fail("未找到可输入的目标窗口"); return; }
    recorder_path_ = vocotype::desktop::find_executable("vocotype-audio-recorder", {vocotype::desktop::home_path() / ".local/lib/vocotype-native/bin/vocotype-audio-recorder", "/usr/libexec/vocotype-audio-recorder", "/usr/lib/vocotype/vocotype-audio-recorder"}); if (recorder_path_.empty()) { fail("找不到录音器，请先安装 VoCoType UOS20"); return; }
    const std::uint64_t generation = ++generation_; state_ = State::recording; target_level_ = 0.0; displayed_level_ = 0.0; level_history_.assign(kWaveSamples, 0.025); live_commit_.reset(); stream_live_text_.clear(); stream_clipboard_captured_ = false; stream_clipboard_value_.clear(); stream_previous_clipboard_.clear(); set_transcript(""); grab_escape(true); show("正在准备"); recorder_ = std::make_unique<vocotype::desktop::RecorderProcess>();
    const std::string socket = socket_; const std::filesystem::path config = vocotype::desktop::runtime_config_path(); std::thread([socket, config] { (void)vocotype::desktop::ensure_native_core(socket, config, 45000); }).detach();
    try { recorder_->start(recorder_path_, [this, generation](const std::string &type, const std::string &value) { on_main([this, generation, type, value] { if (generation != generation_) return; if (type == "partial" && !value.empty()) { if (live_commit_enabled_ && active_mode_ == Mode::transcribe && !replace_live_text(value)) { fail("实时上屏失败：无法恢复原输入窗口"); return; } show(active_mode_ == Mode::polish ? "识别·润色" : active_mode_ == Mode::command ? "识别·命令" : "实时识别"); } else if (type == "level") { try { target_level_ = std::max(0.0, std::min(1.0, std::stod(value))); } catch (const std::exception &) {} } else if (type == "waveform") append_waveform_samples(value); else if (type == "recording") show(active_mode_ == Mode::polish ? "聆听·润色" : active_mode_ == Mode::command ? "聆听·命令" : "正在聆听"); else if (type == "preview_recovering") show("正在恢复"); else if (type == "preview_unavailable") { std::cerr << "vocotype-uos-daemon: streaming preview unavailable: " << value << '\n'; show("预览不可用"); } else if (type == "error") fail("录音失败：" + value); }); }); } catch (const std::exception &error) { fail(std::string("启动录音失败：") + error.what()); }
  }
  void finish_recording() {
    state_ = State::finalizing; target_level_ = 0.0; show(active_mode_ == Mode::polish ? "正在识别并润色…" : active_mode_ == Mode::command ? "正在识别安全命令…" : "正在完成识别…"); const std::uint64_t generation = generation_; const Mode mode = active_mode_; auto recorder = std::move(recorder_);
    std::thread([this, generation, mode, recorder = std::move(recorder)]() mutable {
      std::string audio_path;
      try {
        audio_path = recorder->stop(); if (audio_path.empty()) throw std::runtime_error("录音未生成音频");
        if (!vocotype::desktop::ensure_native_core(socket_, vocotype::desktop::runtime_config_path(), 45000)) throw std::runtime_error("本地识别引擎不可用");
        Json result = vocotype::desktop::unix_json_request(socket_, {{"type", "transcribe"}, {"audio_path", audio_path}}, 120000);
        std::remove(audio_path.c_str()); audio_path.clear();
        bool success = result.value("success", false); std::string text = result.value("text", ""); std::string error = result.value("error", "离线识别失败"); bool polish_unavailable = false;
        if (success && !text.empty() && mode == Mode::polish) {
          const Json capabilities = vocotype::desktop::unix_json_request(socket_, {{"type", "capabilities"}}, 5000);
          if (capabilities.value("success", false) && capabilities.value("features", Json::object()).value("slm_enabled", false)) {
            const Json polished = vocotype::desktop::unix_json_request(socket_, {{"type", "polish_text"}, {"text", text}}, 120000);
            if (polished.value("success", false) && !polished.value("text", "").empty()) text = polished.value("text", text); else polish_unavailable = true;
          } else polish_unavailable = true;
        }
        on_main([this, generation, mode, success, text, error, polish_unavailable] {
          if (generation != generation_) return;
          if (!success || text.empty()) { fail(error); return; }
          std::string final_text = text;
          if (mode == Mode::transcribe && live_commit_enabled_ &&
              !stream_live_text_.empty()) {
            final_text = vocotype::desktop::reconcile_final_transcript(
                stream_live_text_, text);
            std::cerr << "vocotype-uos-daemon: transcript_chars streaming="
                      << g_utf8_strlen(stream_live_text_.c_str(), -1)
                      << " offline=" << g_utf8_strlen(text.c_str(), -1)
                      << " selected="
                      << (final_text == text ? "offline" : "streaming")
                      << '\n';
          }
          append_recognition_history(final_text, mode);
          if (mode == Mode::command) apply_command(final_text); else commit(final_text, polish_unavailable);
        });
      } catch (const std::exception &error) {
        if (!audio_path.empty()) std::remove(audio_path.c_str());
        on_main([this, generation, message = std::string(error.what())] { if (generation == generation_) fail("识别失败：" + message); });
      }
    }).detach();
  }
  bool focus_target() {
    if (!window_exists(display_, target_.id)) return false;
    XRaiseWindow(display_, target_.id); XSetInputFocus(display_, target_.id, RevertToParent, CurrentTime); XSync(display_, False);
    Window focused = None; int revert = 0; XGetInputFocus(display_, &focused, &revert); return focused == target_.id;
  }
  void apply_command(std::string text) {
    text.erase(std::remove_if(text.begin(), text.end(), [](unsigned char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }), text.end());
    for (const std::string punctuation : {"。", "！", "？", "，", ".", "!", "?", ","}) while (text.size() >= punctuation.size() && text.compare(text.size() - punctuation.size(), punctuation.size(), punctuation) == 0) text.erase(text.size() - punctuation.size());
    if (text == "取消" || text == "取消操作") { cancel(true); return; }
    set_transcript(text);
    KeySym symbol = NoSymbol;
    if (text == "回车" || text == "换行" || text == "按回车键") symbol = XK_Return;
    else if (text == "制表键" || text == "下一个输入框" || text == "按Tab键" || text == "Tab") symbol = XK_Tab;
    else if (text == "退格" || text == "删除一个字" || text == "按退格键") symbol = XK_BackSpace;
    if (symbol == NoSymbol) { GtkClipboard *clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD); gtk_clipboard_set_text(clipboard, text.c_str(), -1); fail("未识别为安全命令，识别文字已复制"); return; }
    if (!focus_target()) { fail("无法恢复原窗口焦点，命令未执行"); return; }
    const KeyCode code = XKeysymToKeycode(display_, symbol); XTestFakeKeyEvent(display_, code, True, CurrentTime); XTestFakeKeyEvent(display_, code, False, CurrentTime); XFlush(display_);
    state_ = State::idle; target_level_ = 0.0; active_binding_ = -1; grab_escape(false); show("命令已执行"); hide_after(800);
  }
  void commit(const std::string &text, bool polish_unavailable = false) {
    if (static_cast<int>(g_utf8_strlen(text.c_str(), -1)) > kMaximumCommitChars) { fail("识别结果过长，已拒绝自动输入"); return; }
    if (live_commit_enabled_ && active_mode_ == Mode::transcribe &&
        !stream_live_text_.empty() && !terminal_window(target_.wm_class)) {
      if (!replace_live_text(text)) { fail("无法修正最终识别文字"); return; }
      state_ = State::idle; target_level_ = 0.0; active_binding_ = -1;
      grab_escape(false); restore_stream_clipboard();
      show("已完成"); hide_after(650); live_commit_.reset(); stream_live_text_.clear();
      return;
    }
    if (live_commit_enabled_ && active_mode_ == Mode::transcribe &&
        live_commit_.has_committed_text()) {
      const auto suffix = live_commit_.final_suffix(text);
      if (!suffix) {
        GtkClipboard *clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
        gtk_clipboard_set_text(clipboard, text.c_str(), -1);
        stream_clipboard_captured_ = false;
        state_ = State::idle; target_level_ = 0.0; active_binding_ = -1;
        grab_escape(false); set_transcript(text);
        show("最终识别有修订 · 完整结果已复制"); hide_after(2200);
        live_commit_.reset();
        return;
      }
      if (!paste_live_chunk(*suffix)) { fail("无法提交最终识别文本"); return; }
      state_ = State::idle; target_level_ = 0.0; active_binding_ = -1;
      grab_escape(false); set_transcript(text); restore_stream_clipboard();
      show("实时输入完成"); hide_after(800); live_commit_.reset();
      return;
    }
    if (!window_exists(display_, target_.id)) { GtkClipboard *clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD); gtk_clipboard_set_text(clipboard, text.c_str(), -1); fail("原目标窗口已关闭，文字已复制"); return; }
    GtkClipboard *clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD); gtk_clipboard_set_text(clipboard, text.c_str(), -1);
    if (!focus_target()) { fail("无法恢复原窗口焦点，文字已复制"); return; }
    const KeyCode control = XKeysymToKeycode(display_, XK_Control_L); const KeyCode shift = XKeysymToKeycode(display_, XK_Shift_L); const KeyCode v = XKeysymToKeycode(display_, XK_V); const bool terminal = terminal_window(target_.wm_class); XTestFakeKeyEvent(display_, control, True, CurrentTime); if (terminal) XTestFakeKeyEvent(display_, shift, True, CurrentTime); XTestFakeKeyEvent(display_, v, True, CurrentTime); XTestFakeKeyEvent(display_, v, False, CurrentTime); if (terminal) XTestFakeKeyEvent(display_, shift, False, CurrentTime); XTestFakeKeyEvent(display_, control, False, CurrentTime); XFlush(display_);
    state_ = State::idle; target_level_ = 0.0; active_binding_ = -1; grab_escape(false); set_transcript(text); show(polish_unavailable ? "AI 润色未配置 · 已输入原转写并复制" : "已输入 · 结果已复制"); hide_after(polish_unavailable ? 1600 : 1000);
  }
  Display *display_; std::array<Binding, 3> bindings_{}; int active_binding_ = -1; Mode active_mode_ = Mode::transcribe; KeyCode escape_code_ = 0; GtkWidget *overlay_ = nullptr; GtkWidget *wave_ = nullptr; GtkWidget *label_ = nullptr; GtkStatusIcon *tray_ = nullptr; guint wave_timer_ = 0; double target_level_ = 0.0; double displayed_level_ = 0.0; gint64 last_waveform_us_ = 0; std::deque<double> level_history_; TargetWindow target_; std::string socket_, recorder_path_; std::unique_ptr<vocotype::desktop::RecorderProcess> recorder_; vocotype::desktop::LiveCommitTranscript live_commit_; std::string transcript_text_, stream_previous_clipboard_, stream_clipboard_value_, stream_live_text_; State state_ = State::idle; std::atomic_uint64_t generation_{0}; bool stream_clipboard_captured_ = false; bool live_commit_enabled_ = true; bool running_ = true;
};
int doctor() { Display *display = XOpenDisplay(nullptr); if (!display) { std::cerr << "x11=unavailable\n"; return 1; } int event = 0, error = 0, major = 0, minor = 0; const bool xtest = XTestQueryExtension(display, &event, &error, &major, &minor) != 0; XCloseDisplay(display); const std::string recorder = vocotype::desktop::find_executable("vocotype-audio-recorder", {vocotype::desktop::home_path() / ".local/lib/vocotype-native/bin/vocotype-audio-recorder", "/usr/libexec/vocotype-audio-recorder"}); const std::string core = vocotype::desktop::find_executable("vocotype-core", {vocotype::desktop::home_path() / ".local/lib/vocotype-streaming/bin/vocotype-core", "/usr/libexec/vocotype-core"}); const auto models = vocotype::desktop::home_path() / ".cache/modelscope/hub/models"; const bool asr = std::filesystem::is_directory(models / "iic/speech_paraformer-large-contextual_asr_nat-zh-cn-16k-common-vocab8404-onnx"); const bool streaming = std::filesystem::is_directory(models / "iic/speech_paraformer-large_asr_nat-zh-cn-16k-common-vocab8404-online-onnx"); const bool vad = std::filesystem::is_directory(models / "iic/speech_fsmn_vad_zh-cn-16k-common-onnx"); const bool punc = std::filesystem::is_directory(models / "iic/punc_ct-transformer_zh-cn-common-vocab272727-onnx"); const bool config = std::filesystem::is_regular_file(vocotype::desktop::runtime_config_path()); std::cout << "x11=ok\nxtest=" << (xtest ? "ok" : "missing") << "\nrecorder=" << (recorder.empty() ? "missing" : "ok") << "\ncore=" << (core.empty() ? "missing" : "ok") << "\nconfig=" << (config ? "ok" : "missing") << "\nasr_model=" << (asr ? "ok" : "missing") << "\nstreaming_model=" << (streaming ? "ok" : "missing") << "\nvad_model=" << (vad ? "ok" : "missing") << "\npunc_model=" << (punc ? "ok" : "missing") << '\n'; return xtest && !recorder.empty() && !core.empty() && config && asr && streaming && vad && punc ? 0 : 1; }
}
int main(int argc, char **argv) {
  if (argc == 2 && std::string(argv[1]) == "--doctor")
    return doctor();
  gtk_init(&argc, &argv);
  Display *display = XOpenDisplay(nullptr);
  if (!display) {
    std::cerr << "cannot open X11 display\n";
    return 1;
  }
  try { SingleInstance instance; install_default_config("config.json"); install_default_config("uos.json"); const Json config = vocotype::desktop::read_json_file(vocotype::desktop::config_dir() / "uos.json", true); const Json hotkeys = config.value("hotkeys", Json::object()); const Json shared = vocotype::desktop::read_json_file(vocotype::desktop::runtime_config_path(), true); const bool live_commit = json_bool(shared.value("asr_streaming", Json::object()), "live_commit", true); const std::string socket = vocotype::desktop::backend_socket_path(); if (!vocotype::desktop::ensure_native_core(socket, vocotype::desktop::runtime_config_path(), 45000)) std::cerr << "vocotype-uos-daemon: native core prewarm failed; F9 will retry\n"; Daemon daemon(display, {{vocotype::desktop::parse_hotkey(hotkeys.value("transcribe", "F9"), vocotype::desktop::parse_hotkey("F9")), vocotype::desktop::parse_hotkey(hotkeys.value("polish", "Shift+F9"), vocotype::desktop::parse_hotkey("Shift+F9")), vocotype::desktop::parse_hotkey(hotkeys.value("command", "Ctrl+F9"), vocotype::desktop::parse_hotkey("Ctrl+F9"))}}, live_commit); daemon.grab_hotkeys(); std::thread([socket] { prewarm_streaming_worker(socket); }).detach(); while (daemon.running()) { while (XPending(display)) { XEvent event{}; XNextEvent(display, &event); if (!autorepeat_release(display, event)) daemon.handle_event(event); } while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(10000); } } catch (const std::exception &error) { std::cerr << "vocotype-uos-daemon: " << error.what() << '\n'; XCloseDisplay(display); return 1; }
}
