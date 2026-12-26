// An app from a sentence (docs/desk-apps.md). The rules here know a dozen shapes of small app and fill them with the
// words and numbers of the sentence, on any desk, with no model. A sentence they know no shape for gets a jotter, and a
// larger model, where there is one, is asked to write something better in the same language.
#pragma once

#include <string>

namespace deskapp {

struct Made {
    std::string name;      // for the shelf
    std::string text;      // the app
    std::string shape;     // timer, list, count ...
    bool knew;             // false for the jotter
};
Made make(const std::string& about);

std::string prompt();                               // what a larger model is told before the sentence
std::string onlyApp(const std::string& reply);      // its answer without what it said around the app

}  // namespace deskapp
