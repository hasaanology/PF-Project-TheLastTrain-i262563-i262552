#ifndef UTIL_H
#define UTIL_H

int clampInt(int val, int minVal, int maxVal);
void trimWhitespace(char* str);
bool stringEquals(const char* a, const char* b);
void printHeader(const char* title);
void clearScreen();

#endif // UTIL_H
