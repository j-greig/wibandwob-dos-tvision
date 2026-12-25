// The shells two games open beside themselves: a data chip pushed into a dungeon terminal (WibWob Rogue), a
// signal decoded aboard ship (Deep Signal). Each plays a short show typed into a real shell.

#include "wwdos_app.h"

#include "tvterm_view.h"

#include <algorithm>
#include <cstring>
#include <sstream>

// Each line is echoed; "~0.3" waits that many seconds.
static const char* const kSignals[] = {
    // navigation beacon
    "Scanning frequency bands...\n~0.4\n  _/\\  /\\  /\\  /\\  /\\_\n /    \\/  \\/  \\/  \\/   \n"
    "~0.3\n\nSignal type: NAVIGATION BEACON\nOrigin: Automated relay station\n"
    "Message: SAFE HARBOR AT SECTOR 0,0\n\n[SIGNAL 1/5 DECODED]",
    // distress call
    "Intercepting transmission...\n~0.3\n...---... ...---... ...---...\n~0.4\n\n"
    "Pattern: SOS (universal distress)\nSignal age: 847 standard years\n~0.3\n"
    "Origin: Colony ship MERIDIAN\nStatus: No life signs detected\n\n[SIGNAL 2/5 DECODED]",
    // science data
    "Receiving data burst...\n~0.3\n01001000 01000101 01001100\n~0.2\n01010000 00100000 01010101\n"
    "~0.2\n01010011 00100000 01010000\n~0.3\n\nDecoding binary stream...\n~0.4\n"
    "Content: STELLAR CARTOGRAPHY DATA\nCatalog: 2,847 uncharted systems\n\n[SIGNAL 3/5 DECODED]",
    // warning
    "Encrypted signal detected!\n~0.3\nAttempting decryption...\n~0.2\n  [####----------] 28%%\n~0.3\n"
    "  [########------] 57%%\n~0.2\n  [############--] 85%%\n~0.2\n  [################] 100%%\n~0.3\n\n"
    "*** WARNING BUOY ***\nANOMALOUS REGION - DO NOT APPROACH\nSPATIAL DISTORTION DETECTED\n\n"
    "[SIGNAL 4/5 DECODED]",
    // first contact
    "Unknown modulation detected!\n~0.5\nFrequency: Non-standard\n~0.3\nPattern analysis...\n~0.4\n\n"
    "  *   *   *\n~0.2\n   * * * *\n~0.2\n    * * *\n~0.2\n   * * * *\n~0.2\n  *   *   *\n~0.3\n\n"
    "Mathematical structure detected!\nContent: PRIME SEQUENCE + COORDINATES\n"
    "Assessment: FIRST CONTACT PROTOCOL\n\n=== ALL 5 SIGNALS DECODED ===\nMISSION COMPLETE!",
};

static const char* const kAnomalies[] = {
    // spatial rift
    "Spatial distortion detected!\n~0.3\n\n     .  * .     \n   ~~ * ~~ ~~   \n  ~~~~ * ~~~~   \n"
    "   ~~ * ~~ ~~   \n     .  * .     \n\nType: Spatial Rift\nDiameter: 4.7 AU\n"
    "Status: Stable but impassable",
    // energy signature
    "Unidentified energy source!\n~0.3\nPower output: 4.2 x 10^26 watts\n~0.2\n\nSpectrum analysis:\n"
    "  low  |####          |\n  mid  |########      |\n  high |##############|\n\n"
    "Type: Unknown - possibly artificial\nOrigin: Pre-dates known civilizations",
    // temporal echo
    "Chronometric disturbance!\n~0.4\n\nTemporal readings:\n~0.2\n  Past:    ##########\n~0.2\n"
    "  Present: ####\n~0.2\n  Future:  ########\n~0.3\n\nType: Temporal Echo\n"
    "Events from multiple timelines\noverlap at this coordinate.",
};

static const char kHacked[] =
    "> Inserting data chip...\n~0.3\n> AUTHENTICATION: GRANTED\n~0.2\n> Downloading floor map...\n"
    "~0.3\n  [########----------] 42%%\n~0.2\n  [################--] 84%%\n~0.1\n"
    "  [####################] 100%%\n~0.2\n> MAP DATA EXTRACTED\n> Patching health subsystem...\n~0.2\n"
    "  +10 HP restored\n> Mining XP cache...\n~0.1\n  +5 XP acquired\n~0.2\n\n=== HACK COMPLETE ===";

static const char kDenied[] =
    "> Scanning credentials...\n~0.3\n> ERROR: No data chip detected\n~0.2\n\n  *** ACCESS DENIED ***\n"
    "\nInsert a data chip (d) to hack this terminal.\nFind data chips scattered in the dungeon.";

static std::string shellScript(const std::string& show)
{
    std::string out = "clear";
    std::istringstream in(show);
    for (std::string line; std::getline(in, line);)
        out += line.compare(0, 2, "~0") == 0 ? " && sleep " + line.substr(1) : " && echo '" + line + "'";
    return out + "\n";
}

// A terminal at the desk's top right with the show running in it; nullptr when none could be opened.
static TWindow* openShow(TWwdosApp& app, int width, int height, const std::string& show)
{
    const int x = std::max(0, app.deskTop->size.x - width - 1);
    TWindow* w = createTerminalWindow(TRect(x, 1, x + width, 1 + height));
    app.openOnDesk(w);
    auto* term = dynamic_cast<TWibWobTerminalWindow*>(w);
    if (term && !show.empty()) term->sendText(shellScript(show));
    return w;
}

void openRogueTerminal(TWwdosApp& app, bool hacked)
{
    openShow(app, 52, 18, std::string("=== DUNGEON TERMINAL v2.7 ===\n") + (hacked ? kHacked : kDenied) +
                          "\n\nType exit to close terminal");
}

// signal: 0-4 a signal, 10-12 an anomaly.
void openDeepSignalTerminal(TWwdosApp& app, int signal)
{
    std::string show;
    if (signal >= 0 && signal <= 4) show = std::string("=== SIGNAL ANALYZER v3.1 ===\n\n") + kSignals[signal];
    else if (signal >= 10 && signal <= 12) show = std::string("=== ANOMALY SCANNER ===\n\n") + kAnomalies[signal - 10];
    if (!show.empty()) show += "\n\nType exit to close";
    if (!openShow(app, 56, 20, show)) return;
    // The game keeps the keys.
    for (TWindow* w : ww::deskWindows())
        if (w->title && !std::strcmp(w->title, "Deep Signal")) w->select();
}
