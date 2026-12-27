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
