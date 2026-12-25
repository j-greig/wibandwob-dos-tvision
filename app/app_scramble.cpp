// Scramble's window: F8 takes it round none, small and tall. What is typed to her goes to the command registry
// (a /command), to her knowledge base, or to a model whose reply comes back through the event loop.

#include "wwdos_app.h"

#include "app_commands.h"
#include "command_registry.h"

static std::string orNoReply(const std::string& text)
{
    return text.empty() ? "(no response from model — try again)" : text;
}

// Says it in the bubble and keeps it in the message list; spCount keeps her pose.
void TWwdosApp::scrambleSays(const std::string& text, ScramblePose pose)
{
    if (!scrambleWindow) return;
    if (auto* cat = scrambleWindow->getView()) {
        if (pose != spCount) cat->setPose(pose);
        cat->say(text);
    }
    if (auto* list = scrambleWindow->getMessageView()) list->addMessage("scramble", text);
}

void TWwdosApp::deliverScrambleReply()
{
    if (pendingScrambleReply.empty() || !scrambleWindow) return;
    std::string reply;
    reply.swap(pendingScrambleReply);
    scrambleSays(reply, spCurious);
}

// Asks the engine. True: a model is thinking and its reply arrives as cmScrambleReply. False: the answer
// was at hand, is in `answer` and has been said.
bool TWwdosApp::askScramble(const std::string& text, std::string& answer)
{
    bool waits = scrambleEngine.askAsync(text, answer, [this](const std::string& response) {
        // Runs from poll() inside idle(): nothing may draw her window here but the input line.
        pendingScrambleReply = orNoReply(response);
        auto* input = scrambleWindow ? scrambleWindow->getInputView() : nullptr;
        if (input && input->isThinking()) input->setThinking(false);
        TEvent event = {};
        event.what = evCommand;
        event.message.command = cmScrambleReply;
        putEvent(event);
    });
    if (waits) return true;
    pendingScrambleReply = orNoReply(answer);
    deliverScrambleReply();
    return false;
}

// "/cascade", "/scramble_say hello": runs a registry command. False when the registry has none by that name:
// the engine answers /help, /who and the unknown ones.
static bool runSlashCommand(TWwdosApp& app, const std::string& input)
{
    if (input.size() < 2 || input[0] != '/') return false;
    size_t space = input.find(' ');
    std::string name = input.substr(1, space == std::string::npos ? space : space - 1), args;
    if (space != std::string::npos && (space = input.find_first_not_of(' ', space)) != std::string::npos) args = input.substr(space);
    for (char& c : name) if (c >= 'A' && c <= 'Z') c += 32;

    bool known = false;
    for (const auto& cap : get_command_capabilities()) known = known || name == cap.name;
    if (!known) return false;

    std::map<std::string, std::string> kv;   // each command reads one of these
    if (!args.empty()) kv = {{"text", args}, {"path", args}, {"mode", args}, {"variant", args}};
    std::string result = exec_registry_command(app, name, kv);
    if (name == "scramble_say" || name == "scramble_pet") return true;   // these two have said it themselves
    if (result == "ok") result = "done. /ᐠ- -ᐟ\\";
    else if (result.rfind("err", 0) == 0) result += " (=^..^=)";
    app.scrambleSays(result);
    return true;
}

void TWwdosApp::wireScrambleInput()
{
    if (!scrambleWindow || !scrambleWindow->getInputView()) return;
    scrambleWindow->getInputView()->onSubmit = [this](const std::string& input) {
        if (!scrambleWindow) return;
        if (auto* list = scrambleWindow->getMessageView()) list->addMessage("you", input);
        if (input.empty() || input[0] != '/') {
            chatLog_.push_back({++chatSeq_, "you", input});
            if ((int) chatLog_.size() > kChatLogMax) chatLog_.pop_front();
        }
        std::string answer;
        if (runSlashCommand(*this, input) || !askScramble(input, answer)) return;
        if (auto* line = scrambleWindow->getInputView()) line->setThinking(true);
        if (auto* cat = scrambleWindow->getView()) {
            cat->setPose(spCurious);
            cat->say("... *thinking* /ᐠ｡ꞈ｡ᐟ\\");
        }
    };
}

// The app talks to one Scramble window. It is told when that window goes, however it is closed.
void TWwdosApp::adoptScramble(TScrambleWindow* window)
{
    scrambleWindow = window;
    scrambleState = window->getDisplayState();
    if (window->getView()) window->getView()->setEngine(&scrambleEngine);
    window->onGone = [this](TScrambleWindow* gone) {
        if (scrambleWindow != gone) return;
        scrambleWindow = nullptr;
        scrambleState = sdsHidden;
    };
    wireScrambleInput();
}

// None -> small, in the bottom right corner behind the other windows -> tall, down the right edge -> none.
void TWwdosApp::cycleScramble()
{
    const TRect desk = deskTop->getExtent();
    if (!scrambleWindow || scrambleState == sdsHidden) {
        TRect r(desk.b.x - 39, desk.b.y - 14, desk.b.x - 1, desk.b.y);
        adoptScramble(static_cast<TScrambleWindow*>(createScrambleWindow(r, sdsSmol)));
        deskTop->insert(scrambleWindow);
        if (deskTop->background) scrambleWindow->putInFrontOf((TView*) deskTop->background);
    } else if (scrambleState == sdsSmol) {
        scrambleWindow->changeBounds(TRect(desk.b.x - 41, desk.a.y, desk.b.x - 1, desk.b.y));
        scrambleWindow->setDisplayState(sdsTall);
        scrambleState = sdsTall;
        scrambleWindow->focusInput();
        auto* list = scrambleWindow->getMessageView();
        if (list && list->getMessages().empty()) list->addMessage("scramble", "mrrp! ask me anything (=^..^=)");
    } else {
        destroy(scrambleWindow);   // onGone clears the pointer
    }
}

void api_toggle_scramble(TWwdosApp& app) { app.cycleScramble(); }
void api_expand_scramble(TWwdosApp& app) { app.cycleScramble(); }

std::string api_scramble_say(TWwdosApp& app, const std::string& text)
{
    if (!app.scrambleWindow) return "err scramble not open";
    if (auto* list = app.scrambleWindow->getMessageView()) list->addMessage("you", text);
    std::string answer;
    return app.askScramble(text, answer) ? "*thinking* /ᐠ｡ꞈ｡ᐟ\\" : answer;
}

std::string api_scramble_pet(TWwdosApp& app)
{
    if (!app.scrambleWindow) return "err scramble not open";
    static const char* const reactions[] = {
        "...fine. /ᐠ- -ᐟ\\",
        "*allows it* (=^..^=)",
        "adequate petting technique. /ᐠ｡ꞈ｡ᐟ\\",
        "i did not ask for this. and yet. (=^..^=)",
        "*purrs once. stops. stares* /ᐠ°ᆽ°ᐟ\\",
    };
    std::string response = reactions[std::rand() % 5];
    app.scrambleSays(response, spDefault);
    return response;
}

// A message from another desk: shown in her list, no model asked.
std::string api_chat_receive(TWwdosApp& app, const std::string& sender, const std::string& text)
{
    if (!app.scrambleWindow) return "err scramble not open";
    auto* list = app.scrambleWindow->getMessageView();
    if (!list) return "err no message view";
    list->addMessage(sender, text);
    return "ok";
}
