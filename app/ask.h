// Asking the desk in a sentence (docs/ask.md): the small model of app/nano writes a program, and this does it with the desk's
// own commands, as whoever asked. Nothing leaves the machine.
#pragma once

#include <string>
#include <vector>

#include "nano/grammar.h"
#include "resident_senses.h"

class TWwdosApp;

namespace ask {

struct Plan {
    std::vector<nano::Words> steps;          // programs, one after another
    double sure = 0;                          // of its least sure word, 0 to 1
    std::string program() const;              // the steps in one line
};
Plan plan(const std::string& sentence);
std::string inWords(const std::string& program);           // the same for a person to read before it happens
bool worthOffering(const Plan& p);                          // sure enough to be put before somebody who may only be looking for a thing
// "" when all of it was done, else what stopped it; what was done before that stays done. did: the ids of windows it opened.
std::string run(TWwdosApp& app, const std::string& program, const resident::Who& who, std::vector<std::string>* did = nullptr, std::string* note = nullptr);

}  // namespace ask
