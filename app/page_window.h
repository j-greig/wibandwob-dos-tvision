// A page: a window whose text, inks and papers come with the command (page_window.cpp).
#pragma once
#include <string>
class TWindow;

// Half-tone paper: the blank cells of a page are `with`, in `shade` (light, medium, dark, 1-3, off or a character). An empty one stays
// as it is. Answers "ok" or what is wrong, also for a window that is not a page.
std::string api_page_paper(TWindow* w, const std::string& with, const std::string& shade);
