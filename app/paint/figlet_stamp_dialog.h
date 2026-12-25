// Text, a font list and a preview: the dialog that picks FIGlet lettering to stamp on a painting.
#ifndef FIGLET_STAMP_DIALOG_H
#define FIGLET_STAMP_DIALOG_H

#define Uses_TDialog
#define Uses_TInputLine
#define Uses_TListBox
#include <tvision/tv.h>

#include <string>
#include <vector>

class TFigletPreview;

class TFigletStampDialog : public TDialog {
public:
    TFigletStampDialog(const std::string& initialText, const std::string& initialFont);
    void handleEvent(TEvent& event) override;
    std::string text() const;
    std::string font;

private:
    void updatePreview();

    TInputLine* input;
    TListBox* fonts;
    TFigletPreview* preview;
    std::string shownText;
    int shownFont = 0;
};

#endif // FIGLET_STAMP_DIALOG_H
