// What the desktop does for the command registry, the socket and the window types: every api_ function is
// defined in api_*.cpp, or beside what it opens. One that returns a string answers as its command does ("ok", "err ...", or JSON).
#pragma once

#include <cstdint>
#include <map>
#include <string>

class TRect;
class TWindow;
class TWwdosApp;
class TPaintCanvasView;
class TGenerativeLabView;
struct BackroomsChannel;
struct WindowTypeSpec;
struct Params;

// The desktop and its workspaces
void api_cascade(TWwdosApp& app);
void api_tile(TWwdosApp& app);
void api_close_all(TWwdosApp& app);
std::string api_save_workspace(TWwdosApp& app, const std::string& path);   // path "": workspaces/last_workspace.json and a dated copy
bool api_save_workspace_path(TWwdosApp& app, const std::string& path);
std::string api_open_workspace_path(TWwdosApp& app, const std::string& path);   // "", or why not
std::string api_screenshot(TWwdosApp& app, const std::string& path);
std::string api_get_state(TWwdosApp& app);
std::string api_get_canvas_size(TWwdosApp& app);
void api_set_pattern_mode(TWwdosApp& app, const std::string& mode);
std::string api_set_theme_mode(TWwdosApp& app, const std::string& mode);
std::string api_set_theme_variant(TWwdosApp& app, const std::string& variant);
std::string api_set_theme_variant_sweep(TWwdosApp& app, const std::string& variant, int sweepMs);
std::string api_reset_theme(TWwdosApp& app);
std::string api_chrome_set(TWwdosApp& app, const Params& p);
std::string api_desktop_preset(TWwdosApp& app, const std::string& preset);
std::string api_desktop_texture(TWwdosApp& app, const std::string& ch);
std::string api_desktop_color(TWwdosApp& app, int fg, int bg);
std::string api_desktop_gallery(TWwdosApp& app, bool on);
std::string api_desktop_get(TWwdosApp& app);
std::string api_pan(int dx, int dy);
std::string api_pan_to(int x, int y);
std::string api_pan_state();
int api_pan_x();
int api_pan_y();
std::string api_sprite_command(const std::string& name, const std::map<std::string, std::string>& kv);

// A window by its id
std::string api_take_last_registered_window_id(TWwdosApp& app);   // and forget it
std::string api_move_window(TWwdosApp& app, const std::string& id, int x, int y);
std::string api_resize_window(TWwdosApp& app, const std::string& id, int width, int height);
// The same from a command's words: a size by either name, and a move that also gives one.
std::string api_move_window(TWwdosApp& app, const Params& p);
std::string api_resize_window(TWwdosApp& app, const Params& p);
std::string api_window_frame(TWwdosApp& app, const Params& p);
bool api_frame_paper(TWindow* w, int paper);     // the frame on any of the sixteen papers; -1: that of the window's palette. false: it draws one of its own
std::string api_scroll_window(TWwdosApp& app, const std::string& id, const std::string& to, const std::string& by);
std::string api_focus_window(TWwdosApp& app, const std::string& id);
std::string api_raise_window(TWwdosApp& app, const std::string& id);
std::string api_lower_window(TWwdosApp& app, const std::string& id);
std::string api_close_window(TWwdosApp& app, const std::string& id);
std::string api_window_shadow(TWwdosApp& app, const std::string& id, bool on, bool deskOnly = false);   // deskOnly: on the desktop, on no window
void api_whole_line(TWindow* w);      // a window too narrow for its title has a frame without a hole where the title would be
std::string api_window_title(TWwdosApp& app, const std::string& id, const std::string& title);
std::string api_window_colour(TWwdosApp& app, const std::string& id, const std::string& colour, const std::string& ink);
std::string api_window_text(TWwdosApp& app, const std::string& id);
std::string api_send_text(TWwdosApp& app, const std::string& id, const std::string& content,
                          const std::string& mode, const std::string& position);
std::string api_send_figlet(TWwdosApp& app, const std::string& id, const std::string& text,
                            const std::string& font, int width, const std::string& mode);

// Opening windows (no bounds: the window's own size, centred)
TWindow* api_open_window_type(TWwdosApp& app, const WindowTypeSpec& spec, const TRect* bounds);
std::string findPrimerDir();
std::string fileNameOf(const std::string& path);
bool api_open_ascii_image(TWwdosApp& app, const std::string& path, const std::string& title, const TRect* bounds);   // false: not a readable PNG or JPEG
void api_open_animation_path(TWwdosApp& app, const std::string& path, const TRect* bounds,
                             bool frameless, bool shadowless, const std::string& title);
void api_open_text_view_path(TWwdosApp& app, const std::string& path, const TRect* bounds);
void api_spawn_test(TWwdosApp& app, const TRect* bounds);
void api_spawn_gradient(TWwdosApp& app, const std::string& kind, const TRect* bounds);
void api_spawn_text_editor(TWwdosApp& app, const TRect* bounds, const std::string& title);
void api_spawn_browser(TWwdosApp& app, const TRect* bounds);
void api_spawn_backrooms_tv(TWwdosApp& app, const TRect* bounds);
void api_spawn_backrooms_tv(TWwdosApp& app, const TRect* bounds, const BackroomsChannel* ch);
void api_spawn_feed(TWwdosApp& app, const TRect* bounds, const std::string& by);
void api_spawn_tr808(TWwdosApp& app, const TRect* bounds, const std::map<std::string, std::string>& kv);
std::string api_tr808_action(TWwdosApp& app, const std::map<std::string, std::string>& kv);
std::string api_gallery_list(TWwdosApp& app, const std::string& tab);
std::string api_browser_fetch(TWwdosApp& app, const std::string& url);
TGenerativeLabView* api_find_gen_lab_view(TWwdosApp& app, const std::string& id);

// Terminals
void api_spawn_terminal(TWwdosApp& app, const TRect* bounds);
std::string api_spawn_terminal_exec(TWwdosApp& app, const TRect* bounds, const std::string& exec,
                                    const std::string& title, bool hold);
std::string api_terminal_write(TWwdosApp& app, const std::string& text, const std::string& window_id);
std::string api_terminal_read(TWwdosApp& app, const std::string& window_id);

// Wib & Wob, Scramble and the room
void api_spawn_wibwob(TWwdosApp& app, const TRect* bounds);
std::string api_wibwob_ask(TWwdosApp& app, const std::string& text);
std::string api_get_chat_history(TWwdosApp& app);
void api_toggle_scramble(TWwdosApp& app);
void api_expand_scramble(TWwdosApp& app);
std::string api_scramble_say(TWwdosApp& app, const std::string& text);
std::string api_scramble_pet(TWwdosApp& app);
std::string api_chat_receive(TWwdosApp& app, const std::string& sender, const std::string& text);
void api_spawn_room_chat(TWwdosApp& app, const TRect* bounds);
std::string api_room_chat_receive(TWwdosApp& app, const std::string& sender, const std::string& text, const std::string& ts);
std::string api_room_presence(TWwdosApp& app, const std::string& participants_json);
std::string api_get_room_chat_pending(TWwdosApp& app);
std::string api_get_room_chat_display_name(TWwdosApp& app);

// Paint: these keep x and y on the canvas; the canvas itself takes any
void api_spawn_paint(TWwdosApp& app, const TRect* bounds);
std::string api_spawn_paint_with_file(TWwdosApp& app, const std::string& path, const TRect* bounds = nullptr);
TPaintCanvasView* api_find_paint_canvas(TWwdosApp& app, const std::string& id);
std::string api_paint_bare(TWwdosApp& app, const std::string& id, bool on);
std::string api_paint_cell(TWwdosApp& app, const std::string& id, int x, int y, uint8_t fg, uint8_t bg);
std::string api_paint_text(TWwdosApp& app, const std::string& id, int x, int y, const std::string& text, uint8_t fg, uint8_t bg);
std::string api_paint_grid(TWwdosApp& app, const std::string& id, int x, int y, int w, int h,
                           const std::string& chars, const std::string& attrs);
std::string api_paint_line(TWwdosApp& app, const std::string& id, int x0, int y0, int x1, int y1, bool erase);
std::string api_paint_rect(TWwdosApp& app, const std::string& id, int x0, int y0, int x1, int y1, bool erase);
std::string api_paint_clear(TWwdosApp& app, const std::string& id);
std::string api_paint_export(TWwdosApp& app, const std::string& id);
std::string api_paint_save(TWwdosApp& app, const std::string& id, const std::string& path);
std::string api_paint_load(TWwdosApp& app, const std::string& id, const std::string& path);
std::string api_paint_stamp_figlet(TWwdosApp& app, const std::string& id, const std::string& text,
                                   const std::string& font, int x, int y, uint8_t fg, uint8_t bg);

// FIGlet
void api_spawn_figlet_text(TWwdosApp& app, const TRect* bounds, const std::string& text, const std::string& font,
                           bool frameless, bool shadowless);
std::string api_figlet_set_text(TWwdosApp& app, const std::string& id, const std::string& text);
std::string api_figlet_set_font(TWwdosApp& app, const std::string& id, const std::string& font);
std::string api_figlet_set_color(TWwdosApp& app, const std::string& id, const std::string& fg, const std::string& bg);
std::string api_figlet_list_fonts();
std::string api_list_figlet_fonts();
std::string api_preview_figlet(const std::string& text, const std::string& font, int width);
