// What is on the menu bar and the status line, and the texts of the Help menu.

#define Uses_TKeys
#define Uses_TMenu
#define Uses_TMenuItem
#define Uses_TSubMenu
#define Uses_TStatusDef
#define Uses_TStatusItem
#define Uses_MsgBox
#define Uses_TScreen
#include "wwdos_app.h"

#include "app_chrome.h"
#include "app_commands.h"
#include "desk_feature.h"
#include "desk_mosh.h"
#include "figlet_text_view.h"
#include "figlet_utils.h"
#include "llm/base/auth_config.h"
#include "resident_life.h"
#include "resident_listen.h"
#include "resident_senses.h"
#include "room_chat_view.h"
#include "terminal_transport.h"
#include "tvterm_view.h"
#include "wild.h"
#include "sun.h"
#include "carry.h"
#include "dive.h"
#include "still.h"

#include <algorithm>

// A submenu's items are built last to first, each holding the next.

static TMenuItem& recentWorkspacesMenu()
{
    const std::vector<std::string> files = savedWorkspaces(kMaxRecentWorkspaces);
    TMenuItem* items = files.empty() ? new TMenuItem("(none)", cmNoOp, kbNoKey) : nullptr;   // command 0 would mean a submenu
    for (size_t i = files.size(); i-- > 0;)
        items = new TMenuItem(recentWorkspaceLabel(files[i]), ushort(cmRecentWorkspace + i), kbNoKey, hcNoContext, nullptr, items);
    return *new TMenuItem("Re~c~ent >", kbNoKey, new TMenu(*items), hcNoContext, nullptr);
}

// Edit > FIGlet Font: a submenu for each category, then the full list.
static TMenuItem& figletFontMenu()
{
    TMenuItem* items = &newLine();
    items->next = new TMenuItem("~M~ore Fonts...", cmFigletMoreFonts, kbNoKey);
    const auto& categories = figlet::catalogue().categories;
    for (size_t c = categories.size(); c-- > 0;)
        if (TMenuItem* fonts = figlet::buildCategoryMenuItems(categories[c], cmFigletCatFontBase, ""))
            items = new TMenuItem(categories[c].name, kbNoKey, new TMenu(*fonts), hcNoContext, items);
    return *new TMenuItem("FIGlet ~F~ont", kbNoKey, new TMenu(*items), hcNoContext, nullptr);
}

// Tools > Desk things: every desk feature's menu items (desk_feature.h); a line when there are none.
static TMenuItem& deskFeatureMenu()
{
    const auto& features = ww::featureMenuItems();
    if (features.empty()) return newLine();
    TMenuItem* items = nullptr;
    for (size_t i = features.size(); i-- > 0;)
        items = new TMenuItem(features[i].label, ushort(ww::kFeatureMenuBase + i), kbNoKey, hcNoContext, nullptr, items);
    return *new TMenuItem("~D~esk things", kbNoKey, new TMenu(*items));
}

TMenuBar* TWwdosApp::initMenuBar(TRect r)
{
    r.b.y = r.a.y + 1;
    return newMenuBar(r,
        *new TSubMenu("~F~ile", kbAltF) +
            *new TMenuItem("New ~T~est Pattern", cmNewWindow, kbCtrlN) +
            *new TMenuItem("New ~H~-Gradient", cmNewGradientH, kbNoKey) +
            *new TMenuItem("New ~V~-Gradient", cmNewGradientV, kbNoKey) +
            *new TMenuItem("New ~R~adial Gradient", cmNewGradientR, kbNoKey) +
            *new TMenuItem("New ~D~iagonal Gradient", cmNewGradientD, kbNoKey) +
            *new TMenuItem("New ~A~nimation", cmNewDonut, kbCtrlD) +
            newLine() +
            *new TMenuItem("~O~pen Text/Animation...", cmOpenAnimation, kbCtrlO) +
            *new TMenuItem("Open ~I~mage...", cmOpenImageFile, kbNoKey) +
            *new TMenuItem("Open Mo~n~odraw...", cmOpenMonodraw, kbNoKey) +
            newLine() +
            *new TMenuItem("~S~ave Workspace", cmSaveWorkspace, kbCtrlS) +
            *new TMenuItem("Save Wor~k~space As...", cmSaveWorkspaceAs, kbNoKey) +
            *new TMenuItem("Open ~W~orkspace...", cmOpenWorkspace, kbNoKey) +
            *new TMenuItem("~M~anage Workspaces...", cmManageWorkspaces, kbNoKey) +
            recentWorkspacesMenu() +
            newLine() +
            *new TMenuItem("E~x~it", cmQuit, cmQuit, hcNoContext, "Alt-X") +
        *new TSubMenu("~E~dit", kbAltE) +
            *new TMenuItem("~C~opy Page", cmCopy, kbCtrlIns) +
            newLine() +
            *new TMenuItem("Sc~r~eenshot", cmScreenshot, kbCtrlP) +
            newLine() +
            (TMenuItem&) (
                *new TSubMenu("Pattern ~M~ode", kbNoKey) +
                    *new TMenuItem(USE_CONTINUOUS_PATTERN ? "\x04 ~C~ontinuous (Diagonal)" : "  ~C~ontinuous (Diagonal)",
                                  cmPatternContinuous, kbNoKey) +
                    *new TMenuItem(!USE_CONTINUOUS_PATTERN ? "\x04 ~T~iled (Cropped)" : "  ~T~iled (Cropped)",
                                  cmPatternTiled, kbNoKey)
            ) +
            newLine() +
            *new TMenuItem("FIGlet Edit ~T~ext...", cmFigletEditText, kbNoKey) +
            figletFontMenu() +
        *new TSubMenu("~V~iew", kbAltV) +
            *new TMenuItem("Pan Home", cmPanHome, kbAltHome, hcNoContext, "Alt-Home") +
            *new TMenuItem("Leave It Alone", wild::cmWild, kbNoKey) +
            *new TMenuItem("Put The Sun On", sun::cmSun, kbNoKey) +
            *new TMenuItem("Have You Got Your End", carry::cmCarry, kbNoKey) +
            *new TMenuItem("Breathe In", dive::cmDive, kbNoKey) +
            *new TMenuItem("Stand Still Very Fast", still::cmStill, kbNoKey) +
            *new TMenuItem("ASCII Grid ~D~emo", cmAsciiGridDemo, kbNoKey) +
            *new TMenuItem("~A~nimated Blocks", cmAnimatedBlocks, kbNoKey) +
            *new TMenuItem("Animated Gradie~n~t", cmAnimatedGradient, kbNoKey) +
            *new TMenuItem("Animated S~c~ore", cmAnimatedScore, kbNoKey) +
            *new TMenuItem("Score BG Co~l~or...", cmScoreBgColor, kbNoKey) +
            *new TMenuItem("~V~erse Field (Generative)", cmVerseField, kbNoKey) +
            *new TMenuItem("~O~rbit Field (Generative)", cmOrbitField, kbNoKey) +
            *new TMenuItem("M~y~celium Field (Generative)", cmMyceliumField, kbNoKey) +
            *new TMenuItem("~T~orus Field (Generative)", cmTorusField, kbNoKey) +
            *new TMenuItem("C~u~be Spinner (Generative)", cmCubeField, kbNoKey) +
            *new TMenuItem("Monster ~P~ortal (Generative)", cmMonsterPortal, kbNoKey) +
            *new TMenuItem("The Hill", cmHill, kbNoKey) +
            *new TMenuItem("The Same Spot, Another Time", cmWhen, kbNoKey) +
            *new TMenuItem("Monster Ve~r~se (Generative)", cmMonsterVerse, kbNoKey) +
            *new TMenuItem("Monster Cam (Emo~j~i)", cmMonsterCam, kbNoKey) +
            *new TMenuItem("~B~ackrooms TV", cmBackroomsTv, kbNoKey) +
            *new TMenuItem("TR-~8~08 Drum Machine", cmTr808, kbNoKey) +
            *new TMenuItem("Desk Mos~h~ on/off", deskmosh::cmMoshToggle, kbAltM, hcNoContext, "Alt-M") +
            *new TMenuItem("Synth (PC Speaker, FM)", cmSynth, kbNoKey) +
            newLine() +
            *new TMenuItem("Application~s~", cmAppLauncher, kbNoKey) +
            *new TMenuItem("ASCII ~G~allery", cmAsciiGallery, kbNoKey) +
            newLine() +
            (TMenuItem&)(
                *new TSubMenu("Gam~e~s", kbNoKey) +
                    *new TMenuItem("~M~icropolis City Builder", cmMicropolisAscii, kbNoKey) +
                    *new TMenuItem("~Q~uadra (Falling Blocks)", cmQuadra, kbNoKey) +
                    *new TMenuItem("~S~nake", cmSnake, kbNoKey) +
                    *new TMenuItem("Wib~W~ob Rogue", cmRogue, kbNoKey) +
                    *new TMenuItem("~D~eep Signal", cmDeepSignal, kbNoKey)
            ) +
            newLine() +
            *new TMenuItem("Pa~i~nt Canvas", cmNewPaintCanvas, kbNoKey) +
            *new TMenuItem("~F~IGlet Text", cmNewFigletText, kbNoKey) +
            newLine() +
            *new TMenuItem("Scra~m~ble Cat", cmScrambleCat, kbF8) +
        *new TSubMenu("~W~indow", kbAltW) +
            *new TMenuItem("~T~ext Editor", cmTextEditor, kbNoKey) +
            *new TMenuItem("~B~rowser", cmBrowser, kbCtrlB) +
            *new TMenuItem("Te~r~minal", cmOpenTerminal, kbNoKey) +
            *new TMenuItem("Pa~u~se or Play Terminal", termtransport::cmTermToggle, kbNoKey, hcNoContext, "Alt-P") +
            *new TMenuItem("~G~rab Keyboard (Terminal)", termtransport::cmTermGrab, kbNoKey) +
            *new TMenuItem("~O~pen Text File (Transparent)...", cmOpenTransparentText, kbNoKey) +
            newLine() +
            *new TMenuItem("~C~ascade", cmCascade, kbNoKey) +
            *new TMenuItem("Ti~l~e", cmTile, kbNoKey) +
            *new TMenuItem("Send to Bac~k~", cmSendToBack, kbNoKey) +
            newLine() +
            *new TMenuItem("~N~ext", cmNext, kbF6) +
            *new TMenuItem("~P~revious", cmPrev, kbShiftF6) +
            newLine() +
            *new TMenuItem("Clos~e~", cmClose, kbAltF3) +
            *new TMenuItem("Close ~A~ll", cmCloseAll, kbNoKey) +
        *new TSubMenu("~T~ools", kbAltT) +
            *new TMenuItem("~W~ib&Wob Chat", cmWibWobChat, kbF12) +
            *new TMenuItem("~R~oom Chat", cmRoomChat, kbNoKey) +
            *new TMenuItem("~F~eed (who did what)", cmFeed, kbNoKey) +
            newLine() +
            *new TMenuItem("~Q~uantum Printer", cmQuantumPrinter, kbF11) +
            deskFeatureMenu() +
            newLine() +
            *new TMenuItem("API ~K~ey...", cmApiKey, kbNoKey) +
            newLine() +
            (TMenuItem&)(
                *new TSubMenu("Re~s~idents", kbNoKey) +
                    *new TMenuItem("Console ~k~ey", resident::cmResidentKey, kbNoKey, hcNoContext, "off") +
                    *new TMenuItem("Reading ~m~arks", resident::cmResidentMarks, kbNoKey, hcNoContext, "on") +
                    *new TMenuItem("Visible ~h~and", resident::cmResidentHand, kbNoKey, hcNoContext, "on") +
                    *new TMenuItem("~L~istening", resident::cmResidentListen, kbNoKey, hcNoContext, "off") +
                    newLine() +
                    *new TMenuItem("L~o~gbook (LOG.TXT)", life::cmLifeLogbook, kbNoKey) +
                    *new TMenuItem("Guest~b~ook (GUESTS.TXT)", life::cmLifeGuestbook, kbNoKey) +
                    *new TMenuItem("Sign the ~g~uestbook", life::cmLifeSign, kbNoKey) +
                    *new TMenuItem("Write the ~w~ill", life::cmLifeWill, kbNoKey) +
                    *new TMenuItem("~T~ime of their own", life::cmLifeOwn, kbNoKey) +
                    *new TMenuItem("Their ~p~rograms (TOOLS)", life::cmLifeTools, kbNoKey) +
                    *new TMenuItem("~F~ilm of the last waking", life::cmLifeFilm, kbNoKey) +
                    *new TMenuItem("Who is ~i~n (the door)", life::cmLifeDoor, kbNoKey) +
                    *new TMenuItem("Operator's pa~n~el", life::cmLifePanel, kbNoKey) +
                    newLine() +
                    *new TMenuItem("~A~bout the residents", resident::cmResidentAbout, kbNoKey)
            ) +
        *new TSubMenu("~H~elp", kbAltH) +
            *new TMenuItem("~A~bout WibWob-DOS", cmAbout, kbNoKey) +
            *new TMenuItem("~K~eyboard Shortcuts", cmKeyboardShortcuts, kbNoKey) +
            *new TMenuItem("A~P~I Key Help", cmApiKeyHelp, kbNoKey) +
            *new TMenuItem("~L~LM Status", cmLlmStatus, kbNoKey)
    );
}

TStatusLine* TWwdosApp::initStatusLine(TRect r)
{
    r.a.y = r.b.y - 1;
    return newStatusLine(r,
        // A terminal window holding the keyboard (Window > Grab Keyboard): every other key goes to
        // its program; Alt-End gives the keyboard back, Alt-P still pauses (terminal_transport.cpp).
        *new TStatusDef(termtransport::hcTerminalGrab, termtransport::hcTerminalGrab) +
            *new TStatusItem("~Alt-End~ Release keyboard", kbAltEnd, termtransport::cmTermRelease) +
            *new TStatusItem("~Alt-P~ Pause/Play", kbAltP, termtransport::cmTermToggle) +
        // A focused terminal window: Alt-P pauses and plays its program (terminal_transport.cpp).
        *new TStatusDef(termtransport::hcTerminal, termtransport::hcTerminal) +
            *new TStatusItem("~Alt-P~ Pause/Play", kbAltP, termtransport::cmTermToggle) +
            *new TStatusItem("~Alt-X~ Exit", kbAltX, cmQuit) +
            *new TStatusItem("~F6~ Next", kbF6, cmNext) +
            *new TStatusItem("~Alt-F3~ Close", kbAltF3, cmClose) +
            *new TStatusItem("~F8~ Scramble", kbF8, cmScrambleCat) +
            *new TStatusItem(0, kbF10, cmMenu) +
            *new TStatusItem(0, kbAltM, deskmosh::cmMoshToggle) +
        *new TStatusDef(0, 0xFFFF) +
            *new TStatusItem("~Alt-X~ Exit", kbAltX, cmQuit) +
            *new TStatusItem("~Ctrl-N~ New Window", kbCtrlN, cmNewWindow) +
            *new TStatusItem("~F5~ Repaint", kbF5, cmRepaint) +
            *new TStatusItem("~F6~ Next", kbF6, cmNext) +
            *new TStatusItem("~Alt-F3~ Close", kbAltF3, cmClose) +
            *new TStatusItem("~F8~ Scramble", kbF8, cmScrambleCat) +
            *new TStatusItem(0, kbF10, cmMenu) +
            *new TStatusItem(0, kbAltM, deskmosh::cmMoshToggle) +
            *new TStatusItem(0, kbAltP, termtransport::cmTermToggle) +
            *new TStatusItem(0, kbAltQ, life::cmLifeStopAll) +
            *new TStatusItem(0, kbAltHome, cmPanHome)
    );
}

void showHelp(ushort command)
{
    const ushort info = mfInformation | mfOKButton;
    if (command == cmAbout) {
        const TRect screen(0, 0, TScreen::screenWidth, TScreen::screenHeight);
        messageBoxRect(ww::centred(screen, std::min(58, screen.b.x - 2), std::min(15, screen.b.y - 2)),
            "\x03WibWob-DOS\n"
            "\x03༼つ◕‿◕‿⚆༽つ ༼つ⚆‿◕‿◕༽つ\n\n"
            "\x03version 0." WWDOS_BUILD_NO " (" WWDOS_COMMIT ")\n"
            "\x03" "Built with Turbo Vision\n\n"
            "\x03github.com/j-greig/wibandwob-dos-tvision\n"
            "\x03wibandwob.com",
            info);
    } else if (command == cmKeyboardShortcuts) {
        messageBox(
            "Keyboard Shortcuts\n\n"
            "Ctrl+N   New Test Pattern\n"
            "Ctrl+D   New Animation\n"
            "Ctrl+O   Open Text/Animation\n"
            "Ctrl+B   Browser\n"
            "Ctrl+S   Save Workspace\n"
            "Ctrl+P   Screenshot\n"
            "Ctrl+Ins Copy Page\n"
            "F5       Repaint\n"
            "F6       Next Window\n"
            "Shift+F6 Previous Window\n"
            "F8       Scramble (cycle)\n"
            "F12      Wib&Wob Chat\n"
            "Alt+F3   Close Window\n"
            "Alt+X    Exit",
            info);
    } else if (command == cmApiKeyHelp) {
        messageBox(
            "API Key (ANTHROPIC_API_KEY)\n\n"
            "Fallback auth for Scramble Cat and\n"
            "Wib&Wob Chat when Claude Code CLI\n"
            "is not logged in.\n\n"
            "Set via:\n"
            "  1. ANTHROPIC_API_KEY env var\n"
            "  2. Tools > API Key dialog\n\n"
            "Preferred: run 'claude /login'\n"
            "See Help > LLM Status for details.",
            info);
    } else if (command == cmLlmStatus) {
        messageBox(AuthConfig::instance().statusSummary().c_str(), info);
    }
}
