// The primer gallery: files under letter tabs on the left, the file in focus shown on the right.
#ifndef ASCII_GALLERY_VIEW_H
#define ASCII_GALLERY_VIEW_H

#define Uses_TInputLine
#include "art_view.h"
#include <tvision/tv.h>

class TTabBar;

// Rows of text with a scroll bar beside them.
class TGalleryPane : public TView {
public:
    TGalleryPane(const TRect& bounds, TScrollBar* bar);
    void handleEvent(TEvent& event) override;
    void showRows(std::vector<std::string> newRows);    // from the top
    void syncBar();

protected:
    virtual void clicked(TEvent&) {}
    virtual void key(ushort code) = 0;                  // an arrow, a page key, Home or End
    std::vector<std::string> rows;
    int top {0};
    TScrollBar* bar;
};

class TGalleryFileList : public TGalleryPane {
public:
    TGalleryFileList(const TRect& bounds, TScrollBar* bar) : TGalleryPane(bounds, bar) { growMode = gfGrowHiY; }
    void draw() override;
    void handleEvent(TEvent& event) override;
    void setFiles(const std::vector<std::string>& files) { focused = 0; showRows(files); }
    std::string focusedFile() const { return focused < (int)rows.size() ? rows[focused] : std::string(); }

protected:
    void clicked(TEvent& event) override;
    void key(ushort code) override;

private:
    void focusOn(int row);
    int focused {0};
};

// The first frame of a primer.
class TGalleryPreview : public TGalleryPane {
public:
    TGalleryPreview(const TRect& bounds, TScrollBar* bar) : TGalleryPane(bounds, bar) { growMode = gfGrowHiX | gfGrowHiY; }
    void draw() override;
    void loadFile(const std::string& path);
    void clear() { path.clear(); showRows({}); }

protected:
    void key(ushort code) override;

private:
    std::string path;
};

class TGalleryWindow : public TWindow, public ww::Describable {
public:
    TGalleryWindow(const TRect& bounds, const std::string& primerDir);
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override;
    void handleEvent(TEvent& event) override;
    int getSelected() const;
    const std::string& getSearchText() const { return lastSearchText; }
    void setSelected(int tab);
    void setSearchText(const std::string& text);

private:
    bool finding() const;
    void chosen();                  // a tab was
    void applyFilter();
    void updatePreview();
    void cycleFocus(int step);

    TTabBar* tabBar;
    TGalleryFileList* fileList;
    TGalleryPreview* preview;
    TScrollBar* listBar;
    TInputLine* searchInput;
    const std::string primerDir;
    std::vector<std::string> allFiles;
    std::string lastSearchText;
};

TWindow* createAsciiGalleryWindow(const TRect& bounds);

#endif // ASCII_GALLERY_VIEW_H
