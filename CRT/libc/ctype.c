#include <ctype.h>

int isdigit(int value) {
  return value >= '0' && value <= '9';
}

int isprint(int value) {
  return value >= ' ' && value <= '~';
}

int isspace(int value) {
  return value == ' ' || (value >= '\t' && value <= '\r');
}

int tolower(int value) {
  return value >= 'A' && value <= 'Z' ? value + ('a' - 'A') : value;
}

int toupper(int value) {
  return value >= 'a' && value <= 'z' ? value - ('a' - 'A') : value;
}

int islower(int value) { return value >= 'a' && value <= 'z'; }
int isupper(int value) { return value >= 'A' && value <= 'Z'; }
int isalpha(int value) { return islower(value) || isupper(value); }
int isalnum(int value) { return isalpha(value) || isdigit(value); }
int iscntrl(int value) { return (value >= 0 && value < ' ') || value == 0x7f; }
int isgraph(int value) { return value > ' ' && value <= '~'; }
int ispunct(int value) { return isgraph(value) && !isalnum(value); }
int isxdigit(int value) {
  return isdigit(value) || (value >= 'a' && value <= 'f') || (value >= 'A' && value <= 'F');
}
