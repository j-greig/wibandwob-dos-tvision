// Workspaces: the desktop's windows, texture and camera as a JSON file in workspaces/.

#define Uses_TButton
#define Uses_TDialog
#define Uses_TDrawBuffer
#define Uses_TFileDialog
#define Uses_TListBox
#define Uses_TScrollBar
#define Uses_TStringCollection
#define Uses_MsgBox
#include "wwdos_app.h"

#include "app_api.h"
#include "ascii_gallery_view.h"
#include "desk_feature.h"
#include "ega_theme.h"
#include "text_editor_view.h"
#include "core/file_text.h"
#include "core/json_utils.h"
#include "figlet_text_view.h"
#include "pan_mode.h"
#include "room_chat_view.h"
#include "transparent_text_view.h"
#include "ui/ui_helpers.h"
#include "wibwob_background.h"
#include "window_type_registry.h"
#include "windows/frame_animation_window.h"

#include <dirent.h>
#include <sys/stat.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <sstream>

static const char* const kDir = "workspaces";
static const char* const kLastWorkspace = "workspaces/last_workspace.json";

// --- Reading JSON: the small part our own files need ---
// Each reader takes a place in the text and moves it past what it read.

static void skipWs(const std::string& s, size_t& pos)
{
    while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\n' || s[pos] == '\r' || s[pos] == '\t')) ++pos;
}

static bool consume(const std::string& s, size_t& pos, char ch)
{
    skipWs(s, pos);
    if (pos >= s.size() || s[pos] != ch) return false;
    ++pos;
    return true;
}

static bool readValue(const std::string& s, size_t& pos, std::string& out)
{
    if (!consume(s, pos, '"')) return false;
    std::string res;
    while (pos < s.size()) {
        char c = s[pos++];
        if (c == '"') { out = res; return true; }
        if (c == '\\') {
            if (pos >= s.size()) return false;
            c = s[pos++];
            if (c == 'n') c = '\n';
            else if (c == 'r') c = '\r';
            else if (c == 't') c = '\t';
            else if (c == 'u') { c = (char) std::strtol(s.substr(pos, 4).c_str(), nullptr, 16); pos += 4; }   // written for control characters only
        }
        res.push_back(c);
    }
    return false;
}

static bool readValue(const std::string& s, size_t& pos, int& out)
{
    skipWs(s, pos);
    bool neg = pos < s.size() && s[pos] == '-';
    if (neg || (pos < s.size() && s[pos] == '+')) ++pos;
    long val = 0;
    bool any = false;
    for (; pos < s.size() && s[pos] >= '0' && s[pos] <= '9'; ++pos) { any = true; val = val * 10 + (s[pos] - '0'); }
    if (any) out = neg ? -int(val) : int(val);
    return any;
}

static bool readValue(const std::string& s, size_t& pos, bool& out)
{
    skipWs(s, pos);
    if (pos >= s.size()) return false;
    if (s.compare(pos, 4, "true") == 0) { out = true; pos += 4; return true; }
    if (s.compare(pos, 5, "false") == 0) { out = false; pos += 5; return true; }
    return false;
}

// Moves pos past the text, number, object or list that starts there.
static void skipValue(const std::string& s, size_t& pos)
{
    std::string text;
    int depth = 0;
    do {
        if (pos < s.size() && s[pos] == '"') { if (!readValue(s, pos, text)) return; continue; }
        while (!depth && pos < s.size() && !std::strchr("{[,]} \n\r\t", s[pos])) ++pos;   // a bare word
        if (pos >= s.size()) return;
        if (s[pos] == '{' || s[pos] == '[') ++depth;
        else if (!depth) return;
        else if (s[pos] == '}' || s[pos] == ']') --depth;
        ++pos;
    } while (depth);
}

// Moves pos from inside an object to the value of its key; false when the object ends without one.
static bool findKey(const std::string& s, size_t& pos, const char* key)
{
    while (pos < s.size()) {
        skipWs(s, pos);
        if (pos >= s.size() || s[pos] == '}' || s[pos] == ']') return false;
        std::string k;
        size_t after = pos;
        if (!readValue(s, after, k)) { ++pos; continue; }
        pos = after;
        if (!consume(s, pos, ':')) continue;
        skipWs(s, pos);
        if (k == key) return true;
        skipValue(s, pos);
        consume(s, pos, ',');
    }
    return false;
}

// The value of `key` in the object that `pos` is inside; `out` stays as it is without one.
template <class T> static bool get(const std::string& s, size_t pos, const char* key, T& out)
{
    return findKey(s, pos, key) && readValue(s, pos, out);
}

// The place inside the object that follows "key", wherever in the text that is; npos without one,
// and get() finds nothing at npos.
static size_t inObject(const std::string& s, const char* key)
{
    size_t pos = s.find(std::string("\"") + key + "\"");
    if (pos != std::string::npos) pos = s.find('{', pos);
    return pos == std::string::npos ? pos : pos + 1;
}

static bool readBounds(const std::string& s, int& x, int& y, int& w, int& h)
{
    size_t pos = 0;
    int r[4];
    if (!findKey(s, pos, "bounds") || !consume(s, pos, '{')) return false;
    static const char* const names[4] = {"x", "y", "w", "h"};
    for (int i = 0; i < 4; ++i) if (!get(s, pos, names[i], r[i])) return false;
    x = r[0]; y = r[1]; w = r[2]; h = r[3];
    return true;
}

// The text of each object in the windows list; ok is false when there is no whole list.
static std::vector<std::string> windowObjects(const std::string& data, bool& ok)
{
    std::vector<std::string> out;
    size_t p = data.find("\"windows\"");
    if (p != std::string::npos) p = data.find('[', p);
    ok = p != std::string::npos;
    if (!ok) return out;
    for (++p; p < data.size() && data[p] != ']';) {
        size_t start = p;
        if (data[p] == '{' || data[p] == '"') skipValue(data, p); else ++p;
        if (data[start] == '{') out.push_back(data.substr(start, p - start));
    }
    ok = p < data.size();   // a list without an end is a file cut short
    return out;
}

// --- The files in workspaces/ ---

std::string fileNameOf(const std::string& path)
{
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

static bool endsWithJson(const std::string& name) { return name.size() > 5 && name.compare(name.size() - 5, 5, ".json") == 0; }

static std::string workspaceName(const std::string& path)
{
    std::string name = fileNameOf(path);
    return endsWithJson(name) ? name.substr(0, name.size() - 5) : name;
}

static std::string workspacePath(std::string name)
{
    for (char& c : name)
        if (!std::isalnum((unsigned char) c) && c != '-' && c != '_' && c != '.') c = '_';
    return std::string(kDir) + "/" + name + ".json";
}

static std::string snapshotPath()   // last_workspace_YYMMDD_HHMM.json
{
    char stamp[32];
    std::time_t t = std::time(nullptr);
    std::strftime(stamp, sizeof(stamp), "%y%m%d_%H%M", std::localtime(&t));
    return workspacePath(std::string("last_workspace_") + stamp);
}

std::vector<std::string> savedWorkspaces(int maxCount)
{
    struct Saved { std::string path, name; time_t mtime; };
    std::vector<Saved> found;
    DIR* dir = opendir(kDir);
    if (!dir) return {};
    while (struct dirent* ent = readdir(dir)) {
        std::string name = ent->d_name, path = std::string(kDir) + "/" + name;
        struct stat st;
        if (name[0] == '.' || !endsWithJson(name) || stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;
        found.push_back({path, name, st.st_mtime});
    }
    closedir(dir);
    std::sort(found.begin(), found.end(), [](const Saved& a, const Saved& b) {
        return a.mtime != b.mtime ? a.mtime > b.mtime : a.name < b.name;
    });
    std::vector<std::string> out;
    for (const auto& f : found)
        if ((int) out.size() < maxCount) out.push_back(f.path);
    return out;
}

void TWwdosApp::rescanWorkspaces() { recentWorkspaces_ = savedWorkspaces(kMaxRecentWorkspaces); }

std::string recentWorkspaceLabel(const std::string& path)
{
    std::string content;
    int windows = 0;
    if (readFileText(path, content)) {   // a quick count: every window has a type
        size_t pos = content.find("\"windows\"");
        while (pos != std::string::npos && (pos = content.find("\"type\"", pos + 1)) != std::string::npos) ++windows;
    }
    std::string label = fileNameOf(path);
    if (windows > 0) label += " (" + std::to_string(windows) + ")";
    return label;
}

// --- Open ---

// Opens a window by its type and returns it: the one that was not there before.
static TWindow* openByType(TWwdosApp& app, const std::string& type, const std::map<std::string, std::string>& kv)
{
    const WindowTypeSpec* spec = find_window_type_by_name(type);
    if (!spec || !spec->spawnable()) return nullptr;
    const std::vector<TWindow*> before = ww::deskWindows();
    if (spec->open(app, kv)) return nullptr;
    for (TWindow* w : ww::deskWindows())
        if (std::find(before.begin(), before.end(), w) == before.end()) return w;
    return nullptr;
}

std::string TWwdosApp::loadWorkspaceFromFile(const std::string& path)
{
    std::string data;
    if (!readFileText(path, data)) return "Failed to open " + path;
    const std::string why = loadWorkspaceText(data);
    if (why.empty()) currentWorkspacePath_ = path;
    return why;
}

// Every text and switch in a window's props, as the arguments of a command.
static std::map<std::string, std::string> propsOf(const std::string& obj, size_t pos)
{
    std::map<std::string, std::string> out;
    while (pos < obj.size() && obj[pos] != '}') {
        std::string key, text;
        skipWs(obj, pos);
        if (!readValue(obj, pos, key) || !consume(obj, pos, ':')) break;
        skipWs(obj, pos);
        const size_t from = pos;
        if (!readValue(obj, pos, text)) { pos = from; skipValue(obj, pos); text = obj.substr(from, pos - from); }
        out[key] = text;
        if (!consume(obj, pos, ',')) break;
    }
    return out;
}

std::string TWwdosApp::loadWorkspaceText(const std::string& data, std::map<std::string, std::string>* ids)
{
    bool ok;
    const std::vector<std::string> objects = windowObjects(data, ok);
    if (!ok || data.find("\"version\"") == std::string::npos) return "Invalid workspace file.";

    // The desk's texture, colour and gallery mode: a preset, or its parts.
    const size_t desk = inObject(data, "desktop");
    std::string preset, ch;
    int fg, bg;
    bool gallery = false;
    if (get(data, desk, "preset", preset)) {
        api_desktop_preset(*this, preset);
    } else {
        if (get(data, desk, "char", ch) && !ch.empty()) api_desktop_texture(*this, ch);
        if (get(data, desk, "fg", fg) && get(data, desk, "bg", bg)) api_desktop_color(*this, fg, bg);
    }
    if (get(data, desk, "gallery", gallery) && gallery) api_desktop_gallery(*this, true);

    closeAll();
    forgetClosedWindows();
    pan::forgetBounds();   // a new window can stand at a closed one's address, and gallery mode has resized the desk

    // Camera offset the bounds were saved at (pan mode); a file without it is at home.
    // A file with it keeps off-screen windows where they were (no clamp to the screen below).
    const size_t panKey = data.rfind("\"pan\"");
    const bool panFile = panKey != std::string::npos && panKey > data.rfind(']');
    int panX = 0, panY = 0;
    if (panFile) {
        size_t in = data.find('{', panKey);
        if (in != std::string::npos) { get(data, in + 1, "x", panX); get(data, in + 1, "y", panY); }
    }
    pan::setOffset(panX, panY);
    if (statusLine) statusLine->drawView();

    std::string pattern;
    if (get(data, inObject(data, "globals"), "patternMode", pattern)) USE_CONTINUOUS_PATTERN = pattern == "continuous";

    // Saved front to back, so the last is opened first and the windows are stacked as they were.
    std::vector<TWindow*> created(objects.size());   // by their place in the file, null for one that did not open
    for (size_t i = objects.size(); i-- > 0;) {
        const std::string& obj = objects[i];
        std::string type, title, anchor;
        if (!get(obj, 0, "type", type)) continue;
        get(obj, 0, "title", title);
        int x = 2, y = 1, w = 50, h = 15;
        readBounds(obj, x, y, w, h);
        bool zoomed = false;
        get(obj, 0, "zoomed", zoomed);

        // An anchor counts x from the desk's right edge ("right") and y from its bottom ("bottom").
        get(obj, 0, "anchor", anchor);
        const int maxW = deskTop->size.x, maxH = deskTop->size.y;
        w = std::min(std::max(w, 16), maxW);
        h = std::min(std::max(h, 6), maxH);
        if (anchor.find("right") != std::string::npos) x = std::max(0, maxW - x - w);
        if (anchor.find("bottom") != std::string::npos) y = std::max(0, maxH - y - h);
        if (!panFile) {
            x = std::max(0, std::min(x, maxW - w));
            y = std::max(0, std::min(y, maxH - h));
        }
        const TRect bounds(x, y, x + w, y + h);

        const size_t props = inObject(obj, "props");
        std::string file;
        TWindow*& win = created[i];
        if (type == "test_pattern") {
            deskTop->insert(win = new TTestPatternWindow(bounds));
        } else if (type == "gradient") {
            std::string kind;
            get(obj, props, "gradientType", kind);
            deskTop->insert(win = new TGradientWindow(bounds, TGradientWindow::kindOf(kind)));
        } else if (type == "room_chat") {
            openOnDesk(win = createRoomChatWindow(bounds));
            windowNumber++;
            continue;
        } else if (type == "scramble") {
            std::string display;
            get(obj, props, "display", display);
            auto* cat = static_cast<TScrambleWindow*>(createScrambleWindow(
                bounds, display == "tall" ? sdsTall : display == "hidden" ? sdsHidden : sdsSmol));
            adoptScramble(cat);
            openOnDesk(win = cat);
            windowNumber++;
            continue;
        } else if (type == "frame_player") {
            bool frameless = false, shadowless = false;
            get(obj, props, "path", file);
            get(obj, props, "frameless", frameless);
            get(obj, props, "shadowless", shadowless);
            if (file.empty()) continue;
            openAnimationFilePath(file, bounds, frameless, shadowless, title);
            win = ww::frontWindow<TFrameAnimationWindow>();   // the new one is in front
            continue;
        } else if (type == "text_view") {
            get(obj, props, "path", file);
            if (file.empty()) continue;
            api_open_text_view_path(*this, file, &bounds);
            win = ww::frontWindow<TTransparentTextWindow>();
            continue;
        } else if (type == "figlet_text") {
            std::string text, font = "standard", ink, paper;
            bool frameless = false, shadowless = false;
            get(obj, props, "text", text);
            get(obj, props, "font", font);
            get(obj, props, "fg", ink);
            get(obj, props, "bg", paper);
            get(obj, props, "frameless", frameless);
            get(obj, props, "shadowless", shadowless);
            api_spawn_figlet_text(*this, &bounds, text.empty() ? "Hello" : text, font, frameless, shadowless);
            win = ww::frontWindow<TFigletTextWindow>();
            if (!ink.empty() || !paper.empty()) api_figlet_set_color(*this, "", ink, paper);
        } else {
            std::map<std::string, std::string> kv{{"x", std::to_string(x)}, {"y", std::to_string(y)},
                                                  {"w", std::to_string(w)}, {"h", std::to_string(h)}};
            if (!title.empty()) kv["title"] = title;
            for (const auto& p : propsOf(obj, props)) kv.insert(p);
            win = openByType(*this, type, kv);
            if (auto* editor = dynamic_cast<TTextEditorWindow*>(win)) editor->getEditorView()->sendText(kv["text"], "replace");
            if (auto* shelf = dynamic_cast<TGalleryWindow*>(win)) {
                int tab = 0;
                std::string search;
                get(obj, props, "tab", tab);
                get(obj, props, "search", search);
                shelf->setSearchText(search);
                shelf->setSelected(tab);
            }
        }
        if (win) {
            std::string paper, ink;
            get(obj, 0, "windowPaper", paper);
            get(obj, 0, "windowInk", ink);
            if (!paper.empty() || !ink.empty()) api_window_colour(*this, registerWindow(win, false), paper, ink);
        }
        if (win && zoomed) win->zoom();
    }

    int focused = -1;
    size_t at = data.find("\"focusedIndex\"");
    if (at != std::string::npos && (at = data.find(':', at)) != std::string::npos) readValue(data, ++at, focused);
    if (focused >= 0 && focused < (int) created.size() && created[focused]) created[focused]->select();

    std::map<std::string, std::string> now;
    for (size_t i = 0; i < created.size(); ++i) {
        std::string was;
        if (created[i] && get(objects[i], 0, "window", was)) now[was] = registerWindow(created[i], false);
    }
    const size_t features = inObject(data, "features");
    ww::featuresOpenDesk(*this, features < data.find("\"windows\"") ? propsOf(data, features) : std::map<std::string, std::string>(), now);
    if (ids) for (const auto& i : now) (*ids)[i.first] = i.second;
    return "";
}

bool TWwdosApp::openWorkspaceFile(const std::string& path)
{
    const std::string why = loadWorkspaceFromFile(path);
    if (!why.empty()) messageBox(why.c_str(), mfError | mfOKButton);
    return why.empty();
}

void TWwdosApp::openWorkspace()
{
    char fileName[MAXPATH] = "workspaces/*.json";
    TFileDialog* dlg = new TFileDialog(fileName, "Open Workspace", "~N~ame", fdOpenButton, 101);
    const bool chosen = deskTop->execView(dlg) != cmCancel;
    if (chosen) dlg->getData(fileName);
    destroy(dlg);
    if (!chosen) return;
    std::string path = fileName;
    if (path.find('/') == std::string::npos) path = std::string(kDir) + "/" + path;
    if (openWorkspaceFile(path)) messageBox("Workspace loaded.", mfInformation | mfOKButton);
}

// --- Save ---

// What a window's type and bounds do not say, as a JSON object.
static std::string windowProps(TWindow* w, const std::string& type)
{
    std::map<std::string, std::string> kept;
    if (auto* editor = dynamic_cast<TTextEditorWindow*>(w)) {
        const auto& lines = editor->getEditorView()->getLines();
        for (size_t i = 0; i < lines.size(); ++i) kept["text"] += (i ? "\n" : "") + lines[i];
    } else {
        kept = ww::featuresKeep(w);
    }
    if (!kept.empty()) {
        std::string out;
        for (const auto& p : kept) out += (out.empty() ? "{\"" : ", \"") + p.first + "\": \"" + json_escape(p.second) + "\"";
        return out + "}";
    }
    auto pathProps = [](const std::string& path) { return path.empty() ? "{}" : "{\"path\": \"" + json_escape(path) + "\"}"; };
    if (auto* grad = dynamic_cast<TGradientWindow*>(w)) return std::string("{\"gradientType\": \"") + grad->kind() + "\"}";
    if (auto* text = dynamic_cast<TTransparentTextWindow*>(w)) return pathProps(text->getFilePath());
    if (type == "frame_player")
        if (auto* player = dynamic_cast<TFrameAnimationWindow*>(w)) return pathProps(player->getFilePath());
    if (auto* shelf = dynamic_cast<TGalleryWindow*>(w))
        return "{\"tab\": " + std::to_string(shelf->getSelected()) + ", \"search\": \"" + json_escape(shelf->getSearchText()) + "\"}";
    auto* fig = dynamic_cast<TFigletTextWindow*>(w);
    if (auto* v = fig ? fig->getFigletView() : nullptr) {
        char colours[64];
        std::snprintf(colours, sizeof(colours), ", \"fg\": \"#%06X\", \"bg\": \"#%06X\"",
                      (unsigned) uint32_t(v->getFgColor()), (unsigned) uint32_t(v->getBgColor()));
        return "{\"text\": \"" + json_escape(v->getText()) + "\", \"font\": \"" + json_escape(v->getFont()) + "\"" + colours +
               ", \"frameless\": " + (fig->isFrameless() ? "true" : "false") +
               ", \"shadowless\": " + ((w->state & sfShadow) ? "false" : "true") + "}";
    }
    return "{}";
}

static std::string savedTitle(TWindow* w, const std::string& type)
{
    const char* title = w->getTitle(0);
    if (title && *title) return title;
    auto* player = type == "frame_player" ? dynamic_cast<TFrameAnimationWindow*>(w) : nullptr;
    std::string name = player ? fileNameOf(player->getFilePath()) : "";
    size_t dot = name.find_last_of('.');
    return dot != std::string::npos && dot != 0 ? name.substr(0, dot) : name;
}

// What window_colour gave it, as that command takes it; nothing for a window that follows the theme.
static std::string savedColour(TWindow* w)
{
    const ww::WinColour c = ww::windowColour(w);
    return (c.bg >= 0 ? "      \"windowPaper\": \"" + std::to_string(c.bg) + "\",\n" : "") +
           (c.ink >= 0 ? "      \"windowInk\": \"" + std::to_string(c.ink) + "\",\n" : "");
}

std::string TWwdosApp::buildWorkspaceJson()
{
    char stamp[64];
    std::time_t t = std::time(nullptr);
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M:%S", std::localtime(&t));

    std::ostringstream os;
    os << "{\n  \"version\": 1,\n  \"app\": \"test_pattern\",\n  \"timestamp\": \"" << stamp << "\",\n"
       << "  \"screen\": { \"width\": " << deskTop->size.x << ", \"height\": " << deskTop->size.y << " },\n"
       << "  \"globals\": { \"patternMode\": \"" << (USE_CONTINUOUS_PATTERN ? "continuous" : "tiled") << "\" },\n";
    if (auto* bg = dynamic_cast<TWibWobBackground*>(deskTop->background))
        os << "  \"desktop\": { \"char\": \"" << json_escape(desktopChar()) << "\", \"fg\": " << (int) bg->getFg()
           << ", \"bg\": " << (int) bg->getBg() << ", \"gallery\": " << (galleryMode_ ? "true" : "false")
           << ", \"preset\": \"" << bg->getPresetName() << "\" },\n";

    const auto features = ww::featuresKeepDesk();
    for (auto i = features.begin(); i != features.end(); ++i)
        os << (i == features.begin() ? "  \"features\": {\"" : ", \"") << i->first << "\": \"" << json_escape(i->second) << "\"";
    if (!features.empty()) os << "},\n";

    os << "  \"windows\": [\n";
    int count = 0, focused = -1;
    for (TWindow* w : ww::deskWindows()) {   // front to back
        if (!w->getState(sfVisible)) continue;
        const std::string type = windowTypeName(w);
        const TRect b = w->getBounds();
        TPoint least, most;
        w->sizeLimits(least, most);
        const bool zoomed = w->size == most && w->origin.x == 0 && w->origin.y == 0;
        if (w->getState(sfSelected)) focused = count;
        os << (count++ ? ",\n" : "") << "    {\n      \"id\": \"w" << count << "\",\n      \"window\": \"" << registerWindow(w, false) << "\",\n      \"type\": \"" << type << "\",\n" << savedColour(w)
           << "      \"title\": \"" << json_escape(savedTitle(w, type)) << "\",\n"
           << "      \"bounds\": { \"x\": " << b.a.x << ", \"y\": " << b.a.y
           << ", \"w\": " << w->size.x << ", \"h\": " << w->size.y << " },\n"
           << "      \"zoomed\": " << (zoomed ? "true" : "false") << ",\n"
           << "      \"props\": " << windowProps(w, type) << "\n    }";
    }
    os << "\n  ]";
    if (focused >= 0) os << ",\n  \"focusedIndex\": " << focused;
    // Bounds above are screen cells; "pan" is the camera offset they were saved at (last key).
    os << ",\n  \"pan\": { \"x\": " << pan::offset().x << ", \"y\": " << pan::offset().y << " }\n}";
    return os.str();
}

// Writes beside the file and renames, so a workspace is never half written.
bool TWwdosApp::saveWorkspacePath(const std::string& path)
{
    if (path.empty()) return false;
    const std::string part = path + ".tmp";
    std::ofstream out(part, std::ios::trunc);
    out << buildWorkspaceJson();
    out.close();
    if (!out) return false;

    bool ok = std::rename(part.c_str(), path.c_str()) == 0;
    if (ok) rescanWorkspaces();
    fprintf(stderr, "[workspace] save path=%s ok=%s\n", path.c_str(), ok ? "true" : "false");
    return ok;
}

// The last workspace, and a snapshot of it named by the minute. Empty when it could not be written.
static std::string saveLast(TWwdosApp& app)
{
    mkdir(kDir, 0755);
    if (!app.saveWorkspacePath(kLastWorkspace)) return "";
    std::string snapshot = snapshotPath();
    app.saveWorkspacePath(snapshot);
    return snapshot;
}

void TWwdosApp::saveWorkspace()
{
    std::string snapshot = saveLast(*this);
    if (snapshot.empty()) {
        messageBox("Error writing workspaces/last_workspace.json", mfError | mfOKButton);
        return;
    }
    currentWorkspacePath_ = kLastWorkspace;
    messageBox((std::string("Workspace saved to ") + kLastWorkspace + "\nSnapshot: " + snapshot).c_str(), mfInformation | mfOKButton);
}

void TWwdosApp::saveWorkspaceAs()
{
    char name[256] = {};
    std::strncpy(name, workspaceName(currentWorkspacePath_).c_str(), sizeof(name) - 1);
    if (inputBox("Save Workspace As", "~N~ame:", name, sizeof(name) - 1) != cmOK || !*name) return;

    mkdir(kDir, 0755);
    const std::string path = workspacePath(name);
    struct stat st;
    if (stat(path.c_str(), &st) == 0 &&
        messageBox((fileNameOf(path) + " already exists. Overwrite?").c_str(), mfConfirmation | mfYesButton | mfNoButton) != cmYes)
        return;
    if (!saveWorkspacePath(path)) return;
    currentWorkspacePath_ = path;
    messageBox(("Workspace saved as: " + workspaceName(path)).c_str(), mfInformation | mfOKButton);
}

// --- Manage ---

// A workspace's windows as small frames, each with its type.
class TWorkspacePreview : public TView
{
public:
    TWorkspacePreview(const TRect& bounds) : TView(bounds) { growMode = gfGrowHiX | gfGrowHiY; }

    void show(const std::string& path)
    {
        windows_.clear();
        deskW_ = 80; deskH_ = 24;
        std::string data;
        bool ok;
        if (readFileText(path, data)) {
            get(data, inObject(data, "screen"), "width", deskW_);
            get(data, inObject(data, "screen"), "height", deskH_);
            for (const auto& obj : windowObjects(data, ok)) {
                Item it;
                get(obj, 0, "type", it.type);
                readBounds(obj, it.x, it.y, it.w, it.h);
                windows_.push_back(it);
            }
        }
        drawView();
    }

    void draw() override
    {
        const TColorRGB inside(0x33, 0x33, 0x55);
        const TColorAttr desk(TColorRGB(0x55, 0x55, 0x55), TColorRGB(0x11, 0x11, 0x11)), room(TColorRGB(0xFF, 0xFF, 0xFF), inside),
                         frame(TColorRGB(0x88, 0x88, 0xCC), inside), label(TColorRGB(0xFF, 0xFF, 0x88), inside);
        struct Cell { char ch; TColorAttr colour; };
        std::vector<std::vector<Cell>> grid(size.y, std::vector<Cell>(size.x, Cell{' ', desk}));
        const float sx = deskW_ > 0 ? (float) size.x / deskW_ : 1.0f, sy = deskH_ > 0 ? (float) size.y / deskH_ : 1.0f;
        for (auto it = windows_.rbegin(); it != windows_.rend(); ++it) {   // saved front to back
            const int x0 = std::max(0, (int) (it->x * sx)), x1 = std::min((int) size.x, (int) ((it->x + it->w) * sx)) - 1;
            const int y0 = std::max(0, (int) (it->y * sy)), y1 = std::min((int) size.y, (int) ((it->y + it->h) * sy)) - 1;
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x) {
                    const bool top = y == y0, bottom = y == y1, left = x == x0, right = x == x1;
                    // The label sits in the row under the top edge, inside the frame.
                    const bool named = y == y0 + 1 && !bottom && !left && !right && x - x0 - 1 < (int) it->type.size();
                    char ch = bottom ? (right ? '\xD9' : left ? '\xC0' : '\xC4') : top ? (right ? '\xBF' : left ? '\xDA' : '\xC4')
                            : left || right ? '\xB3' : named ? it->type[x - x0 - 1] : ' ';
                    grid[y][x] = Cell{ch, top || bottom || left || right ? frame : named ? label : room};
                }
        }
        TDrawBuffer b;
        for (int y = 0; y < size.y; ++y) {
            for (int x = 0; x < size.x; ++x) b.moveChar(x, grid[y][x].ch, grid[y][x].colour, 1);
            writeLine(0, y, size.x, 1, b);
        }
    }

private:
    struct Item { std::string type; int x = 0, y = 0, w = 20, h = 10; };
    std::vector<Item> windows_;
    int deskW_ = 80, deskH_ = 24;
};

static const ushort cmWsLoad   = 281;
static const ushort cmWsRename = 282;
static const ushort cmWsDelete = 283;

// The list of files on the left and the preview of the focused one on the right.
class TManageWorkspacesDialog : public TDialog
{
public:
    std::vector<std::string> paths;

    explicit TManageWorkspacesDialog(const std::vector<std::string>& files) :
        TWindowInit(&TDialog::initFrame),
        TDialog(TRect(0, 0, 72, 22), "Manage Workspaces"),
        paths(files)
    {
        options |= ofCentered;
        const int listW = 32, bottom = size.y - 4, button = size.y - 3;
        TScrollBar* sb = new TScrollBar(TRect(listW - 1, 2, listW, bottom));
        insert(sb);
        insert(list_ = new TListBox(TRect(2, 2, listW - 1, bottom), 1, sb));
        insert(preview_ = new TWorkspacePreview(TRect(listW + 1, 2, size.x - 2, bottom)));
        rebuild(0);
        insert(new TButton(TRect(2, button, 14, button + 2), "~L~oad", cmWsLoad, bfDefault));
        insert(new TButton(TRect(15, button, 29, button + 2), "~R~ename", cmWsRename, bfNormal));
        insert(new TButton(TRect(30, button, 44, button + 2), "~D~elete", cmWsDelete, bfNormal));
        insert(new TButton(TRect(45, button, 57, button + 2), "~C~lose", cmCancel, bfNormal));
    }

    std::string* focused()
    {
        return list_->focused >= 0 && list_->focused < (int) paths.size() ? &paths[list_->focused] : nullptr;
    }

    void rebuild(int focus)
    {
        std::vector<std::string> labels;
        for (const auto& p : paths) labels.push_back(recentWorkspaceLabel(p));
        list_->newList(makeStringCollection(labels));
        list_->focusItem(std::max(0, std::min(focus, (int) labels.size() - 1)));
        if (auto* path = focused()) preview_->show(*path);
    }
    int focusedIndex() const { return list_->focused; }

    void handleEvent(TEvent& event) override
    {
        const int before = list_->focused;
        TDialog::handleEvent(event);
        if (event.what == evCommand && event.message.command >= cmWsLoad && event.message.command <= cmWsDelete && (state & sfModal)) {
            endModal(event.message.command);
            clearEvent(event);
        }
        if (list_->focused != before)
            if (auto* path = focused()) preview_->show(*path);
    }

private:
    TListBox* list_;
    TWorkspacePreview* preview_;
};

void TWwdosApp::manageWorkspaces()
{
    const std::vector<std::string> files = savedWorkspaces(50);
    if (files.empty()) {
        messageBox("No saved workspaces found.", mfInformation | mfOKButton);
        return;
    }
    auto* dlg = new TManageWorkspacesDialog(files);
    std::string load;
    while (load.empty() && !dlg->paths.empty()) {
        const ushort cmd = execView(dlg);
        std::string* path = dlg->focused();
        if (cmd < cmWsLoad || cmd > cmWsDelete) break;
        if (!path) continue;
        if (cmd == cmWsLoad) {
            load = *path;
        } else if (cmd == cmWsRename) {
            const std::string old = workspaceName(*path);
            char name[256] = {};
            std::strncpy(name, old.c_str(), sizeof(name) - 1);
            if (inputBox("Rename Workspace", "New ~n~ame:", name, sizeof(name) - 1) != cmOK || !*name || name == old) continue;
            const std::string renamed = workspacePath(name);
            if (std::rename(path->c_str(), renamed.c_str()) != 0) continue;
            *path = renamed;
            dlg->rebuild(dlg->focusedIndex());
            rescanWorkspaces();
        } else {
            if (messageBox(("Delete " + recentWorkspaceLabel(*path) + "?").c_str(), mfConfirmation | mfYesButton | mfNoButton) != cmYes) continue;
            std::remove(path->c_str());
            const int at = dlg->focusedIndex();
            dlg->paths.erase(dlg->paths.begin() + at);
            if (!dlg->paths.empty()) dlg->rebuild(at);
            rescanWorkspaces();
        }
    }
    destroy(dlg);
    if (!load.empty()) openWorkspaceFile(load);
}

// --- For the socket and the command registry: the same without dialogs, which would hold the event loop ---

std::string api_save_workspace(TWwdosApp& app, const std::string& path)
{
    if (!path.empty()) return app.saveWorkspacePath(path) ? "ok saved " + path : "err cannot write " + path;
    const std::string snapshot = saveLast(app);
    return snapshot.empty() ? std::string("err cannot write ") + kLastWorkspace : std::string("ok saved ") + kLastWorkspace + " " + snapshot;
}
bool api_save_workspace_path(TWwdosApp& app, const std::string& path) { return app.saveWorkspacePath(path); }

std::string api_open_workspace_path(TWwdosApp& app, const std::string& path)
{
    const std::string why = app.loadWorkspaceFromFile(path);
    fprintf(stderr, "[workspace] open path=%s ok=%s%s%s\n", path.c_str(), why.empty() ? "true" : "false", why.empty() ? "" : " ", why.c_str());
    return why;
}
