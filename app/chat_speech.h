// The chat read aloud, by macOS `say`: replies as Wib and as Wob, a line put to them as the person.
// Nothing happens where there is no `say`. WIBWOB_TTS=0 (or off, false, no) keeps the replies silent.
#ifndef CHAT_SPEECH_H
#define CHAT_SPEECH_H

#include <string>

namespace speech {

void sayAsPerson(const std::string& text);
void sayReply(const std::string& text);

}  // namespace speech

#endif // CHAT_SPEECH_H
