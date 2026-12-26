// The chat read aloud, by macOS `say`: replies as Wib and as Wob, a line put to them as the person.
// Where there is no `say` the replies go to the desk's voices (speak.h), and are silent when it has none. WIBWOB_TTS=0 (or off, false, no) keeps the replies silent.
#ifndef CHAT_SPEECH_H
#define CHAT_SPEECH_H

#include <string>

namespace speech {

void sayAsPerson(const std::string& text);
void sayReply(const std::string& text);
// Takes the marks that say who is speaking (Wib: **Wob** [Wib] and their faces) out of a line; who is "wib", "wob",
// or "" and false when it names nobody.
bool takeSpeaker(std::string& words, std::string& who);

}  // namespace speech

#endif // CHAT_SPEECH_H
