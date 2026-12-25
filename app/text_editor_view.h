// The text editor: a person types in it, and the API sends it text and FIGlet lettering.
#ifndef TEXT_EDITOR_VIEW_H
#define TEXT_EDITOR_VIEW_H

#include "art_view.h"
#include "ega_theme.h"

class TTextEditorView : public TView, public ww::Describable {
public:
    TTextEditorView(const TRect& bounds, TScrollBar* bar);

    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override;
    void draw() override;
    void handleEvent(TEvent& ev) override;
    void setState(ushort aState, Boolean enable) override;
    void changeBounds(const TRect& bounds) override;

    // mode is append, replace or insert; position (for insert) is cursor, start or end.
    void sendText(const std::string& content, const std::string& mode = "append", const std::string& position = "end");
    void sendFigletText(const std::string& text, const std::string& font = "standard", int width = 0, const std::string& mode = "append");
    const std::vector<std::string>& getLines() const { return lines; }

private:
    // A line longer than the view is shown on several rows, broken at the width.
    struct Row { size_t line, start, len; };

    void insertText(const std::string& content, size_t line, size_t col);
    void rebuildRows();
    size_t cursorRow() const;
    void moveRows(int by);
    void scrollToCursor();

    std::vector<std::string> lines {""};
    std::vector<Row> rows;
    size_t cursorLine {0}, cursorCol {0};
    size_t scrollTop {0};                   // a row
    TScrollBar* bar;
};

class TTextEditorWindow : public TTileWindow {
public:
    TTextEditorWindow(const TRect& r, const char* title = "Text Editor");
    void setup();
    TTextEditorView* getEditorView() { return editorView; }
    WW_COLOUR_PALETTE_OVERRIDE
private:
    TTextEditorView* editorView {nullptr};
};

TWindow* createTextEditorWindow(const TRect& bounds, const char* title = "Text Editor");

#endif // TEXT_EDITOR_VIEW_H
