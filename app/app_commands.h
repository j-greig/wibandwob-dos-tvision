// The desktop's own menu command numbers. Menu commands are global: grep app/ for a number before taking it
// (CLAUDE.md lists the ranges other files use). Some views repeat a value here for their context menus.
#pragma once

#define Uses_TKeys
#include <tvision/tv.h>

#include "scramble_view.h"

// File menu commands
const ushort cmNewWindow = 100;
const ushort cmNewGradientH = 102;
const ushort cmNewGradientV = 103;
const ushort cmNewGradientR = 104;
const ushort cmNewGradientD = 105;
const ushort cmNewDonut = 108;
const ushort cmOpenAnimation = 109;
const ushort cmSaveWorkspace = 110;
const ushort cmOpenWorkspace = 115;
const ushort cmSaveWorkspaceAs = 120;
const ushort cmManageWorkspaces = 280;
const ushort cmRecentWorkspace = 275;  // 275..279
const ushort cmNewPaintCanvas = 113;
const ushort cmNewFigletText = 119;
const ushort cmOpenImageFile = 114;

// Window menu commands
const ushort cmOpenTransparentText = 116;
const ushort cmOpenMonodraw = 118;

// Edit menu commands
const ushort cmScreenshot = 101;
const ushort cmPatternContinuous = 106;
const ushort cmPatternTiled = 107;
const ushort cmPanHome = 9977;   // View > Pan Home, Alt-Home (docs/pan-mode.md)

// View menu commands
const ushort cmTextEditor = 130;
const ushort cmAsciiGridDemo = 132;
const ushort cmAnimatedBlocks = 134;
const ushort cmAnimatedGradient = 135;
const ushort cmAnimatedScore = 136;
const ushort cmScoreBgColor = 137;
const ushort cmVerseField = 138;
const ushort cmOrbitField = 150;
const ushort cmMyceliumField = 151;
const ushort cmTorusField = 152;
const ushort cmCubeField = 153;
const ushort cmMonsterPortal = 154;
const ushort cmHill = 157;
const ushort cmWhen = 9979;              // View > The Same Spot, Another Time (when_window.cpp)
const ushort cmMonsterVerse = 155;
const ushort cmMonsterCam   = 156;

// Tools menu commands
const ushort cmFeed = 9965;              // Tools > Feed: the act log, live (feed_view.cpp)
const ushort cmQuantumPrinter = 128;
const ushort cmWibWobChat = 131;
const ushort cmSendToBack = 133;
const ushort cmRepaint = 161;      // Force repaint
const ushort cmBrowser = 170;      // Browser window
const ushort cmApiKey = 171;       // API key entry dialog
const ushort cmScrambleCat = cmScrambleToggle;  // 180, scramble_view.h

// Help menu commands
const ushort cmAbout = 129;
const ushort cmKeyboardShortcuts = 210;
const ushort cmApiKeyHelp = 212;
const ushort cmLlmStatus = 230;
const ushort cmMicropolisAscii = 213;
const ushort cmQuadra = 215;
const ushort cmSnake = 216;
const ushort cmRogue = 217;
// 218 cmRogueHackTerminal and 220 cmDeepSignalTerminal: declared by the games' headers, defined in wwdos_app.cpp
const ushort cmDeepSignal = 219;
const ushort cmOpenTerminal = 214;
const ushort cmAppLauncher = 232;    // Applications folder browser
const ushort cmScrambleReply = 233;  // Async Scramble LLM response ready
const ushort cmAsciiGallery = 234;   // ASCII Art Gallery browser
const ushort cmBackroomsTv = 284;    // Backrooms TV live art window
const ushort cmTr808 = 290;          // TR-808 drum machine
const ushort cmSynth = 296;          // the machine's synth (app/sound)

// Right-click context menu commands
const ushort cmCtxToggleShadow = 250;
const ushort cmCtxClearTitle = 251;
const ushort cmCtxToggleFrame = 252;
const ushort cmCtxGalleryToggle = 253;

// Desktop right-click preset commands
const ushort cmDeskPresetBase = 260;  // 260..270 for up to 11 presets (ega_solid is 270)
const ushort cmDeskGallery = 271;
