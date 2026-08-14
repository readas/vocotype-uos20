#include "vocotype/desktop/settings_ui.hpp"

namespace vocotype::desktop::settings_ui {
namespace {

constexpr const char *kCss = R"CSS(
window {
  background-color: #f7f9fc;
  color: #252a33;
  font-family: "Noto Sans CJK SC", "Source Han Sans SC", sans-serif;
  font-size: 10.5pt;
}
headerbar {
  background-color: #ffffff;
  color: #252a33;
  border-bottom: 1px solid #e5e9ef;
  min-height: 58px;
  padding: 0 10px;
}
.app-brand { margin-left: 4px; }
.app-title {
  font-size: 12.75pt;
  font-weight: 600;
  color: #252a33;
}
.app-subtitle {
  font-size: 9pt;
  color: #757d89;
}
.sidebar {
  background-color: #ffffff;
  color: #3e4652;
  border-right: 1px solid #e5e9ef;
  padding: 22px 14px;
}
.page { padding: 26px 30px 34px 30px; }
.page-title {
  font-size: 18.75pt;
  font-weight: 700;
  color: #252a33;
}
.page-subtitle {
  font-size: 9.75pt;
  color: #737c89;
  margin-bottom: 10px;
}
.section-title {
  font-size: 12pt;
  font-weight: 600;
  color: #343b46;
  margin-top: 6px;
}
.card {
  background-color: #ffffff;
  color: #343b46;
  border: 1px solid #dfe4ea;
  border-radius: 10px;
  padding: 3px;
}
.card-row {
  padding: 13px 15px;
  border-bottom: 1px solid #edf0f4;
}
.card-row:last-child {
  border-bottom-width: 0;
}
.row-title {
  font-size: 10.5pt;
  font-weight: 600;
  color: #343b46;
}
.row-subtitle {
  font-size: 9pt;
  color: #7b8491;
}
.caption { color: #7b8491; font-size: 9pt; }
.status-pass { color: #168b46; font-weight: 600; }
.status-warn { color: #a66a00; font-weight: 600; }
.status-fail { color: #bf2c2c; font-weight: 600; }
.hero-title { font-size: 15pt; font-weight: 600; }
.hero-subtitle { font-size: 10.5pt; color: #59616d; }
.monospace { font-family: monospace; }
.preview {
  background-color: #f3f6fa;
  color: #343b46;
  border-radius: 8px;
  padding: 12px;
}
.waveform {
  background-color: #182028;
  border: 1px solid #dfe4ea;
  border-radius: 8px;
}
.accent {
  background-color: #2788f5;
  color: #ffffff;
  border-radius: 8px;
  padding: 8px 15px;
}
.nav-list {
  background-color: transparent;
}
.nav-list row {
  min-height: 54px;
  margin: 3px 0;
  padding: 0 14px;
  border-radius: 10px;
}
.nav-list row label {
  color: #3e4652;
  font-size: 11.25pt;
  font-weight: 400;
}
.nav-list row:selected {
  background-color: #dcecff;
  color: #1677e8;
}
.nav-list row:selected label {
  color: #075fb8;
  font-weight: 600;
}
.nav-list row:selected image { color: #1677e8; }
button {
  min-height: 32px;
  border-radius: 7px;
  padding: 2px 12px;
  font-size: 10.5pt;
}
button.suggested-action {
  background-image: none;
  background-color: #2788f5;
  color: #ffffff;
  border-color: #2788f5;
}
entry, combobox button, spinbutton {
  min-height: 32px;
  border-radius: 7px;
  font-size: 10.5pt;
}
switch { min-width: 38px; }
textview { padding: 8px; }
)CSS";

GtkWidget *make_label(const char *text, const char *style_class = nullptr) {
  GtkWidget *widget = gtk_label_new(text ? text : "");
  gtk_label_set_xalign(GTK_LABEL(widget), 0.0F);
  gtk_label_set_line_wrap(GTK_LABEL(widget), TRUE);
  gtk_label_set_line_wrap_mode(GTK_LABEL(widget), PANGO_WRAP_WORD_CHAR);
  if (style_class)
    add_class(widget, style_class);
  return widget;
}

} // namespace

void add_class(GtkWidget *widget, const char *name) {
  if (!widget || !name)
    return;
  gtk_style_context_add_class(gtk_widget_get_style_context(widget), name);
}

void apply_css() {
  GtkCssProvider *provider = gtk_css_provider_new();
  GError *error = nullptr;
  gtk_css_provider_load_from_data(provider, kCss, -1, &error);
  if (error) {
    g_warning("VoCoType settings CSS failed: %s", error->message);
    g_error_free(error);
  }
  GdkScreen *screen = gdk_screen_get_default();
  if (screen) {
    gtk_style_context_add_provider_for_screen(
        screen, GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  }
  g_object_unref(provider);
}

Page make_page(const char *title, const char *subtitle) {
  Page page;
  page.scroller = gtk_scrolled_window_new(nullptr, nullptr);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(page.scroller),
                                 GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  page.content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
  add_class(page.content, "page");
  gtk_box_pack_start(GTK_BOX(page.content), make_label(title, "page-title"),
                     FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(page.content),
                     make_label(subtitle, "page-subtitle"), FALSE, FALSE, 0);
  gtk_container_add(GTK_CONTAINER(page.scroller), page.content);
  return page;
}

GtkWidget *make_card() {
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  add_class(box, "card");
  return box;
}

GtkWidget *make_section_heading(const char *title, const char *subtitle) {
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
  gtk_box_pack_start(GTK_BOX(box), make_label(title, "section-title"), FALSE,
                     FALSE, 0);
  if (subtitle && *subtitle) {
    gtk_box_pack_start(GTK_BOX(box), make_label(subtitle, "row-subtitle"),
                       FALSE, FALSE, 0);
  }
  return box;
}

GtkWidget *make_row(const char *title, const char *subtitle,
                    GtkWidget *control) {
  // Start compact so natural-size negotiation never locks the window wide;
  // the allocation callback switches spacious windows back to a row layout.
  GtkWidget *row = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
  add_class(row, "card-row");
  GtkWidget *labels = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
  gtk_box_pack_start(GTK_BOX(labels), make_label(title, "row-title"), FALSE,
                     FALSE, 0);
  if (subtitle && *subtitle) {
    gtk_box_pack_start(GTK_BOX(labels), make_label(subtitle, "row-subtitle"),
                       FALSE, FALSE, 0);
  }
  gtk_box_pack_start(GTK_BOX(row), labels, TRUE, TRUE, 0);
  if (control) {
    // GtkComboBoxText uses the full device name as its natural minimum width.
    // Ellipsizing the renderer keeps long ALSA/PulseAudio names from forcing
    // the entire settings window wider than a small desktop viewport.
    if (GTK_IS_CELL_LAYOUT(control)) {
      GList *cells = gtk_cell_layout_get_cells(GTK_CELL_LAYOUT(control));
      for (GList *item = cells; item; item = item->next) {
        if (GTK_IS_CELL_RENDERER_TEXT(item->data)) {
          g_object_set(item->data, "ellipsize", PANGO_ELLIPSIZE_END,
                       "width-chars", 24, nullptr);
        }
      }
      g_list_free(cells);
    }
    gtk_widget_set_valign(control, GTK_ALIGN_CENTER);
    gtk_box_pack_end(GTK_BOX(row), control, FALSE, FALSE, 0);
    g_object_set_data(G_OBJECT(row), "vocotype-row-control", control);
    g_signal_connect(
        row, "size-allocate",
        G_CALLBACK(+[](GtkWidget *widget, GtkAllocation *allocation, gpointer) {
          GtkWidget *child = GTK_WIDGET(g_object_get_data(
              G_OBJECT(widget), "vocotype-row-control"));
          if (!child)
            return;
          GtkWidget *toplevel = gtk_widget_get_toplevel(widget);
          const int window_width = GTK_IS_WINDOW(toplevel)
                                       ? gtk_widget_get_allocated_width(toplevel)
                                       : allocation->width;
          const bool compact = window_width < 1000 || allocation->width < 620;
          gtk_orientable_set_orientation(
              GTK_ORIENTABLE(widget),
              compact ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL);
          gtk_widget_set_halign(child,
                                compact ? GTK_ALIGN_FILL : GTK_ALIGN_END);
          gtk_widget_set_hexpand(child, compact);
          gtk_widget_set_margin_top(child, compact ? 10 : 0);
        }),
        nullptr);
  }
  return row;
}

GtkWidget *make_switch() {
  GtkWidget *widget = gtk_switch_new();
  gtk_widget_set_halign(widget, GTK_ALIGN_END);
  return widget;
}

GtkWidget *make_entry(int width_chars) {
  GtkWidget *entry = gtk_entry_new();
  // Entries expand into available space; a small natural width is important
  // so API URLs and model names can reflow instead of imposing a window min.
  gtk_entry_set_width_chars(GTK_ENTRY(entry),
                            width_chars < 12 ? 12 : width_chars);
  gtk_entry_set_max_width_chars(GTK_ENTRY(entry),
                                width_chars < 46 ? 46 : width_chars);
  gtk_widget_set_hexpand(entry, TRUE);
  gtk_widget_set_halign(entry, GTK_ALIGN_END);
  return entry;
}

GtkWidget *make_scrolled_text(GtkTextView **out, int min_height, bool monospace,
                              GtkWrapMode wrap) {
  GtkWidget *scroll = gtk_scrolled_window_new(nullptr, nullptr);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                 GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll),
                                             min_height);
  GtkWidget *view = gtk_text_view_new();
  gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), wrap);
  gtk_text_view_set_monospace(GTK_TEXT_VIEW(view), monospace);
  gtk_container_add(GTK_CONTAINER(scroll), view);
  if (out)
    *out = GTK_TEXT_VIEW(view);
  return scroll;
}

GtkWidget *make_preview_label(const char *text) {
  GtkWidget *widget = make_label(text, "preview");
  gtk_label_set_selectable(GTK_LABEL(widget), TRUE);
  gtk_widget_set_hexpand(widget, TRUE);
  return widget;
}

GtkWidget *make_button_row() {
  GtkWidget *row = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  g_signal_connect(
      row, "size-allocate",
      G_CALLBACK(+[](GtkWidget *widget, GtkAllocation *, gpointer) {
        GtkWidget *toplevel = gtk_widget_get_toplevel(widget);
        const int width = GTK_IS_WINDOW(toplevel)
                              ? gtk_widget_get_allocated_width(toplevel)
                              : 0;
        GList *children = gtk_container_get_children(GTK_CONTAINER(widget));
        const int child_count = g_list_length(children);
        g_list_free(children);
        const bool compact_many_actions = width < 1000 && child_count > 3;
        gtk_orientable_set_orientation(
            GTK_ORIENTABLE(widget),
            compact_many_actions ? GTK_ORIENTATION_VERTICAL
                                 : GTK_ORIENTATION_HORIZONTAL);
      }),
      nullptr);
  return row;
}

GtkWidget *make_status_label(const char *text) {
  GtkWidget *widget = make_label(text);
  gtk_label_set_selectable(GTK_LABEL(widget), TRUE);
  return widget;
}

void set_button_suggested(GtkWidget *button) {
  add_class(button, "suggested-action");
}

} // namespace vocotype::desktop::settings_ui
