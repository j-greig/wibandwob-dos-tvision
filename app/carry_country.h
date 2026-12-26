// The country Wib and Wob carry everything through (carry.cpp): eight places in a row.
// x is a column of the country, counted from the old front door; heights grow upwards.
#ifndef WW_CARRY_COUNTRY_H
#define WW_CARRY_COUNTRY_H

#include <functional>
#include <string>
#include <vector>

namespace carry { namespace country {

enum Kind { home, street, stairs, top, bridge, wood, wet, there };
struct Place { Kind kind; int width; int sky, ground, ink; };
struct Cell { const char* ch; int fg, bg; };
struct Thing { double x; int up; int ink, paper; int width; std::vector<std::string> rows; };   // paper -1: whatever is behind it

int length();
double houseAt();       // the middle of the new house
int houseTop();         // rows from its floor to its roof
int placeAt(double x);
const Place& place(int i);
double height(double x);
Cell air(const Place& p, int x, int y, int rows, int beat);
Cell earth(const Place& p, int x, int depth, int beat);
void things(const std::function<void(const Thing&)>& each);

} }

#endif
