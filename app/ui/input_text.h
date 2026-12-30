// Words into an input line. TInputLine::setData copies the whole length of the field, whatever it is given,
// so a shorter string handed to it is read past its end.
#pragma once

#define Uses_TInputLine
#include <tvision/tv.h>

#include <string>

namespace ww {

inline void setInput(TInputLine* line, const std::string& words)
{
    std::string field = words.substr(0, line->maxLen);
    field.resize(line->dataSize() + 1);
    line->setData(&field[0]);
}

}  // namespace ww
