#include "pattern.hpp"
#include <cassert>
#include <string>
int main(){using mokie::filename_match;
 assert(filename_match("*",""));assert(filename_match("*.*","README"));
 assert(filename_match("*.txt","A long Mixed Name.TXT"));assert(filename_match("a?c.*","AbC.txt"));
 assert(!filename_match("a?c","ac"));assert(!filename_match("?",""));assert(!filename_match("*.txt","x.txt.bak"));
 assert(filename_match("a**b?*c","abZxc"));assert(!filename_match("*a*b","aaaaac"));
 assert(filename_match("literal.TXT","Literal.txt"));assert(filename_match("*?*?*?*","abc"));
 assert(!filename_match("*?*?*?*","ab"));assert(filename_match("*",std::string(255,'x').c_str()));
 assert(filename_match("caf?.txt","caf\xc3\xa9.txt"));assert(!filename_match("caf??.txt","caf\xc3\xa9.txt"));
 assert(filename_match("*?.txt","caf\xc3\xa9.txt"));
}
